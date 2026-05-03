# ADR 0002: Language and Build System

## Status

Proposed

## Context

The project requires high performance for real-time audio analysis, low-latency hardware control (DMX/MIDI), and efficient processing of large music libraries.

## Decision Drivers

- **Performance**: Minimal overhead for audio processing.
- **Interoperability**: Ability to interface with C-based audio/DML libraries.
- **Maintainability**: Robust build process and dependency management.

## Decision

- **Language**: **C++20**. It provides the necessary performance and control over memory/latency while offering modern features for complex logic.
- **Build System**: **CMake**. It is the industry standard for C++ and manages complex dependencies (like Audio libraries) across different environments.
- **Package Management**: **vcpkg** or **Conan** (to be decided based on library availability).

## Consequences

- Increased complexity in managing memory and pointers compared to higher-level languages.
- Stronger reliance on a well-configured CMake toolchain to handle external libraries (DMX, Audio, etc.).
