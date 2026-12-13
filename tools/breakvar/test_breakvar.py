"""python3 test_breakvar.py - checks the parts that can silently go wrong."""
import os
import random
import subprocess
import sys
import tempfile

import numpy as np
import soundfile as sf

from breakvar import make_order, render, slice_bounds

rng = np.random.default_rng(0)
audio = rng.standard_normal((48000, 2)) * 0.3
count, per_bar, xf = 32, 16, 144
bounds = slice_bounds(len(audio), count)
assert bounds[0] == 0 and bounds[-1] == len(audio) and len(set(bounds)) == count + 1

# the identity order must give the input back (the cross-fade of a slice and its own continuation is neutral)
assert np.allclose(render(audio, bounds, list(range(count)), xf), audio, atol=1e-9)

# a reorder keeps the length, moves only the free slices and is a real permutation
order = make_order(count, per_bar, {0, 8}, 4, random.Random(3))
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
