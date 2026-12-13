#!/usr/bin/env python3
"""Break variations: cuts a drum loop into grid slices and writes N reordered versions of it.

  python3 breakvar.py loop.wav --bpm 170 --bars 2 --variations 8 --out out/

Every version has exactly the length of the loop, so it drops onto the same bars in the DAW.
The orders are written to out/variations.txt ("5r" = slice 5 reversed, "9x3" = slice 9 as a 3-part ratchet);
the same --seed gives the same files.

  --mode markov       new label sequence (kick/snare/hat/-) drawn from the transitions of the original
  --reverse 0.2       chance that a moved slice plays backwards
  --ratchet 0.2       chance that a moved slice is replaced by its first third/half/quarter, repeated
  --midi              also write var_NN.mid: the slice order as notes for a sampler in slice mode
                      (slice i = note --midi-base + i; with --reverse the reversed slices are the notes
                      above the last slice, and slicepack.wav holds the loop plus its reversed slices)
Needs: numpy, soundfile (pip install numpy soundfile).
"""
import argparse
import os
import random

import numpy as np
import soundfile as sf


def slice_bounds(n, count):
    """Sample positions of `count` equal slices that cover exactly n samples."""
    return [round(i * n / count) for i in range(count + 1)]


def make_piece(audio, a, b, xf, code):
    """The audio of one slot: a slice plus xf samples of its continuation.

    code -1 plays the slice backwards, a code of 2 or more repeats its first 1/code part."""
    length = b - a
    if code == -1:
        body = audio[a:b][::-1]
        tail = audio[max(0, a - xf):a][::-1]  # the backwards continuation
        return np.concatenate([body, tail]) if xf else body.copy()
    if code >= 2:
        period = length / code
        idx = a + np.floor(np.arange(length + xf) % period).astype(int)
        piece = audio[np.minimum(idx, len(audio) - 1)].copy()
        f = min(xf, int(period) // 8)  # a short dip at every repeat so the seams do not click
        for k in range(1, code):
            m = round(period * k)
            if f:
                piece[m - f:m] *= np.linspace(1.0, 0.0, f)[:, None]
                piece[m:m + f] *= np.linspace(0.0, 1.0, f)[:, None]
        return piece[:min(length + xf, len(piece))]
    return audio[a:min(b + xf, len(audio))].copy()


def render(audio, bounds, order, xf, flags=None):
    """Slices in the given order at the original grid positions, cross-faded over xf samples.

    Each slice also carries xf samples of its own continuation, which fade out while the next slice
    fades in; the identity order therefore reproduces the input. flags: slot -> make_piece code."""
    flags = flags or {}
    out = np.zeros_like(audio)
    fade = np.linspace(0.0, 1.0, xf, endpoint=False)[:, None] if xf else None
    for slot, src in enumerate(order):
        a, b = bounds[src], bounds[src + 1]
        dst = bounds[slot]
        piece = make_piece(audio, a, b, xf, flags.get(slot, 0))
        if xf and slot > 0:
            piece[:xf] *= fade
        if xf and slot < len(order) - 1 and len(piece) > b - a:
            tail = len(piece) - (b - a)
            piece[b - a:] *= (1.0 - fade)[:tail]
        elif len(piece) > b - a:
            piece = piece[:b - a]  # last slot: nothing follows, no tail
        end = min(dst + len(piece), len(out))
        out[dst:end] += piece[:end - dst]
    return out


def classify(audio, bounds, sr):
    """'kick', 'snare', 'hat' or '' (quiet / mixed) per slice, from the energy of its first 80 ms.

    shortcut: three fixed bands and thresholds, enough for a plain drum loop; use onset
    detection and a trained classifier if full mixes or odd kits come up."""
    mono = audio.mean(axis=1)
    win = round(0.08 * sr)
    spectra = []
    for a, b in zip(bounds, bounds[1:]):
        seg = mono[a:min(b, a + win)] * np.hanning(max(2, min(b - a, win)))
        spectra.append(np.abs(np.fft.rfft(seg, win)) ** 2)
    freqs = np.fft.rfftfreq(win, 1.0 / sr)
    bands = [(freqs < 150), (freqs >= 150) & (freqs < 4000), (freqs >= 4000)]
    power = np.array([[sp[m].sum() for m in bands] for sp in spectra])
    total = power.sum(axis=1)
    labels = []
    for pw, t in zip(power, total):
        if t < 0.01 * total.max():  # a hit has at least 1 % of the loudest slice's energy (hats are quiet)
            labels.append('')
            continue
        low, mid, high = pw / t
        labels.append('kick' if low >= 0.5 else 'hat' if high >= 0.6 else 'snare' if mid >= 0.4 else '')
    return labels


def make_order(count, fixed, swaps, rng):
    """Identity order with `swaps` random pairs exchanged; the slices in `fixed` stay where they are."""
    free = [i for i in range(count) if i not in fixed]
    order = list(range(count))
    for _ in range(swaps):
        a, b = rng.sample(free, 2)
        order[a], order[b] = order[b], order[a]
    return order


def markov_order(labels, fixed, rng):
    """New order of the movable slices: the sound of each slot follows the transitions counted in `labels`.

    The sounds are drawn without replacement, so the result is still a permutation of the same slices."""
    n = len(labels)
    symbols = sorted(set(labels))
    trans = {x: {y: 0.2 for y in symbols} for x in symbols}  # 0.2: a move the loop never makes stays possible
    for x, y in zip(labels, labels[1:] + labels[:1]):  # the loop wraps around
        trans[x][y] += 1
    pool = {}
    for i in range(n):
        if i not in fixed:
            pool.setdefault(labels[i], []).append(i)
    order, state = list(range(n)), labels[-1]
    for slot in range(n):
        if slot in fixed:
            state = labels[slot]
            continue
        options = {y: w for y, w in trans[state].items() if pool.get(y)}  # never empty: a slice is left per slot
        state = rng.choices(list(options), weights=list(options.values()))[0]
        order[slot] = pool[state].pop(rng.randrange(len(pool[state])))
    return order


def make_flags(n, fixed, reverse, ratchet, rng):
    """slot -> -1 (backwards) or 2..4 (ratchet) for some of the movable slots. No draw happens at chance 0."""
    flags = {}
    for slot in range(n):
        if slot in fixed:
            continue
        if ratchet > 0 and rng.random() < ratchet:
            flags[slot] = rng.choice((2, 3, 4))
        elif reverse > 0 and rng.random() < reverse:
            flags[slot] = -1
    return flags


def describe(order, flags):
    return ' '.join(f'{src}' + ('r' if flags.get(s) == -1 else f'x{flags[s]}' if s in flags else '')
                    for s, src in enumerate(order))


def vlq(v):
    """MIDI variable-length number."""
    out = [v & 0x7F]
    while v >> 7:
        v >>= 7
        out.append(0x80 | (v & 0x7F))
    return bytes(reversed(out))


def write_midi(path, order, flags, count, bars, bpm, base, tpq=480):
    """The order as notes: slot s plays note base+slice (+count when reversed); a ratchet is repeated short notes."""
    step = 4.0 * bars / count * tpq  # ticks per slice
    events = []  # (tick, 0 = off before 1 = on, note)
    for slot, src in enumerate(order):
        code = flags.get(slot, 0)
        note = base + src + (count if code == -1 else 0)
        parts = code if code >= 2 else 1
        for k in range(parts):
            on, off = round((slot + k / parts) * step), round((slot + (k + 1) / parts) * step)
            events += [(on, 1, note), (off, 0, note)]
    events.sort()
    track = bytes([0, 0xFF, 0x51, 3]) + round(60e6 / bpm).to_bytes(3, 'big')
    track += bytes([0, 0xFF, 0x58, 4, 4, 2, 24, 8])  # 4/4
    now = 0
    for tick, on, note in events:
        track += vlq(tick - now) + bytes([0x90 if on else 0x80, note, 100 if on else 0])
        now = tick
    track += bytes([0, 0xFF, 0x2F, 0])
    with open(path, 'wb') as f:
        f.write(b'MThd' + (6).to_bytes(4, 'big') + (0).to_bytes(2, 'big') + (1).to_bytes(2, 'big') +
                tpq.to_bytes(2, 'big') + b'MTrk' + len(track).to_bytes(4, 'big') + track)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('loop')
    p.add_argument('--bpm', type=float, required=True)
    p.add_argument('--bars', type=int, default=1)
    p.add_argument('--grid', type=int, default=16, help='slices per bar')
    p.add_argument('--variations', type=int, default=8)
    p.add_argument('--swaps', type=int, default=3, help='slice pairs exchanged per variation')
    p.add_argument('--mode', choices=('swap', 'markov'), default='swap')
    p.add_argument('--reverse', type=float, default=0.0, help='chance 0..1 that a moved slice plays backwards')
    p.add_argument('--ratchet', type=float, default=0.0, help='chance 0..1 that a moved slice is repeated in 2-4 parts')
    p.add_argument('--midi', action='store_true', help='also write var_NN.mid for a sampler in slice mode')
    p.add_argument('--midi-base', type=int, default=36, help='note of slice 0 (36 = C1, Ableton Simpler)')
    p.add_argument('--keep', default='0', help='slice positions per bar that never move, e.g. 0,8')
    p.add_argument('--anchors', default='', help='sounds that never move: kick, snare, hat (comma separated)')
    p.add_argument('--xfade-ms', type=float, default=3.0)
    p.add_argument('--seed', type=int, default=1)
    p.add_argument('--out', default='variations')
    a = p.parse_args()

    if not a.bpm > 0:
        p.error('--bpm must be positive')
    if a.bars < 1:
        p.error('--bars must be at least 1')
    if a.grid < 1:
        p.error('--grid must be at least 1')
    if not (0 <= a.reverse <= 1 and 0 <= a.ratchet <= 1):
        p.error('--reverse and --ratchet are chances between 0 and 1')
    if not a.xfade_ms >= 0:
        p.error('--xfade-ms must not be negative')
    keep = set()
    for k in a.keep.split(','):
        if k == '':
            continue
        try:
            v = int(k)
        except ValueError:
            p.error(f'--keep: {k!r} is not a number')
        if not 0 <= v < a.grid:
            p.error(f'--keep position {v} is outside 0..{a.grid - 1} for grid {a.grid}')
        keep.add(v)

    info = sf.info(a.loop)
    sr = info.samplerate
    n = round(a.bars * 4 * 60.0 / a.bpm * sr)
    if n < 1:
        p.error('the requested bars come to less than one sample; lower --bpm or raise --bars')
    if info.frames < n - 0.01 * sr:  # a DAW export can be a few samples short; more than 10 ms is a wrong BPM or bars
        p.error(f'{a.loop} has {info.frames} samples, {a.bars} bar(s) at {a.bpm} bpm need {n}')
    audio, sr = sf.read(a.loop, frames=n, always_2d=True)  # only the bars asked for, not the whole file
    audio = np.pad(audio, ((0, n - len(audio)), (0, 0)))  # a hair short: silence at the end
    count = a.bars * a.grid
    bounds = slice_bounds(n, count)
    labels = classify(audio, bounds, sr)
    anchors = {x for x in a.anchors.split(',') if x}
    if not anchors <= {'kick', 'snare', 'hat'}:
        p.error('--anchors takes kick, snare, hat')
    fixed = {i for i in range(count) if i % a.grid in keep or labels[i] in anchors}
    if count - len(fixed) < 2 or (a.mode == 'swap' and a.swaps < 1):
        p.error('need at least two movable slices and one swap')
    notes = count * (2 if a.reverse > 0 else 1)  # reversed slices get notes above the normal ones
    if a.midi and not 0 <= a.midi_base <= 128 - notes:
        p.error(f'--midi needs {notes} notes from --midi-base {a.midi_base}; the last note must be 127')
    xf = round(a.xfade_ms / 1000.0 * sr)
    xf = min(xf, min(b - a for a, b in zip(bounds, bounds[1:])))  # a fade longer than a slice cannot be applied
    rng = random.Random(a.seed)
    os.makedirs(a.out, exist_ok=True)
    seen = {(tuple(range(count)), ())}
    lines = []
    if a.midi and a.reverse > 0:  # the loop followed by itself with every slice reversed in place
        backwards = audio.copy()
        for x, y in zip(bounds, bounds[1:]):
            backwards[x:y] = audio[x:y][::-1]
        sf.write(os.path.join(a.out, 'slicepack.wav'), np.concatenate([audio, backwards]), sr, subtype='PCM_24')
    for v in range(1, a.variations + 1):
        for _ in range(1000):  # a variation must differ from the original and from the earlier ones
            order = tuple(make_order(count, fixed, a.swaps, rng) if a.mode == 'swap'
                          else markov_order(labels, fixed, rng))
            flags = make_flags(count, fixed, a.reverse, a.ratchet, rng)
            if (order, tuple(sorted(flags.items()))) not in seen:
                break
        else:
            p.error('could not find more distinct variations; raise --swaps, --reverse, --ratchet or lower --keep')
        seen.add((order, tuple(sorted(flags.items()))))
        name = f'var_{v:02d}.wav'
        sf.write(os.path.join(a.out, name), render(audio, bounds, order, xf, flags), sr, subtype='PCM_24')
        if a.midi:
            write_midi(os.path.join(a.out, f'var_{v:02d}.mid'), order, flags, count, a.bars, a.bpm, a.midi_base)
        lines.append(f'{name}: {describe(order, flags)}')
    # what the classifier heard, so the anchors can be checked by ear
    open(os.path.join(a.out, 'slices.txt'), 'w').write(
        '\n'.join(f'{i}: {l or "-"}{" (fixed)" if i in fixed else ""}' for i, l in enumerate(labels)) + '\n')
    open(os.path.join(a.out, 'variations.txt'), 'w').write('\n'.join(lines) + '\n')
    print(f'{a.variations} variations in {a.out}/ ({len(fixed)} of {count} slices fixed, see slices.txt)')


if __name__ == '__main__':
    main()
