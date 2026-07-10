# ADR-0024: Spectral Novelty Phrase Detection

## Status

Accepted

## Context

The previous phrase/cue detection relied solely on energy envelope transitions (big rises = drops, big falls = breakdowns). This works for macro-structure (intro→drop→outro) but fails to detect phrase boundaries **within** a section where energy is stable.

Manual testing with ground-truth cue points revealed:

- Aubio's `tempo` command gives inaccurate BPM (126.19 vs actual 123-125), causing grid drift
- Phrase boundaries inside a high-energy section (e.g. between two drops) have no significant energy change — they're marked by spectral events: crash cymbals, drum fills, new layers entering

## Decision

### Phase 1 (implemented): Grid-based BPM

1. **BPM from beat grid**: Derive BPM from median of 4-beat spans of `aubio beat` output rather than trusting `aubio tempo`. Longer spans cancel onset-detection jitter.

2. **Spectral novelty scoring**: Compute per-bar spectral flux (weighted: bass×2, highs×1.5, mids×1). High values indicate something new started — crash, kick entry, layer change.

3. **Grid-aligned phrase detection**: Try all 8 possible bar-offsets for an 8-bar phrase grid. Pick the offset that maximizes cumulative novelty at boundaries.

### Phase 2 (next): Iterative anchor-based detection

Mirroring how a human DJ analyzes a track:

1. **Find first kick** — detect first low-frequency onset as anchor point
2. **Estimate local BPM** — from beat grid around the anchor
3. **Project phrase grid** — anchor + N×32 beats forward
4. **Validate each boundary** — score novelty/energy change at projected positions
5. **Confirmed boundaries become new anchors** — giving more precise local BPM
6. **Iterate** — recompute BPM between confirmed anchors, fill gaps

Key insight: BPM is **local**, not global. A track may accelerate (Eric Prydz - Opus) or have micro-timing variations. By working anchor-to-anchor, we automatically handle this.

### Assumptions

- 4/4 time signature (covers 99% of EDM)
- 1 phrase = 8 bars = 32 beats
- Non-4/4 tracks (7/8 etc.) deferred to future work

## Consequences

- BPM accuracy improves from ±3 BPM to ±0.5 BPM for well-detected tracks
- Macro cues (intro_end, drop, breakdown, outro) now snap to the correct phrase grid
- Within-section phrase boundaries still need additional novelty features (crash detection, self-similarity) — this ADR covers the foundation
- `aubio tempo` is still called as a fallback when beat grid has <50 beats
- Existing JSON sidecars need re-scan to benefit (`./show-master scan`)
