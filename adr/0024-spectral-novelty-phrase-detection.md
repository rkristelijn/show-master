# ADR-0024: Spectral Novelty Phrase Detection

## Status
Accepted

## Context

The previous phrase/cue detection relied solely on energy envelope transitions (big rises = drops, big falls = breakdowns). This works for macro-structure (intro→drop→outro) but fails to detect phrase boundaries **within** a section where energy is stable.

Manual testing with ground-truth cue points revealed:
- Aubio's `tempo` command gives inaccurate BPM (126.19 vs actual 123-125), causing grid drift
- Phrase boundaries inside a high-energy section (e.g. between two drops) have no significant energy change — they're marked by spectral events: crash cymbals, drum fills, new layers entering

## Decision

1. **BPM from beat grid**: Derive BPM from median inter-beat interval of `aubio beat` output rather than trusting `aubio tempo`. The grid is a direct measurement; tempo is a statistical estimate prone to harmonic errors (2x, 3/4x).

2. **Spectral novelty scoring**: Compute per-bar spectral flux (weighted: bass×2, highs×1.5, mids×1). High values indicate something new started — crash, kick entry, layer change.

3. **Grid-aligned phrase detection**: Try all 8 possible bar-offsets for an 8-bar phrase grid. Pick the offset that maximizes cumulative novelty at boundaries. This finds the "true" downbeat alignment automatically.

4. **Beat-grid-based timing**: Use actual beat positions from aubio (not computed from fixed BPM). This handles tempo changes (e.g. Eric Prydz - Opus accelerates throughout).

5. **Assumptions**: 4/4 time, 8 bars = 1 phrase = 32 beats. Non-4/4 tracks deferred.

## Consequences

- BPM accuracy improves from ±3 BPM to ±0.5 BPM for well-detected tracks
- Macro cues (intro_end, drop, breakdown, outro) now snap to the correct phrase grid
- Within-section phrase boundaries still need additional novelty features (crash detection, self-similarity) — this ADR covers the foundation
- `aubio tempo` is still called as a fallback when beat grid has <50 beats
- Existing JSON sidecars need re-scan to benefit (`./show-master scan`)
