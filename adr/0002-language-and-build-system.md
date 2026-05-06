# ADR 0002: Language and Build System

## Status

Decided

## Context

The project requires high performance for real-time audio processing, low-latency hardware control (DMX/MIDI), and efficient processing of large music libraries. We need a build system that supports header-only and single-file libraries without complex dependency management.

## Decision Drivers

- **Performance**: Minimal overhead for real-time audio mixing and time-stretching.
- **Interoperability**: Ability to interface with C-based audio libraries (Aubio, miniaudio).
- **Simplicity**: Minimal build configuration — no CMakeLists.txt or Makefile maintenance.
- **Header-only preference**: Most dependencies are single-header, reducing build complexity.

## Considered Options

1. **C++20 + CMake + vcpkg**: Industry standard but heavy toolchain for a project that primarily uses header-only libs.
2. **C++17 + cpm**: Zero-config build via [cpm](../cpm), auto-detects sources, supports header-only libs natively.
3. **C++17 + Meson**: Modern alternative but less suited for the header-only approach.

## Decision

- **Language**: **C++17**. Provides structured bindings, `std::optional`, `std::filesystem`, and sufficient modern features without requiring C++20 compiler support.
- **Build System**: **cpm** (C Project Manager). Zero-config — no Makefile or CMakeLists.txt needed. Handles compile, test, lint, coverage, and formatting.
- **Dependencies**: Prefer **header-only / single-file** libraries that are dropped into the project. System libraries (Aubio, libkeyfinder) installed via Homebrew.

## Dependencies

| Library | Type | License | Purpose |
|---------|------|---------|---------|
| miniaudio | Single-header | MIT | Audio output, mixing, crossfade |
| minimp3 | Single-header | CC0 | MP3 decoding to PCM |
| Signalsmith Stretch | Header-only | MIT | Pitch-independent time-stretching |
| Aubio | System (brew) | GPL-3.0 | BPM detection, beat tracking, onsets |
| libkeyfinder | System (brew) | GPL-3.0 | Musical key detection |

## Consequences

- No CMake or vcpkg overhead — `cpm build` handles everything.
- Header-only libs are vendored in `vendor/` or `include/` — no external fetch step.
- System libs (Aubio, libkeyfinder) require `brew install` on macOS.
- C++17 is widely supported on macOS (clang) and Linux (g++).
