# ADR 0015: Transition System

## Status

Decided

## Context

DJ transitions are not just crossfades — they involve EQ manipulation, timing, and different techniques depending on genre and energy. We need a system that models transitions as reusable, configurable entities.

## Decision

Each transition is a **struct** with:

- Name and duration (in bars)
- Start and end EQ states for both outgoing (A) and incoming (B) decks
- Linear interpolation between states during playback

### Transition Types

| Type | Bars | Outgoing (A) | Incoming (B) |
|------|------|-------------|-------------|
| **bass_swap** | 16 | Full → silent | No bass, partial mids → full |
| **eq_fade** | 32 | Full → silent | Minimal → full |
| **long_blend** | 64 | Full → faded | Barely there → full |
| **drop_swap** | 4 | Full → cut | Silent → full drop |
| **filter_sweep** | 8 | Full → only highs → cut | Partial → full |

### EQ State

```cpp
struct EqState {
  float low, mid, high, gain;  // 0.0 = kill, 1.0 = full
};
```

### Interpolation

At progress `p` (0.0 → 1.0):

```text
eq_a = lerp(a_start, a_end, p)
eq_b = lerp(b_start, b_end, p)
```

This is applied every 10ms in the playback loop.

## Consequences

- New transitions can be added as simple struct instances — no code changes needed.
- Linear interpolation is simple but may not match real DJ curves (exponential, S-curve). Can be extended later.
- Transitions are randomly assigned by MixPlanner. Future: match transition type to energy/genre context.
- The 3-band EQ in Deck (1-pole crossover at 200Hz and 3kHz) is simple but effective for bass swaps.
