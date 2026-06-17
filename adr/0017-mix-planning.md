# ADR 0017: Mix Planning

## Status

Decided

## Context

A DJ mix is not random — track order, transition timing, and transition type all matter. We need a planning step that computes the entire mix before playback starts, so the player can execute it mechanically without real-time decisions.

## Decision

### MixPlanner generates a MixPlan

```text
TrackMeta[] → filter by BPM → sort by key → assign transitions → MixPlan
```

### Track selection algorithm

1. **Filter**: only tracks within ±8% of target BPM (e.g. 128 BPM → 118-138 BPM range)
2. **Shuffle** candidates randomly
3. **Greedy key matching**: starting from a random track, always pick the next track with the best Camelot compatibility score
4. **No repeats**: each track is used at most once

### MixStep

Each step in the plan contains:

| Field | Description |
|-------|-------------|
| `track_idx` | Index into the track library |
| `cue_in` | Where to start playing (seconds) — typically `mix_in` from analysis |
| `cue_out` | Where to start mixing out (seconds) — typically `mix_out` from analysis |
| `loop_start/end` | Loop region for extending (from analysis) |
| `transition` | Which transition type to use (randomly assigned) |
| `playback_rate` | Tempo adjustment factor (`target_bpm / track_bpm`) |

### Execution

The player:

1. Prints the full plan before starting
2. Loads track on deck A, cued to `cue_in`
3. Plays until `cue_out` is reached
4. Loads next track on deck B, starts transition
5. Applies EQ automation from the transition's curves
6. When transition completes, swaps decks (B becomes main)
7. Repeats from step 3

### Plan visibility

The plan is printed before playback:

```text
=== Mix Plan (12 tracks @ 128 BPM) ===

  1. Above & Beyond - Sun & Moon (Club Mix)
     130.2 BPM → 128 (rate 0.983)  Key: Gbm [11A]  Play: 0:01 → 6:40
     ↔ bass_swap (16 bars)

  2. Tritonal - Shivohum (Extended Mix)
     125.8 BPM → 128 (rate 1.017)  Key: Gbm [11A]  Play: 0:29 → 5:53
     ↔ eq_fade (32 bars)
```

## Consequences

- Mix is deterministic — same library + same BPM = same plan (with same random seed).
- Plan can be inspected before playback — no surprises.
- Future: allow manual plan editing (reorder tracks, change transitions).
- Future: smarter transition selection based on energy profiles and genre.
- The ±8% BPM filter may exclude tracks. If no tracks match, all tracks are used as fallback.
