"""python3 test_breakvar.py - checks the parts that can silently go wrong."""
import random

import numpy as np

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
print('ok')
