# ADR 0004: Audio Analysis Library Selection

## Status

Proposed

## Context

For Phase 2 of the MVP, we need to extract BPM, Key, and structural cues (intro/outro) from MP3 files. The library must be efficient, C++ compatible, and capable of feature extraction.

## Decision Drivers

- **Feature Set**: Ability to detect BPM, Key, and onset detection.
- **Performance**: Low computational overhead for scanning large libraries.
- **Integration**: Easy integration into a C++ build system (CMake).

## Considered Options

1. **Essentia**: Extremely powerful, high-level features, but complex C++ integration and heavy dependencies.
2. **Aubio**: Lightweight, C-based, great for real-time onset and BPM detection, easy to integrate into C++.
3. **Librosa (Python wrapper)**: Very feature-rich but requires a Python runtime, which contradicts our C++ performance goal.

## Decision

We will target **Aubio** for the initial implementation due to its lightweight nature and excellent C/C++ compatibility for core features like BPM and onset detection. If more advanced harmonic analysis is required later, we will evaluate adding Essentia as a modular component.

## Consequences

- Limited high-level feature extraction compared to Essentia.
- Requires careful management of signal processing buffers in C++.
