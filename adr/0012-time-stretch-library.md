# ADR 0012: Time-Stretch Library Selection

## Status

Decided

## Context

DJ mixing requires tempo adjustment without pitch change. When matching a 128 BPM track to 140 BPM, the track must play faster but the vocals and instruments should stay at the same pitch. This is called pitch-independent time-stretching.

## Considered Options

### 1. Rubber Band Library

- **Quality**: Highest — R3 engine excellent for music.
- **License**: GPL-2.0+ or commercial (paid).
- **API**: C++ classes, C bindings, real-time mode available.
- **Verdict**: Best quality but GPL forces the entire project to be GPL, or requires a commercial license.

### 2. SoundTouch

- **Quality**: Good, ~100ms latency, some artifacts on extreme ratios.
- **License**: LGPL-2.1 (dynamic linking OK for proprietary use).
- **API**: Simple C++ class.
- **Verdict**: Proven but older design, LGPL adds linking constraints.

### 3. Signalsmith Stretch

- **Quality**: Good — claims faster than librosa phase vocoder with higher perceived quality.
- **License**: **MIT** — fully permissive.
- **API**: Modern header-only C++, `process()` with `splitComputation()` for real-time.
- **Verdict**: Best license, modern API, good quality.

## Decision

**Signalsmith Stretch** — MIT license, header-only (drop into `vendor/`), modern C++ API, real-time capable. No licensing complications.

If quality proves insufficient for extreme tempo changes (>±15%), we can evaluate Rubber Band with a commercial license as a drop-in replacement — the interface boundary (`ITimeStretcher`) makes this a swap.

## Usage Pattern

```cpp
signalsmith::stretch::SignalsmithStretch stretch;
stretch.presetDefault(channels, sampleRate);
stretch.setTransposeFactor(1.0);  // no pitch change
float rate = target_bpm / track_bpm;
// In audio callback:
stretch.process(input, inputSamples, output, outputSamples);
```

## Consequences

- Single header file in `vendor/signalsmith-stretch/`.
- MIT license — no restrictions on project licensing.
- Quality to be validated with real tracks at various tempo ratios.
