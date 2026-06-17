# ADR-0026: Synthetic Fixture Testing for Audio Analysis

## Status

Accepted

## Context

Audio analysis algorithms (BPM, phrase detection, cue points) are hard to test:

- Real music is copyrighted — can't commit to repo
- Manual testing is slow and non-reproducible
- Regression detection requires automated verification against known ground truth

## Decision

Generate **synthetic audio fixtures** with mathematically known properties (exact BPM, exact phrase boundaries, known energy profile). Test the analysis algorithms against these fixtures with defined tolerances.

Approach:

1. Generate MP3s programmatically (kick + hi-hat + crash + bass patterns at exact BPM)
2. Store ground truth alongside each fixture (`.truth.json`)
3. Run analysis → compare output against truth → pass/fail with ms-tolerance
4. Fixtures are committed to repo (small, open-source, reproducible)

Test dimensions:

- BPM accuracy (±1 BPM)
- Phrase boundary detection (±500ms)
- Structure cue classification (intro_end, drop, breakdown, outro_start)

## Consequences

- Tests are fully automated and CI-ready
- No copyright issues
- Can add edge cases: tempo changes, odd intros, breakdowns with no kick
- Fixtures are deterministic (seeded random for noise)
- Python generator is temporary scaffolding (see ADR-0025), will port to C++
