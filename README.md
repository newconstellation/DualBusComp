# Dual Bus

A dual-path bus compressor: a clean glue compressor (Path A), a character parallel compressor (Path B) and a dry path in one engine, summed sample-aligned. In-house tool for the studio. JUCE 9, VST3 and AU.

![Main page](docs/screenshots/main.png)

This is **phase 1 (MVP)** of the feature spec. The look is the Graphite MK II design with hardware-style parts: a steel VU gain-reduction meter and blue LED-ring knobs on Path A, a tube meter (needle = gain reduction, bar = drive added; the tubes glow when saturation is engaged) and fire-ring knobs on Path B, steel fader modules with a stereo level ladder on the left and gain reduction on the right, all on brushed graphite.

![Advanced drawer open](docs/screenshots/drawer.png)

## What's in phase 1

| Area | Phase 1 |
|---|---|
| Path A | Single mode (VCA 2500-style, Opto Solid-state LA-3A-style, Opto Tube LA-2A-style) and dual stage (opto body into peak catcher). Detector blend (RMS to peak), stage order (opto first / peak first), peak offset, peak ratio, catcher character (VCA or FET). Insert / Parallel switch; the Dry fader only works in Parallel. |
| Path B | Single-band smash: Tape/tube smash (Fatso-style) or FET (1176-style), All buttons mode, drive (pre or post the compressor), warmth (HF soft clip). |
| Linking | Independent or B follows A (Scale 1x to 5x, Amount = how much of B's GR follows A). |
| Sidechain | Per path: HPF 20 to 300 Hz (6/12/24 dB/oct), LPF 2 to 20 kHz, stereo link 0 to 100%, Listen. Graphical filter response with draggable points in the Advanced drawer. |
| Phase coherence | One oversampler (1x/2x/4x/8x, linear-phase FIR, integer latency) shared by dry, A and B; the paths are summed before the single downsampler. All colour stages are applied as residue (`x + hp(f(x) - x)`), so they add no phase shift against dry. Latency is re-reported to the host when oversampling changes. |
| Output | Input trim, Dry / A / B level faders, output trim, auto-gain (off / on / frozen), Match (trims output to the bypassed LUFS-S), soft clip, calibration (0 VU = -18 dBFS default). |
| Metering | VU-style GR meters per path (with body / catch split in dual stage), scrolling GR history, input and output LED meters, "vs bypass" loudness difference, output LUFS-S and peak. |
| Phase check | Null test: bypasses all gain reduction and colour and plays A + B against dry in inverse polarity. The VS BYPASS readout shows the residual. |
| Presets | 2500 + Fatso Mix Bus, LA-3A Guitar Bus, LA-2A Lead Vocal, Drum Smash (All Buttons), Init. |

Shown in the UI but greyed out until phase 2: key input and ducking, detector M/S weighting.

## Building

Requirements: CMake 3.22+, a C++20 compiler, and Xcode on macOS. JUCE 9.0.7 is fetched automatically.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release            # macOS: add -G Xcode
cmake --build build --config Release --target DualBus_AU DualBus_VST3 DualBusTests
```

Use `-DDBC_JUCE_PATH=/path/to/JUCE` to build against a local JUCE checkout instead of downloading it.

Outputs land in `build/DualBus_artefacts/Release/` (`AU/Dual Bus.component`, `VST3/Dual Bus.vst3`, `Standalone/`).

### Installing on the studio Macs

Use the signed and notarized installer. It puts the AU and VST3 in `/Library/Audio/Plug-Ins`, with no quarantine clearing needed. To make one:

```sh
packaging/build_installer.sh
```

The script builds a universal Release, runs the DSP tests, signs with the Developer ID certificates in the keychain, notarizes, staples and writes `dist/DualBus-<version>-macOS.pkg`. It needs notary credentials stored once on that Mac:

```sh
xcrun notarytool store-credentials dualbus-notary
```

Delete any older copy in `~/Library/Audio/Plug-Ins`, so the DAW does not see two.

#### Test builds from CI

Every push also builds AU and VST3 bundles in GitHub Actions (the **DualBus-macOS** artifact on the run page). Those are ad-hoc signed, not notarized, so after unzipping:

```sh
xattr -dr com.apple.quarantine "Dual Bus.component" "Dual Bus.vst3"
cp -R "Dual Bus.component" ~/Library/Audio/Plug-Ins/Components/
cp -R "Dual Bus.vst3" ~/Library/Audio/Plug-Ins/VST3/
killall -9 AudioComponentRegistrar   # so Logic rescans
```

## Tests

`DualBusTests` is an offline DSP test run in CI:

- **Null test** at 1x, 2x, 4x and 8x across seven configurations (insert, parallel, dual stage both orders, FET all buttons, B follows A at 5x, extreme levels): residual must be below -120 dBFS. It measures about -130 to -145 dBFS.
- Reported latency equals the measured impulse delay at every oversampling factor.
- Bypass returns the input delayed by exactly the reported latency.
- Static curve (4:1, 10 dB over: 7.5 dB GR), dual-stage split (body works near threshold, catcher grabs transients), B follows A scaling.
- Random settings, odd block sizes, mono and stereo, 44.1 to 192 kHz: no NaN or inf.
- LUFS-S meter reads a -20 dBFS 1 kHz stereo sine as -20 LUFS.

CI also runs `auval` on the AU and pluginval at strictness 10 on the VST3 (both pass locally on Linux for VST3).

## Code layout

```
Source/
  Params.*            parameter IDs and layout (IDs are permanent: never rename)
  Presets.*           factory presets
  PluginProcessor.*   APVTS, latency reporting, Match, A/B snapshots
  PluginEditor.*      window, scaling, 60 Hz meter refresh
  dsp/
    Engine.*          oversampling, sidechains, Path A/B, linking, sum, auto-gain, bypass
    Compressors.*     gain stage (detector, curve, character ballistics) and character colour
    Filters.h         biquads, sidechain filter, smoothers
    Saturation.h      residue-style saturation, soft clip, calibration
    Loudness.*        BS.1770 LUFS-S meter
  ui/                 Graphite MK II look: widgets, main page, advanced drawer
tests/
  DspTests.cpp        offline tests (null test etc.)
  Snapshot.cpp        renders the editor to PNG (-DDBC_BUILD_SNAPSHOT=ON)
```

Fonts: Barlow, Michroma and EB Garamond (SIL Open Font License, see `Resources/fonts/`).
