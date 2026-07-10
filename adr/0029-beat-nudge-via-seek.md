# ADR-0029: Beat Nudge via Seek

## Status

Accepted

## Context

During a transition the DJ needs to correct beat alignment between outgoing and incoming tracks. Physical decks allow nudging the platter — a momentary push that shifts the phase without changing pitch. We need an equivalent in software.

## Decision

Implement nudge as a direct `seek_to(position ± offset)` on the incoming deck. The time-stretch engine (Signalsmith Stretch) maintains pitch independence.

- `↑` = nudge forward (incoming track advances)
- `↓` = nudge backward (incoming track delays)
- Base step: 5ms. Rapid presses (<300ms apart) double the step up to 40ms max.
- After nudge, rate stays unchanged — it's a one-shot phase correction.

## Rationale

- **Seek over temporary rate change**: a rate bump (e.g. 1.01× for 50ms) is harder to control precisely and accumulates floating-point drift. Seek gives exact ms-level control.
- **No audible artifact**: Signalsmith Stretch uses overlapping granules (~20-50ms window). A 5-40ms seek falls within the overlap, producing no click or discontinuity.
- **Pitch-independent**: the stretch engine runs at the same rate before and after the seek. Only phase shifts, not pitch — identical to nudging a physical record.
- **Acceleration on repeat**: matches tactile expectation — light tap = small correction, sustained pressure = larger correction.

## Consequences

- Nudge only affects the incoming deck (the one being mixed in)
- Works during MIXING state only (no incoming deck during PLAYING)
- Nudge amount is not persisted — it's a live performance correction
- Future: emit nudge events to TUI for visual feedback
