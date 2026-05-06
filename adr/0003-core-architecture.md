# ADR 0003: Core Architecture — MVP Roadmap

## Status

Decided

## Context

The project is large and complex. We follow a phased approach where each phase delivers a working product.

## Phases

### Phase 1: Basic MP3 Player ✅

- Sequential playback via macOS `afplay`
- Directory scanning, shuffle playlist
- BPM detection via Aubio CLI + filename fallback

### Phase 2: Real Audio Engine ✅

- In-process audio via miniaudio + minimp3
- Two-deck architecture with crossfade
- Pitch-independent time-stretching (Signalsmith Stretch)
- 3-band EQ per deck (low/mid/high)
- Looping support

### Phase 3: Analysis + Smart Mixing ✅

- Offline analysis: BPM, key, energy, cue points, loops (`scan` command)
- JSON sidecar storage with incremental rescans
- ID3 tag reading + filename parsing + configurable cleanup
- Key detection via libkeyfinder
- Camelot wheel for harmonic mixing
- MixPlanner: track selection by key/BPM, 5 transition types
- Deterministic mix plan generation and execution
- Library view (`list`) and duplicate detection (`dupes`)

### Phase 4: DMX + Hardware + Autopilot (Planned)

- DMX/Art-Net lighting control synced to audio events
- MIDI/HID hardware controller support
- Autopilot state machine
- TUI dashboard (FTXUI)
- Optional web interface

## Consequences

- Each phase is independently testable and deployable.
- The DI architecture (interfaces) ensures components can be swapped per phase.
