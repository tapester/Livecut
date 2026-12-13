#!/usr/bin/env python3
"""Break variations: cuts a drum loop into grid slices and writes N reordered versions of it.

  python3 breakvar.py loop.wav --bpm 170 --bars 2 --variations 8 --out out/

Every version has exactly the length of the loop, so it drops onto the same bars in the DAW.
The permutations are written to out/variations.txt; the same --seed gives the same files.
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


def render(audio, bounds, order, xf):
    """Slices in the given order at the original grid positions, cross-faded over xf samples.

    Each slice also carries xf samples of its own continuation, which fade out while the next slice
    fades in; the identity order therefore reproduces the input."""
    out = np.zeros_like(audio)
    fade = np.linspace(0.0, 1.0, xf, endpoint=False)[:, None] if xf else None
    for slot, src in enumerate(order):
        a, b = bounds[src], bounds[src + 1]
        dst = bounds[slot]
        piece = audio[a:min(b + xf, len(audio))].copy()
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


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('loop')
    p.add_argument('--bpm', type=float, required=True)
    p.add_argument('--bars', type=int, default=1)
    p.add_argument('--grid', type=int, default=16, help='slices per bar')
    p.add_argument('--variations', type=int, default=8)
    p.add_argument('--swaps', type=int, default=3, help='slice pairs exchanged per variation')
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
    if count - len(fixed) < 2 or a.swaps < 1:
        p.error('need at least two movable slices and one swap')
    xf = round(a.xfade_ms / 1000.0 * sr)
    xf = min(xf, min(b - a for a, b in zip(bounds, bounds[1:])))  # a fade longer than a slice cannot be applied
    rng = random.Random(a.seed)
    os.makedirs(a.out, exist_ok=True)
    seen = {tuple(range(count))}
    lines = []
    for v in range(1, a.variations + 1):
        for _ in range(1000):  # a variation must differ from the original and from the earlier ones
            order = tuple(make_order(count, fixed, a.swaps, rng))
            if order not in seen:
                break
        else:
            p.error('could not find more distinct variations; raise --swaps or lower --keep')
        seen.add(order)
        name = f'var_{v:02d}.wav'
        sf.write(os.path.join(a.out, name), render(audio, bounds, order, xf), sr, subtype='PCM_24')
        lines.append(f'{name}: {" ".join(map(str, order))}')
    # what the classifier heard, so the anchors can be checked by ear
    open(os.path.join(a.out, 'slices.txt'), 'w').write(
        '\n'.join(f'{i}: {l or "-"}{" (fixed)" if i in fixed else ""}' for i, l in enumerate(labels)) + '\n')
    open(os.path.join(a.out, 'variations.txt'), 'w').write('\n'.join(lines) + '\n')
    print(f'{a.variations} variations in {a.out}/ ({len(fixed)} of {count} slices fixed, see slices.txt)')


if __name__ == '__main__':
    main()
