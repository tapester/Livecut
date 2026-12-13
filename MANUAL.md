# Livecut Manual

Livecut is a live beat-slicer. It records the incoming stereo signal and
replays slices of it — *cuts* — organised into *blocks* and *phrases*, in
sync with the host tempo. How a phrase is cut into blocks, and each block
into cuts, depends on the selected cut style. Unlike slicers that chop equal
chunks, Livecut's cuts have musically shaped lengths and repetition counts,
in the style of early jungle/drum and bass breakbeat cutting (BBCut).

Signal flow: input → recording buffer → cut player (amplitude, pan and
pitch per cut, optional reverse) → bit-crusher → comb filter → output.
The plug-in reports zero latency. It is stereo-only and processes
32-bit float audio.

## Before you start

* Run the host transport. Cuts are planned from the host's tempo, time
  signature and playhead position; with no playing transport there is
  nothing to cut to.
* Pick a cut style (CutProc) and a subdivision grid (SubDiv).
* The first cut of every block plays the live input as it is recorded;
  later cuts replay what is already in the recording buffer. That is why
  the effect starts a fraction of a bar behind the input.

## The editor

Four columns of cards: **Global** (Timing, Sound), **Repeaters**
(CutProc11, WarpCut, SQPusher, Freeze), **Rhythm & Splitters** (Euclid,
Beat Accent, Motif + Variation, Call + Response) and **Scatter & Effects**
(Scatter, BitCrusher, Comb Filter). The selected cut style is marked with
an orange **ACTIVE** badge and the other style cards are dimmed.

* **Range sliders** (Amp, Pan, Pitch, Phrase, Repeats, Bits, Freq, Delay)
  have two thumbs: drag the nearer thumb. The text at the right shows
  "min - max".
* **Steppers** are list menus with −/+ buttons; the mouse wheel also steps.
* **Switches** (Crusher, Comb) toggle effects on/off.
* Double-clicking a slider resets it to its default value.
* The **HELP** button (bottom right) opens the algorithm overview picture:
  drag or use the mouse wheel to scroll, click anywhere to close. The round
  "i" buttons show a tooltip describing the algorithm; they do not open a
  picture.
* The "…" button at the bottom right sets the window zoom (75–200 %),
  which is remembered with the project.

The parameters of cut styles that are not selected have no effect until
you switch to them. Automation and saved state store all of them.

## How cutting works

A **phrase** lasts a random number of bars (between Min Phrase and
Max Phrase). Each phrase is built from **blocks**; each block is a
sequence of **cuts**. Every cut has a length, a played portion (Duty),
an amplitude, a stereo position (pan) and a pitch shift (detune), drawn
from the Min/Max Sound ranges. Fades (Fade, in ms) soften the clicks at
cut boundaries.

For most styles, every cut picks its amplitude, pan and pitch randomly
inside the Min–Max ranges. The newer styles give Min and Max a fixed
role instead: plain cuts use Min, "special" cuts use Max — second halves
of split beats, mutated motif beats, response bars, Euclid restarts and
scattered slices. Freeze instead glides from Min to Max over its repeats.

Randomness comes from the Seed parameter. Each plug-in instance has its
own generator, so instances never interfere with each other, and the same
seed replays the same sequence of cutting decisions in one instance.

## Cut styles

### CutProc11

Classic BBCut jungle cutter. Each phrase is built from blocks. A block
repeats one slice of the loop a few times, and towards the end of a phrase
it can break into a fast stutter roll.

* MinRep / MaxRep: fewest / most repeats per block (0–4).
* Stutter: chance of a stutter near the end of a phrase.
* Area: how much of the phrase end is open to stutters.

### WarpCut

Repeats that change speed. Every repeat is shorter than the one before
(accelerating stutter) or longer (slowing roll), following a geometric
curve.

* Straight: chance a block plays without warping.
* Regular: chance of evenly spaced repeats.
* Ritard: chance the warp slows down instead of speeding up.
* Speed: warp factor, lower = stronger speed-up or slow-down.

### SQPusher

Squarepusher-style breakbeat cutting. Cuts land on irregular quaver
positions, are sometimes doubled into semiquavers, and the last bar of a
phrase can turn into a dense fill that alternates between slices. Fills
always add up to exactly one bar, on every subdivision. FillDuty (global)
gates the fill cuts. Pan and Pitch ranges apply per cut.

* Activity: how often fills and doubled cuts are chosen.

### Beat Accent

Splits beats and shapes their loudness. The loop keeps its order.
Strong beats (1 and 3) and weak beats (2 and 4) may be cut in two halves.

* Accent: chance a strong beat is split.
* Syncope: chance a weak beat is split.
* Depth: how much quieter weak beats and second halves are than strong
  beats (0 to −18 dB).
* Pan / Pitch: strong beats use Min, weak beats and second halves use Max.

### Motif + Variation

A rhythm that develops. A random pattern of split and whole beats (the
motif) repeats, then gets varied. The pattern keeps running across
phrases.

* Length: motif length in beats (1–8).
* Repeats: how often it plays unchanged before a variation (1–8).
* Variation: chance each beat of the pattern flips between split and
  whole when it is varied.
* Pan / Pitch: changed beats and second halves use Max.

### Call + Response

A dialogue between two patterns. A call pattern alternates with a
response that differs from it in some beats. It keeps alternating across
phrases.

* Length: pattern length in beats (1–8).
* Every: bars before it switches between call and response (1–8).
* Change: chance a response beat differs from the call.
* Pan / Pitch: call uses Min, response uses Max.

### Euclid

Hits are placed as evenly as possible on the SubDiv steps of a bar
(5 on 16 steps, 3 on 8 …). Each hit restarts the beginning of the bar;
the first cut is the live input.

* Hits: number of hits (1–16).
* Rotate: shifts the pattern forward by 0–15 steps.
* Pan / Pitch: first cut uses Min, the restarts use Max.

### Freeze

The first slice of a block is caught and repeated until the block is
full, each repeat quieter and optionally shorter.

* Hold: block length in beats (1–4).
* Decay: loudness lost per repeat, up to −12 dB.
* Shorten: how fast the repeats shrink; high values end in a roll.
* Pan / Pitch: glide from Min to Max over the repeats.

### Scatter

The first slice of the bar is live input. Every following slice repeats
a random part of what was already played in this bar, snapped to the
SubDiv grid.

* Spread: how far back it may reach (0 = always the start of the bar).
* Grain: slice length, 1 beat down to 1/8 beat (never below one SubDiv
  step).
* Pan / Pitch: the live slice uses Min, the scattered slices use Max.

## Effects

### Bit-crusher

Bit-depth reduction and sample-rate reduction in one effect, re-randomised
for every block and interpolated over its cuts. Fewer bits means more
distortion; a lower frequency means a chunkier, more aliased sound.

* Crusher: enable the bit crusher.
* Bits: lower/upper bound for the random bit depth per cut (1–32).
* Freq: lower/upper bound for the random sample-rate reduction per cut,
  in Hz (from one hundredth of the sample rate up to the sample rate).

### Comb filter

A comb filter whose delay is re-randomised for every cut. FeedFwd mixes
the delayed signal in once, a gentle phasing. FeedBack recirculates it,
a sharper metallic resonance; in FeedBack mode the delay is smoothed
over time, and Feedback sets how much signal is recirculated.

* Comb: enable the comb filter.
* Type: FeedFwd or FeedBack.
* Feedback: amount of signal recirculated (FeedBack type only), 0–90 %.
* Delay: lower/upper bound for the random comb delay time per cut, in
  milliseconds (1–50 ms).

### Bypass

Turns the whole effect off; the input is copied to the output unchanged.
Host bypass does the same.

### Meters

CutCount and BlockCount are read-only counters of cuts and blocks in the
current bar, shown in the host's generic parameter view.

## Parameters

Defaults are the plug-in's factory settings. Percentages and ranges are
shown as in the editor's value fields.

### Timing (Global card)

| Parameter | Range | Default | What it does |
|---|---|---|---|
| CutProc | CutProc11, WarpCut, SQPusher, Beat Accent, Motif + Variation, Call + Response, Euclid, Freeze, Scatter | CutProc11 | Cutting style — see the style sections above |
| SubDiv | 2, 4, 6, 8, 12, 16, 24, 32, 64 | 6 | Number of subdivisions per bar — the rhythmic grid Livecut cuts to. Higher values slice the audio finer |
| Seed | 1–16 | 1 | Seed for the random generator. The same seed replays the same sequence of cutting decisions |
| Fade | 0–100 ms | 0 ms | Fade in/out applied to every cut. Longer fades soften the clicks at cut boundaries |
| Duty | 0–100 % | 100 % | How much of each repeat slot is played. Below 100 % leaves gaps of silence between repeats, like a gate |
| FillDuty | 0–100 % | 100 % | Same as Duty, but for fills — the ornament cuts placed towards the end of a phrase |
| Min Phrase / Max Phrase | 1–8 bars | 1 / 4 bars | Shortest / longest phrase length, in bars. A new cutting pattern is chosen for every phrase |

### Sound (Global card)

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Min Amp / Max Amp | 0–100 % | 100 / 100 % | Lower / upper bound for the random loudness of each cut |
| Min Pan / Max Pan | −100 to 100 | −20 / 20 | Lower / upper bound for the random stereo position of each cut (−100 = left, +100 = right). In Beat Accent, Motif + Variation and Call + Response, Min is used for plain cuts and Max for special ones |
| Min Pitch / Max Pitch | −2400 to 2400 cents | 0 / 0 cents | Lower / upper bound for the random pitch shift of each cut (100 cents = 1 semitone). Same Min/Max role split as Pan |
| Reverse | 0–100 % | 0 % | Chance that a cut plays backwards. The first cut of each block is live input and stays forward |

### CutProc11 card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| CutProc11 Min Repeat / Max Repeat | 0–4 | 0 / 1 | Fewest / most times a cut may be repeated within a block |
| CutProc11 Stutter | 0–100 % | 80 % | Chance of a stutter — a burst of very fast repeats at the end of a phrase |
| CutProc11 Area | 0–100 % | 50 % | How much of the phrase is open to stutters. Larger values let stutters start earlier |

### WarpCut card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| WarpCut Straight | 0–100 % | 30 % | Chance of playing a block straight through, without warped repeats |
| WarpCut Regular | 0–100 % | 50 % | Chance of regular, evenly spaced repeats |
| WarpCut Ritard | 0–100 % | 50 % | Chance that warped repeats slow down (ritard) instead of speeding up |
| WarpCut Speed | 0–100 % | 90 % | Acceleration factor for warped repeats. Lower values give a more extreme speed-up or slow-down |

### SQPusher card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| SQPusher Activity | 0–100 % | 50 % | Density of fills. Higher values trigger Squarepusher-style fill patterns more often |

### Freeze card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Freeze Hold | 1–4 | 2 | Length of one frozen block in beats. The first slice is caught and repeated until the block is full |
| Freeze Decay | 0–100 % | 50 % | How much quieter each repeat is than the one before (0 = same level, 100 = −12 dB per repeat) |
| Freeze Shorten | 0–100 % | 30 % | How much shorter each repeat is than the one before (0 = all equal, 100 = repeats shrink quickly into a roll) |

### Euclid card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Euclid Hits | 1–16 | 5 | Number of hits spread as evenly as possible over the steps of a bar (1–16). Each hit restarts the beginning of the bar |
| Euclid Rotation | 0–15 | 0 | Shifts the Euclid pattern forward by this many steps (0–15) |

### Beat Accent card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Accent Strength | 0–100 % | 70 % | Chance that a strong beat (the 1st and 3rd of the bar) is cut in two halves |
| Syncopation | 0–100 % | 20 % | Chance that a weak beat (the 2nd and 4th of the bar) is cut in two halves |
| Accent Depth | 0–100 % | 50 % | How much quieter the weak beats and the second halves of split beats are than the strong beats (0 = no difference, 100 = −18 dB) |

### Motif + Variation card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Motif Length | 1–8 | 4 | Length of the random split pattern, in beats (1–8). The pattern loops through the phrase |
| Variation Amount | 0–100 % | 25 % | Chance that each beat of the pattern flips between split and whole when it is varied |
| Motif Repeat Count | 1–8 | 2 | How many times the pattern plays unchanged before a new variation is made (1–8) |

### Call + Response card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Call Pattern Length | 1–8 | 4 | Length of the call and response patterns, in beats (1–8) |
| Response Change | 0–100 % | 50 % | Chance that a beat of the response differs from the call |
| Call Alternate Every | 1–8 | 1 | Number of bars after which play switches between call and response (1–8) |

### Scatter card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Scatter Spread | 0–100 % | 50 % | How far back in the bar a slice may be taken from (0 = always the start of the bar, 100 = anywhere that is already recorded) |
| Scatter Grain | 1–4 | 2 | Slice length: 1 = one beat, 2 = half a beat, 3 = a quarter, 4 = an eighth of a beat. Never shorter than one SubDiv step |

### BitCrusher card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Crusher | on/off | off | Enable the bit crusher. Its settings are re-randomised for every cut |
| Crusher Min Bits / Max Bits | 1–32 | 32 / 32 | Lower / upper bound for the random bit depth per cut. Fewer bits means more distortion |
| Crusher Min Freq / Max Freq | sample rate/100 to sample rate | 50 % / 50 % | Lower / upper bound for the random sample-rate reduction per cut, in Hz |

### Comb Filter card

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Comb | on/off | off | Enable the comb filter. Its delay time is re-randomised for every cut |
| Comb Type | FeedFwd, FeedBack | FeedFwd | FeedFwd mixes the delayed signal in once, a gentle phasing. FeedBack recirculates it, a sharper metallic resonance |
| Comb Feedback | 0–90 % | 45 % | Amount of signal recirculated through the comb filter (FeedBack type only) |
| Comb Min Delay / Max Delay | 1–50 ms | 10.8 / 10.8 ms | Lower / upper bound for the random comb delay time per cut, in milliseconds |

### Bypass and meters

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Bypass | on/off | off | Copies the input to the output unchanged, effect off |
| CutCount | read-only | 0 | Cuts so far in the current bar, divided by 1000 |
| BlockCount | read-only | 0 | Blocks so far in the current bar, divided by 1000 |

## Presets, state and multiple instances

All parameters, including the editor zoom, are saved with the project or
preset. Loading an older state fills parameters it does not contain with
their defaults. The Seed is part of the state: the same seed and the same
host transport produce the same cutting decisions. Instances are fully
independent — each has its own random generator and recording buffer.

## Limits and requirements

* Stereo only: the host must offer a stereo bus; other arrangements are
  rejected. Audio must be 32-bit float.
* The recording buffer holds 8 seconds. Cuts longer than the buffer
  (very slow tempos and long phrases) are shortened to fit.
* The editor needs a build with VSTGUI support; without it the host shows
  its generic parameter view instead.
* The range sliders keep Min ≤ Max: moving one thumb past the other
  pushes the other along, including for loaded presets.
