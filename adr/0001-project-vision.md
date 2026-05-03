# ADR 0001: Project Vision - Show-Master

## Status

Decided

## Context

The goal is to develop an advanced, autonomous MP3 Auto-DJ system that not only mixes music but also controls physical hardware and lighting effects (DMX). The system must support both an "autopilot" mode (fully autonomous) and a "manual" mode (interactive control via custom hardware).

## Decision Drivers

- **Automation**: Scanning MP3s, analyzing BPM, Key, structural cues (intro, drop, outro), and genre.
- **Harmonic Mixing**: Utilizing the circle of fifths for seamless transitions.
- **Hardware Integration**: Support for custom controllers (rotary encoders, sliders) and DMX lighting control.
- **Performance**: C++ for maximum efficiency and low latency.
- **Interface**: Headless TUI with an optional Web interface for monitoring.

## Considered Options

1. **Software-only**: A standalone playlist generator. (Insufficient)
2. **Show-Master**: An integrated ecosystem of audio analysis, hardware actuation, and light choreography.

## Decision

We adopt the **Show-Master** vision: a C++ based system that bridges audio analysis with hardware actuation (DMX and custom controllers).

## Consequences

- Requires robust audio analysis libraries (BPM/Key/Feature detection).
- Requires integration of MIDI/DMX protocols.
- Complexity in synchronizing audio events with physical hardware movements.
