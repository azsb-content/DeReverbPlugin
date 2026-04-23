# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

DeReverb is a JUCE-based audio plugin (VST3 / AU / Standalone) that reduces reverberation using STFT-based spectral subtraction. The entire DSP and UI lives in four files under `Source/`.

## Build Commands

**Prerequisites:** CMake 3.22+, a C++17 compiler, and either JUCE 8.0.4 checked out at `~/Documents/JUCE` or an internet connection (CMake will auto-download via FetchContent).

```bash
# Configure (macOS/Linux - Ninja or Make)
cmake -B build

# Configure (Windows - Visual Studio 2022 x64)
cmake -B build -G "Visual Studio 17 2022" -A x64

# Build Debug
cmake --build build --config Debug --parallel

# Build Release
cmake --build build --config Release --parallel
```

Build artifacts land in `build/DeReverb_artefacts/<Config>/`.

There is no test suite; CI validates successful compilation and artifact presence only.

## Architecture

### Signal Flow

```
AudioBuffer (per channel)
  → inFIFO (sliding window, fftSize=2048)
    → processFrame() every hopSize=512 samples (75% overlap)
      → Hann window
      → Forward real FFT (JUCE dsp, 2048-point)
      → Per-bin spectral subtraction using smoothed reverb estimate
      → Inverse real FFT
      → Hann window + overlap-add into outAccum (norm = 2/3 / fftSize)
  → outAccum (delayed by inFIFOLatency = fftSize - hopSize = 1536 samples)
  → dry/wet mix + output gain → AudioBuffer
```

### Key DSP Constants (`PluginProcessor.h`)

| Constant | Value | Purpose |
|---|---|---|
| `fftOrder` | 11 | 2^11 = 2048-point FFT |
| `fftSize` | 2048 | Frame length |
| `hopSize` | 512 | 75% overlap (fftSize/4) |
| `inFIFOLatency` | 1536 | Reported plugin latency (fftSize - hopSize) |
| `numBins` | 1025 | fftSize/2 + 1 |

### Parameters (`PluginProcessor.cpp` → `createLayout()`)

| ID | Range | Default | Description |
|---|---|---|---|
| `amount` | 0.0–1.0 | 0.5 | Fraction of estimated reverb energy subtracted |
| `rt` | 0.05–2.0 s | 0.5 | RT60 used to compute per-frame exponential decay coefficient |
| `drywet` | 0.0–1.0 | 1.0 | Dry/wet mix (0 = fully dry, 1 = fully processed) |
| `outgain` | -24–+24 dB | 0.0 | Output level |

Parameters are managed by `juce::AudioProcessorValueTreeState` (public member `parameters` on the processor). The editor binds sliders via `SliderAttachment`; the processor accesses raw values through cached `juce::AudioParameterFloat*` pointers.

### Reverb Estimation

The per-bin reverb estimate is an IIR smoother of past spectral energy:

```
reverbEstimate[k] = decayCoeff * reverbEstimate[k] + (1 - decayCoeff) * magSq
```

`decayCoeff` is derived from the RT60 parameter and hop duration:

```
decayCoeff = 10^(-3 * hopTime / rt)   // hopTime = hopSize / sampleRate
```

Spectral subtraction applies a -20 dB floor (`floorGain = 0.1`) to prevent musical-noise artifacts.

### State Persistence

`getStateInformation` / `setStateInformation` serialize `parameters.state` as XML via JUCE's `copyXmlToBinary` / `getXmlFromBinary`.

### Editor Layout (`PluginEditor.cpp`)

Fixed 520×240 px window. After a 32 px header ("DeReverb v0.1"), four equal-width lanes hold label + rotary knob in left-to-right order: Amount → Reverb Time → Dry/Wet → Output. Background color is `0xff202428`.

## CI/CD

`.github/workflows/build-windows.yml` runs on pushes to `main`/`master` and manual dispatch. It builds Release on `windows-latest` with Visual Studio 2022 x64 and uploads VST3 and Standalone as GitHub Actions artifacts.

## JUCE Version

Pinned to **8.0.4**. When modifying `CMakeLists.txt`, keep the `GIT_TAG` in sync with any local JUCE install to avoid ABI mismatches.
