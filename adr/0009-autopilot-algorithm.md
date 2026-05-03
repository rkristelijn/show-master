# ADR 0009: Autopilot Algorithm (Transition Logic)

## Status

Proposed

## Context

The 'Autopilot' needs to decide when to transition between tracks using the 'Harmonic Mixing' principle.

## Decision Drivers

- **Smoothness**: Transitions must be seamless and musically coherent.
- **Complexity**: Needs to account for BPM, Key, and track structure (intro/outro).

## Decision

Implement a **State-Machine based transition engine**. The engine will analyze the 'energy' and 'structure' of the upcoming track and trigger the crossfade during the 'outro' of the current track, ensuring the 'drop' of the new track aligns with the beat.

## Consequences

- Requires precise timestamping of audio features.
- Requires a robust queue management system.
