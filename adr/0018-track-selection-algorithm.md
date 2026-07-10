# ADR 0018: Track Selection Algorithm

## Status

Decided

## Context

Track selection is the core of an autonomous DJ. It's not random — professional DJs follow an energy journey, key progression, and genre-specific patterns. We need an algorithm that produces musically coherent mixes.

## Decision

### Energy Journey

A mix follows a narrative arc with 4 phases:

| Phase | Position | Energy | Purpose |
|-------|----------|--------|---------|
| Warm-up | 0-20% | 0.3-0.5 | Set the mood, groove-focused |
| Build | 20-50% | 0.5-0.8 | Gradually increase intensity |
| Peak | 50-80% | 0.8-1.0 | Maximum energy, big tracks |
| Cool-down | 80-100% | 0.6-0.3 | Wind down, emotional tracks |

The target energy at position `p` (0.0-1.0) follows a curve:

```text
energy(p) = sin(p * π) * 0.5 + 0.3    // peaks at 0.8 in the middle
```

### Track Selection Algorithm

For each slot in the mix:

1. **Compute target energy** from the energy curve at this position
2. **Filter candidates**:
   - BPM within ±8% of target
   - Not already used
3. **Score each candidate** (lower = better):
   - Energy match: `|track_energy - target_energy| * 3.0`
   - Key compatibility: Camelot score (0/1/2/-1) mapped to (0/0.5/1.5/4.0)
   - Key streak penalty: if 3+ tracks in same key area, penalize same-key by +2.0
   - Artist repeat penalty: same artist within last 3 tracks → +3.0
4. **Select best scoring track**

### Key Progression Rules

- Prefer Camelot-compatible keys (same, relative, adjacent)
- After 3 tracks in the same key area, force a key shift (adjacent only)
- Clockwise movement (+1 on wheel) for energy building
- Counter-clockwise (-1) for cool-down

### Genre-Specific BPM Ranges

| Genre | BPM Range | Typical Transition |
|-------|-----------|-------------------|
| Deep house | 120-124 | long_blend (64 bars) |
| House | 124-128 | bass_swap (16 bars) |
| Progressive | 126-132 | eq_fade (32 bars) |
| Trance | 130-140 | long_blend / filter_sweep |
| Tech house | 124-130 | bass_swap (16 bars) |

### Track Energy Score

Computed from the analysis energy profile:

```text
track_energy = mean(energy_profile)    // average RMS energy across all bars
```

This is already available in the JSON sidecar.

### Transition Selection

Instead of random, match transition type to context:

- Energy increasing → bass_swap or filter_sweep (punchy)
- Energy stable → eq_fade (smooth)
- Energy decreasing → long_blend (gradual)
- Big energy jump → drop_swap (dramatic)

## Consequences

- Mix quality depends heavily on energy profile accuracy.
- The algorithm is deterministic with a given seed — reproducible mixes.
- Small libraries (<20 tracks) may not have enough candidates for ideal selection.
- Genre detection is not implemented — BPM range is used as a proxy.
