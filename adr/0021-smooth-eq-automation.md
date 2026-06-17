# ADR-0021: Smooth EQ Automation

## Status

Accepted

## Context

EQ changes during transitions were applied as discrete steps at phrase boundaries (every 8 bars ≈ 15 seconds). This caused audible jumps — the bass would suddenly appear or disappear rather than fading smoothly.

## Decision

Compute EQ target values continuously based on transition progress `p = elapsed / duration`, then lerp the actual EQ toward the target every main-loop iteration (~10ms):

```text
actual = actual + (target - actual) * 0.2
```

The 0.2 factor means the EQ reaches 87% of target in 5 iterations (50ms) and 98% in 10 iterations (100ms). This is fast enough to follow the transition curve but slow enough to avoid clicks.

Target curves remain the same two-phase design:

- **First half (p 0→0.5)**: outgoing bass fades, incoming bass/mids/highs creep in
- **Second half (p 0.5→1.0)**: outgoing fully fades, incoming reaches unity

## Rationale

- Per-frame interpolation eliminates audible steps
- Exponential lerp is computationally trivial (one multiply-add per parameter per frame)
- No need for sample-accurate automation — 10ms granularity is inaudible for EQ changes
- The lerp acts as a natural smoothing filter, preventing clicks even if targets change abruptly

## Consequences

- EQ faders in the TUI now show smooth movement instead of jumps
- Transition sounds more professional — gradual blend rather than stepped
- The 0.2 lerp factor may need tuning for different transition types (e.g., drop_swap wants faster response)
