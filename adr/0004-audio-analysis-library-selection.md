# ADR 0004: Audio Analysis Library Selection

## Status

Decided

## Context

We need to extract BPM, musical key, beat grid, and structural cues (intro/outro/drop) from MP3 files. No single library covers all needs — we use a combination.

## Decision Drivers

- **Accuracy**: Reliable BPM and key detection for electronic/dance music.
- **Performance**: Fast enough to scan large libraries (1000+ tracks).
- **C++ compatibility**: Native C/C++ APIs, no Python runtime.
- **Licensing**: Acceptable for the project (GPL-3.0 is fine).

## Considered Options

| Library | Strengths | Weaknesses |
|---------|-----------|------------|
| Aubio | BPM, beats, onsets — lightweight, real-time | No key detection, no structural analysis |
| libkeyfinder | Key detection — used by Mixxx | Only does key, needs FFTW3 |
| Essentia | Everything — BPM, key, segmentation, ML | AGPL, heavy deps, complex build |
| Librosa | Feature-rich | Python only |

## Decision

Use a **two-library approach** plus custom energy analysis:

### BPM + Beat Grid + Onsets: Aubio

- `aubio_tempo` for BPM and beat positions
- `aubio_onset` for transient detection
- Lightweight C library, already installed via brew
- Phase 2: CLI-based (`aubio tempo -i file`), Phase 3: C API for precision

### Key Detection: libkeyfinder

- Chromagram → key profile matching
- Used in production by Mixxx DJ software
- Outputs standard keys (C major, Am, etc.) — we map to Camelot notation
- Install via `brew install libkeyfinder`

### Structural Cue Points: Custom Energy Analysis

- Compute RMS energy envelope over beat-aligned windows
- Detect sections by energy transitions:
  - **Intro**: low energy at start
  - **Buildup**: rising energy
  - **Drop**: sudden high energy after buildup
  - **Breakdown**: energy dip mid-track
  - **Outro**: declining energy at end
- Loop suggestions: identify stable-energy sections at bar boundaries (4/8/16/32 bars)
- No external dependency — pure DSP on decoded PCM

### Future: ML-based segmentation

- If energy-based detection proves insufficient, evaluate Essentia's TensorFlow models or the `all-in-one` Python tool as an offline pre-processing step.

## Consequences

- Two system dependencies: Aubio (GPL-3.0) + libkeyfinder (GPL-3.0).
- Cue point detection is custom code — needs tuning per genre.
- Camelot wheel mapping is a simple lookup table we maintain.
