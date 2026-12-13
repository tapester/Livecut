# Livecut VST3 Version

This is a version of LiveCut adapted for the VST3 SDK. The Juce dependency was removed.
The original VST plug-in was written by Remy Muller.

**Responsible package maintainer:** Tapester — this VST3 port, its releases and CI.
Repository: https://github.com/tapester/Livecut (the same identity as the plug-in factory vendor).

## Changes compared to the original

* **Platform:** the original was a JUCE-based VST2 plug-in. This version is a native
  VST3 plug-in built directly against VST3 SDK 3.8.1 (no JUCE), C++17/CMake.
  It builds on macOS (Apple silicon), Windows and Linux; CI in
  `.github/workflows/build.yml` builds all three, runs the test suite and
  validates the macOS build with pluginval (strictness 10). If no SDK sits
  next to the repo, CMake downloads it pinned by commit hash.
* **Cut styles:** the original three styles (CutProc11, WarpCut, SQPusher) are
  retained, with SQPusher fills fixed so cuts and fills always fill their
  block, including on coarse or odd subdivisions (2, 4, 6, 12). Six new
  styles were added: Beat Accent (with syncopation and an accent-depth
  envelope), Motif + Variation and Call + Response (both run on across
  phrase boundaries), Euclid, Freeze (catch a slice and repeat it with decay
  and shortening) and Scatter (replay random already-recorded parts of the
  bar). A Reverse chance can play individual cuts backwards. In the newer
  styles, plain cuts use the Min pan/pitch and special cuts (second halves,
  mutated beats, responses, scattered slices) use Max.
* **Sound:** the BBCut MultiFX bit-crusher and comb filter from the engine
  library are exposed as parameters, with per-cut randomized ranges (bits,
  sample-rate reduction, comb delay/feedback/type). There is a Bypass
  parameter (also wired to host bypass) and live cut/block counters.
* **Editor:** the original bitmap GUI is replaced by a vector VSTGUI editor
  (Exo 2 type, no images): four columns of cards, dual-thumb range sliders
  for Min/Max pairs, steppers with −/+ buttons, switches, an ACTIVE badge on
  the selected cut style, persisted window zoom, double-click to reset a
  slider to its default, hover tooltips for every control, per-algorithm
  info popups and a help overview. Unit suffixes are shown in value fields
  (ms, bar, rep, bit, Hz, cen). The layout is generated:
  edit `COLS` in `VST3/resource/gui/make_gui.py` and re-run it to rewrite
  `VST3/resource/editor.uidesc`.
* **Robustness:** automation, preset and project data from the host is
  validated before it reaches the audio code (bad parameter ids, NaN or
  out-of-range values, truncated state streams, min > max pairs and insane
  editor zoom can no longer crash the host). Each plug-in instance has its
  own random generator, so the Seed parameter is per-instance and multiple
  instances no longer interfere. Engine fixes include correct bar lengths
  in non-4/4 time signatures, no divide-by-zero in 1/8 with SubDiv 6,
  re-phrasing when the playhead jumps or SubDiv changes, and no memory
  allocation on the audio thread.
* **Tests and tooling:** C++ test suites in `tests/` (`bbcutter_test`,
  `kernel_test`, `plugin_test`) run under `ctest` in CI, alongside
  pluginval. `tools/breakvar` is a new offline Python CLI (needs numpy and
  soundfile) that writes reordered variations of a drum loop, same length
  and cross-faded, for drag-and-drop into a DAW:
  `python3 tools/breakvar/breakvar.py loop.wav --bpm 170 --bars 2 --variations 8 --out out/`

## How to build

### You need:

* CMake
* VST SDK 3.8.1 (downloaded by CMake if it is not next to the repo, or set `vst3sdk_SOURCE_DIR`)
* A C++17 compiler

On macOS, install the Xcode Command Line Tools. The full Xcode app is not
required. The SDK's CMake check also needs an `XCODE_VERSION` value; use the
version of the Command Line Tools installed on your machine (for example,
`16.0`).

### Build:

#### macOS (Apple silicon)

From the `VST3` directory:

```sh
XCODE_VERSION=16.0 cmake --preset macos-arm64
cmake --build ../build/macos-arm64 --parallel 2
```

Replace `16.0` with your installed Command Line Tools version if needed.

#### Other platforms

From the repository root, configure and build with CMake, providing the VST3
SDK path if it is not available at the default location:

```
cmake -S VST3 -B build -Dvst3sdk_SOURCE_DIR=/path/to/vst3sdk
cmake --build build
```

### UI

For the User Interface VSTGUI 4.11 or newer is required when building, otherwise the default host view will be shown. Build with `-DSMTG_ADD_VSTGUI=OFF` to build without the editor.

# The original info about it:

Livecut
=======

Livecut is based on [BBCut](http://www.cus.cam.ac.uk/~nc272/papers/pdfs/bbcutlib.pdf) the BreakBeat Cutting library written by [Nick Collins](http://www.cus.cam.ac.uk/~nc272/) for [SuperCollider](http://supercollider.sourceforge.net/)

The BBCut Library began out of work on an algorithm to simulate the automatic cutting of breakbeats in the style of early jungle or drum and bass, Nick Collins.

Livecut is only a small subset of what is possible with BBCut, but as it is available as a VST plugin, it is much easier to start experimenting with it.

It is a live beat-slicer but instead of manipulating equal chunks of audio like most beatslicer do, it works on the notion of audio *cuts* whose length and number of repetition depends on the context and the cutting procedure. 
*Cuts* are organized in *blocks* which then form a *phrase*. see Image below. And each phrase can be ended by a *roll* or *fill*.
