# Kinetic Panner

An auto-panner whose movement is driven by the energy of the audio. Quiet passages sit at
each channel's **path start**; as the signal gets louder, each channel slides toward its
**path end**. Left and right input channels get independent paths, so the same plugin can
widen on loud hits, swing a mono source across the field, or bounce drums between sides.

Formats: VST3 and Standalone everywhere, plus AU on macOS. Mono or stereo in, stereo out,
optional stereo sidechain.

## Controls

**Detector** (what the plugin listens to)
- **Detector**: Peak (snappy) or RMS (smoother, closer to perceived loudness).
- **Attack / Release**: how fast the energy follower rises and falls.
- **Sensitivity**: gain into the detector only (does not change the audio).
- **Threshold**: level where movement starts.
- **Range**: how many dB above threshold it takes to reach full energy.
- **Curve**: negative reacts early (moves on quiet material), positive saves movement for peaks.
- **Sidechain**: let another track's signal drive the movement (route it to the plugin's sidechain input in your DAW).

**Motion**
- **Follow**: energy sets the position directly. Quiet = start, loud = end.
- **Travel**: energy sets the *speed*; the sound ping-pongs between start and end, faster when louder and standing still in silence. **Travel Rate** is the speed at full energy.
- **Flip**: each detected hit jumps to the opposite end of the path. **Hit Sens** sets how big a jump in level counts as a hit.
- **Glide**: smoothing on the position so movement never clicks.
- **Invert**: swap which end quiet and loud map to.

**Paths**: L Start / L End and R Start / R End, from 100L to 100R. With mono input only the L path is used.

**Output**: Pan Law (-3, -4.5 or -6 dB centre), Mix (dry/wet), Output gain.

The display shows the energy meter on the left, each channel's path as a rail (hollow dot = start,
filled = end), and the live position of each channel with a short trail.

## Installing in Logic (macOS), the quick way

Every push to `main` publishes ready-built plugins to the
[kinetic-panner-latest release](https://github.com/TheSpeculator22/claudebotbuilds/releases/tag/kinetic-panner-latest).
To install the Audio Unit, quit Logic, open Terminal and paste:

```sh
curl -fL -o /tmp/KineticPanner-mac-AU.zip https://github.com/TheSpeculator22/claudebotbuilds/releases/download/kinetic-panner-latest/KineticPanner-mac-AU.zip && mkdir -p ~/Library/Audio/Plug-Ins/Components && rm -rf ~/Library/Audio/Plug-Ins/Components/"Kinetic Panner.component" && ditto -x -k /tmp/KineticPanner-mac-AU.zip ~/Library/Audio/Plug-Ins/Components/ && killall -9 AudioComponentRegistrar 2>/dev/null; echo "Installed Kinetic Panner"
```

Run the same line again to update to a newer build. Then open Logic and find it under
**Audio FX > Audio Units > Audio Tools > Kinetic Panner**.

(If you download the zip in a browser instead, macOS quarantines it and Logic won't load it.
Clear that with `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Kinetic Panner.component"`.)

## Building it yourself on macOS

1. Open Terminal, `cd` into this folder, and run `bash build-mac.sh`.
2. The first time, macOS may ask to install the **Command Line Tools**. Click Install, wait, then run the script again.
3. The script builds the plugin, installs it to `~/Library/Audio/Plug-Ins/Components/`, and runs
   Apple's `auval` check (the same validation Logic does).
4. In Logic, open an Audio FX slot: **Audio Units > Audio Tools > Kinetic Panner**. Use it on a
   stereo track, or pick the Mono > Stereo version on a mono track.
   If it's missing, use **Logic > Settings > Plug-in Manager > Reset & Rescan Selection**.

To drive it from another track in Logic, use the **Side Chain** menu at the top of the plugin
window, then switch on **Sidechain** in the Detector section.

## Building (any platform)

Needs CMake 3.22+ and a C++17 compiler (Xcode Command Line Tools on macOS, Visual Studio 2022 on Windows).
JUCE 8 is downloaded automatically on first configure.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release        # DSP unit tests
```

Plugins land in `build/KineticPanner_artefacts/Release/`. On macOS they are also copied
automatically to `~/Library/Audio/Plug-Ins/`. On Windows copy the VST3 to
`C:\Program Files\Common Files\VST3\`.

To use an existing JUCE checkout: `-DJUCE_DIR=/path/to/JUCE`.

If this folder is pushed to GitHub, `.github/workflows/kinetic-panner.yml` (at the repo root) builds macOS (VST3 + AU,
universal, validated with auval) and Windows (VST3) binaries and attaches them to the run.
Binaries downloaded that way are unsigned, so clear the quarantine flag before Logic will load them:
`xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Kinetic Panner.component"`

## Layout

- `build-mac.sh`: one-step macOS build, install and validation
- `Source/PannerEngine.h`: all DSP, JUCE-free and unit-tested
- `Source/PluginProcessor.*`: parameters, bus layout, state
- `Source/PluginEditor.*`: UI and visualiser
- `Tests/EngineTests.cpp`: headless DSP tests

Note: JUCE is licensed under AGPLv3 or a commercial licence. Fine for personal use; check
JUCE's terms before distributing binaries.
