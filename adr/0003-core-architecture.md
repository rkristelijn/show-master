# ADR 0003: Core Architecture - MVP Roadmap

## Status

Proposed

## Context

The project is large and complex (Audio + DMX + Hardware). We need an incremental approach to avoid "scope creep" and ensure we deliver a working product early.

## Decision Drivers

- **Iterative Delivery**: Moving from a simple player to an autonomous DJ.
- **Modularity**: Ability to swap the audio engine or hardware interface without rewriting the core logic.

## Decision

We will follow a phased MVP approach:

### Phase 1: MVP - Basic MP3 Player

- **Goal**: Play MP3 files sequentially.
- **Core**: Simple audio output loop.
- **Interface**: Basic TUI.

### Phase 2: MVP - Audio Analysis Integration

- **Goal**: Add BPM and Key detection.
- **Core**: Integration of an analysis engine (e.g., Aubio).
- **Logic**: Basic playlist generation based on BPM.

### Phase 3: Full Show-Master

- **Goal**: DMX, Hardware Controllers, and Autopilot.
- **Core**: DMX/MIDI drivers and automation algorithms.

## Consequences

- Development focus remains on the audio engine foundation before attempting complex hardware integration.
