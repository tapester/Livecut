# Livecut VST3 Version

This is a version of LiveCut adapted for the VST3 SDK. The Juce dependency was removed.
The original VST plug-in was written by Remy Muller.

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
