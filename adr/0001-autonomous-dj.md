# ADR-001: Autonomous DJ — From Manual Planning to Self-Driving Mix

**Date:** 2026-05-03
**Status:** Accepted
**Author:** Gius + Kiro

## Context

Show-master can scan, analyze (BPM, key, energy, cue points), and play mixes with beat-synced transitions. But the mix planning is naive: one flat target BPM, energy selection via a sine curve, and transition choice based only on energy delta.

Real DJ sets (documented in "Gius' Earcandy Shows.xlsx" across 15 shows) reveal what's actually needed:

- **Gradual BPM journey** — not one target, but 120→128→134→137 over the set
- **Mood awareness** — "Deep", "Up", "Power", "Dark", "Explode!" are feelings, not just loudness
- **Phrase-perfect sync** — 8-bar patterns with occasional 4-beat pickups that must be detected
- **Melody-aware mixing** — you can't blend over a melody; you need to know where "mixable zones" are
- **Smart transitions** — "met low pass filter doorhalen", "in 1 keer eruit trekken", "loop 32 beats 1x"
- **Live steering** — "deeper", "harder", "now this track" — the DJ gives direction, the system executes

## Decision

Evolve show-master into an autonomous DJ that only needs occasional steering. Seven implementation steps, each building on the previous.

### Step 1: Mood Analysis (valence + intensity)

Add spectral analysis during `scan` to classify each track on two axes:

| Axis | Range | Low | High |
|------|-------|-----|------|
| **Valence** | −1 to +1 | dark, melancholic | bright, uplifting |
| **Intensity** | −1 to +1 | ambient, chill | driving, hard |

Derived from:

- **Spectral centroid** (brightness) — high frequencies = brighter = higher valence
- **Low-mid energy** (200–800Hz warmth) — more = deeper = lower valence
- **Vocal presence** (1–4kHz) — more = emotional/melodic
- **Onset density** (drive) — more onsets = higher intensity
- **Key mode** — major = +valence bias, minor = −valence bias

Stored in TrackMeta as `float valence, intensity;`

### Step 2: Phrase Grid + Pickup Detection

After beat grid detection, analyze the pattern:

- Find where the 8-bar (32-beat) pattern stabilizes
- Detect if there's a 4-beat or 8-beat pickup before the first full phrase
- Store `phrase_offset` (beats before first full phrase boundary)
- Validate: does the pattern hold through the whole track, or are there irregular sections?

This fixes beat-sync issues where the first beat isn't the first *phrase* beat.

### Step 3: Melody Onset Detection (Mixable Zones)

Compute spectral flux in two bands:

- **Percussion band**: 20–200Hz (kick, bass)
- **Melody band**: 300Hz–4kHz (vocals, synths, pads)

Where melody band dominates → "melodic section" (don't mix here)
Where percussion band dominates → "mixable zone" (safe to blend)

Store as `vector<MixableZone>` with start/end times. The intro and outro should ideally be mixable zones.

### Step 4: BPM Curve in Planner

Replace single `target_bpm` with a BPM curve:

- `bpm_start` (warm-up BPM, e.g. 120)
- `bpm_peak` (peak BPM, e.g. 136)
- `bpm_end` (cooldown BPM, e.g. 128)

Each track gets its own `play_bpm` based on its position in the set. Tracks are filtered/sorted by proximity to the curve at their slot.

### Step 5: Smarter Transition Selection

Use analysis data to pick transitions:

| Outro content | Intro content | Best transition |
|---|---|---|
| Beats only | Beats only | bass_swap, eq_fade |
| Melody until end | Beats only | filter_sweep, drop_swap |
| Beats only | Melody from start | short blend, quick cut |
| Both melodic | — | drop_swap (can't blend melodies) |
| Both deep mood | Both deep mood | long_blend |
| Energy spike incoming | — | drop_swap at the drop |

Also consider: mood similarity (smooth blend for similar moods, harder cut for mood shifts).

### Step 6: Live Controls via stdin

Non-blocking stdin reader during playback. Commands:

| Command | Effect |
|---------|--------|
| `d` / `deeper` | Shift mood target toward lower valence |
| `h` / `harder` | Increase intensity target, faster BPM ramp |
| `m` / `melodic` | Prefer tracks with higher vocal presence |
| `n [name]` / `next` | Force specific track (or best match) as next |
| `s` / `skip` | Skip to next transition immediately |
| `x` / `extend` | Loop current track 16–32 more bars |
| `b 132` / `bpm` | Adjust BPM target |
| `?` / `status` | Show current state, next planned track |

### Step 7: Re-planning on the Fly

When a live command changes the mood/bpm/intensity target:

1. Current track continues playing normally
2. MixPlanner re-runs for remaining slots with updated parameters
3. Next transition uses the new plan
4. Smooth parameter interpolation (don't jump from "deep" to "hard" in one track)

## Implementation Order

```text
Step 1 (mood)  ──→ Step 4 (BPM curve) ──→ Step 6 (live controls)
     │                    │                       │
     ↓                    ↓                       ↓
Step 3 (melody) ──→ Step 5 (transitions) ──→ Step 7 (re-plan)
     │
Step 2 (phrase grid)
```

Steps 1–3 are offline analysis (extend `scan`). Steps 4–5 are planner logic. Steps 6–7 are runtime.

## Consequences

- **JSON sidecar grows**: new fields (valence, intensity, phrase_offset, mixable_zones). Backward compatible — old JSONs get new fields on next `scan`.
- **Scan time increases**: spectral analysis adds ~1–2s per track. Acceptable for offline analysis.
- **MixPlanner becomes stateful**: needs to track current mood/bpm targets for re-planning. Currently pure function.
- **Engine needs stdin thread**: non-blocking input alongside audio playback.
- **Better mixes**: the whole point. Transitions that respect melody boundaries, mood flow that makes sense, BPM journeys that build naturally.

## References

- Gius' Earcandy Shows.xlsx — 15 manually planned DJ sets with cue points, moods, transition hints
- Camelot wheel — harmonic mixing compatibility (already implemented)
- Spectral centroid — standard MIR feature for "brightness"
