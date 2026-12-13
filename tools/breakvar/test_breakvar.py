"""python3 test_breakvar.py - checks the parts that can silently go wrong."""
import os
import random
import subprocess
import sys
import tempfile

import numpy as np
import soundfile as sf

from breakvar import classify, find_onsets, make_flags, make_order, markov_order, render, render_snapped, slice_bounds, snap_starts, write_midi

rng = np.random.default_rng(0)
audio = rng.standard_normal((48000, 2)) * 0.3
count, per_bar, xf = 32, 16, 144
bounds = slice_bounds(len(audio), count)
assert bounds[0] == 0 and bounds[-1] == len(audio) and len(set(bounds)) == count + 1

# the identity order must give the input back (the cross-fade of a slice and its own continuation is neutral)
assert np.allclose(render(audio, bounds, list(range(count)), xf), audio, atol=1e-9)

# a reorder keeps the length, moves only the free slices and is a real permutation
fixed = {i for i in range(count) if i % per_bar in (0, 8)}
order = make_order(count, fixed, 4, random.Random(3))
assert sorted(order) == list(range(count)) and order != list(range(count))
assert all(order[i] == i for i in range(count) if i % per_bar in (0, 8))
out = render(audio, bounds, order, xf)
assert out.shape == audio.shape
# the first slice stays (apart from the cross-fade at its end): its middle is untouched
assert np.allclose(out[10:bounds[1] - xf - 10], audio[10:bounds[1] - xf - 10])

# invalid numbers are clean CLI errors (exit 2), not tracebacks or silent misbehaviour
script = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'breakvar.py')


def run_cli(*args):
    return subprocess.run([sys.executable, script, *args], capture_output=True, text=True)


with tempfile.TemporaryDirectory() as d:
    loop = os.path.join(d, 'loop.wav')
    sf.write(loop, np.zeros((4 * 44100, 2)), 44100)  # 4 s: longer than the 1 bar asked for below
    out = os.path.join(d, 'out')
    for args in ([loop, '--bpm', '0'], [loop, '--bpm', '-5'], [loop, '--bpm', '120', '--bars', '0'],
                 [loop, '--bpm', '120', '--grid', '0'], [loop, '--bpm', '120', '--xfade-ms', '-1'],
                 [loop, '--bpm', '120', '--keep', '99'], [loop, '--bpm', '120', '--keep', 'x']):
        r = run_cli(*args, '--out', out)
        assert r.returncode == 2 and 'error' in r.stderr, (args, r.returncode, r.stderr)
    r = run_cli(loop, '--bpm', '120', '--bars', '1', '--variations', '2', '--out', out)
    assert r.returncode == 0, r.stderr
    assert sf.info(os.path.join(out, 'var_01.wav')).frames == 2 * 44100  # 1 bar at 120 bpm, truncated input
    # a cross-fade longer than a slice (5512 samples here) is clamped, not a broadcast crash
    r = run_cli(loop, '--bpm', '120', '--bars', '1', '--variations', '2', '--xfade-ms', '500', '--out', out)
    assert r.returncode == 0, r.stderr
print('ok')

# kick = low sine, snare = mid noise band, hat = high noise, silence = no label
sr = 44100
t_ = np.arange(sr // 10) / sr
env = np.exp(-t_ * 30)
spec = np.fft.rfft(rng.standard_normal(len(t_)))
f = np.fft.rfftfreq(len(t_), 1 / sr)
snare = np.fft.irfft(spec * ((f > 300) & (f < 2500)), len(t_))
hat = np.fft.irfft(spec * (f > 6000), len(t_))
snare, hat = snare / np.abs(snare).max(), hat / np.abs(hat).max()
loop = np.zeros((4 * sr // 10, 1))
loop[0:len(t_), 0] = np.sin(2 * np.pi * 60 * t_) * env
loop[len(t_):2 * len(t_), 0] = snare * env
loop[2 * len(t_):3 * len(t_), 0] = hat * env
labels = classify(loop, slice_bounds(len(loop), 4), sr)
assert labels == ['kick', 'snare', 'hat', ''], labels
print('ok classify')

# reverse: the slot holds its slice backwards (away from the cross-fades)
ident = list(range(count))
a3, b3 = bounds[3], bounds[4]
out = render(audio, bounds, ident, xf, {3: -1})
assert np.allclose(out[a3 + xf:b3 - xf], audio[a3:b3][::-1][xf:-xf])

# ratchet 3: the slot repeats its first third, so it is periodic with a third of the slice
out = render(audio, bounds, ident, xf, {3: 3})
period = (b3 - a3) / 3
k = np.arange(a3 + xf + 40, a3 + xf + 400)
assert np.allclose(out[k], out[np.round(k + period).astype(int)], atol=1e-9)
assert not np.allclose(out[a3:b3], audio[a3:b3])
assert render(audio, bounds, ident, xf, {3: 3}).shape == audio.shape

# markov: a permutation of the movable slices, the fixed ones stay, and only seen sounds follow each other
labels = ['kick', '', 'hat', '', 'snare', '', 'hat', ''] * 4
fixed = {0, 4, 16, 20}
for seed in range(20):
    mo = markov_order(labels, fixed, random.Random(seed))
    assert sorted(mo) == list(range(32)) and all(mo[i] == i for i in fixed)
assert markov_order(labels, fixed, random.Random(5)) == markov_order(labels, fixed, random.Random(5))

# flags only touch movable slots and nothing is drawn at chance 0 (older seeds keep their results)
r = random.Random(1)
assert make_flags(32, fixed, 0, 0, r) == {} and r.random() == random.Random(1).random()
fl = make_flags(32, fixed, 0.5, 0.5, random.Random(2))
assert fl and not fixed & set(fl) and set(fl.values()) <= {-1, 2, 3, 4}


def note_events(path):
    """(tick, note, on) of every note in a format 0 file written by write_midi."""
    data = open(path, 'rb').read()
    assert data[:4] == b'MThd' and data[14:18] == b'MTrk'
    pos, now, ev = 22, 0, []
    while pos < len(data):
        delta = 0
        while True:
            byte = data[pos]
            pos += 1
            delta = delta << 7 | byte & 0x7F
            if not byte & 0x80:
                break
        now += delta
        if data[pos] == 0xFF:
            pos += 3 + data[pos + 2]
            continue
        ev.append((now, data[pos + 1], data[pos] == 0x90))
        pos += 3
    return ev


with tempfile.TemporaryDirectory() as d:
    path = os.path.join(d, 'x.mid')
    # 4 slices in 1 bar at 480 ticks per beat: slot 2 reversed (note +4), slot 3 a 2-part ratchet
    write_midi(path, [0, 1, 2, 3], {2: -1, 3: 2}, 4, 1, 120, 36)
    ev = [e for e in note_events(path) if e[2]]
    assert ev == [(0, 36, True), (480, 37, True), (960, 42, True), (1440, 39, True), (1680, 39, True)], ev
    assert len([e for e in note_events(path) if not e[2]]) == len(ev)
print('ok midi/markov/reverse/ratchet')

# onset snapping: a hit 6 ms late must land on the grid line wherever its slice is placed
sr = 44100
n4 = 4 * 4410  # four slots of 100 ms
sn = np.zeros((n4, 1))
late = round(0.006 * sr)
for k in range(4):  # a decaying burst, a little later than every grid line, louder in later slots
    burst = rng.standard_normal(1500) * np.exp(-np.arange(1500) / 300) * (0.5 + 0.1 * k)
    sn[k * 4410 + late:k * 4410 + late + 1500, 0] += burst
b4 = slice_bounds(n4, 4)
onsets = find_onsets(sn, sr)
assert len(onsets) == 4 and all(abs(o - (b4[k] + late)) <= round(0.004 * sr) for k, o in enumerate(onsets)), onsets
st = snap_starts(b4, onsets, round(0.015 * sr))
assert all(abs(st[k] - (b4[k] + late)) <= round(0.004 * sr) for k in range(4)) and st[4] == n4
assert snap_starts(b4, onsets, 10) == b4  # a hit outside the tolerance is left on the grid
pre = round(0.001 * sr)
snapped = render_snapped(sn, b4, st, [1, 0, 2, 3], 0, pre)
plain = render(sn, b4, [1, 0, 2, 3], 0)
assert snapped.shape == sn.shape
first = np.argmax(np.abs(snapped[:4410, 0]) > 0.05 * np.abs(snapped).max())
assert first < round(0.004 * sr) <= np.argmax(np.abs(plain[:4410, 0]) > 0.05 * np.abs(plain).max()), first
print('ok snap')
