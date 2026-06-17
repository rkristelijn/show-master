# ADR-0020: Beat Synchronization and Phase Lock

## Status

Accepted

## Context

When mixing two tracks, the kicks must align. The previous approach started the incoming track at `first_beat` without considering the outgoing track's current phase position, causing audible beat misalignment.

The beat counter in the TUI also drifted because it used wall-clock elapsed time instead of the deck's actual sample position.

## Decision

### Beat counter

Derive beat position from the deck's source audio position divided by the source BPM beat duration:

```text
beats = (deck.position_sec() - track.first_beat) / (60 / track.bpm)
beat_in_phrase = floor(beats) % 32
```

This tracks the actual audio being rendered, not wall-clock time.

### Phase lock on transition

When loading the incoming track, calculate the outgoing deck's phase within its bar:

```text
out_phase = out_position mod bar_duration_at_source_bpm
```

Then offset the incoming track's start position by the equivalent phase:

```text
cue_pos = first_beat + phase_offset
```

This ensures downbeats of both tracks align from the first frame.

## Rationale

- Source position is authoritative: the audio callback advances it sample-by-sample
- Wall-clock time drifts due to thread scheduling, buffer sizes, and time-stretch latency
- Phase lock via modulo is simple and exact — no PLL or feedback loop needed
- Works regardless of BPM difference (time-stretch handles the rate)

## Consequences

- Beat counter is now sample-accurate (within one audio buffer, ~12ms at 512 frames)
- Phase lock assumes both tracks have accurate `first_beat` values from aubio analysis
- If `first_beat` is wrong, the phase lock will be consistently wrong — fix requires better beat detection
