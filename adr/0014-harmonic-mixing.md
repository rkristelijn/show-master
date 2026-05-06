# ADR 0014: Harmonic Mixing (Camelot Wheel)

## Status

Decided

## Context

Mixing two tracks in incompatible keys sounds dissonant. DJs use the Camelot wheel (also called the "circle of fifths for DJs") to select harmonically compatible tracks.

## Decision

Use the **Camelot wheel** for key compatibility scoring in the MixPlanner.

### Key Mapping

24 musical keys map to codes 1A–12A (minor) and 1B–12B (major):

| Code | Minor | Major |
|------|-------|-------|
| 1 | Abm | B |
| 2 | Ebm | Gb |
| 3 | Bbm | Db |
| 4 | Fm | Ab |
| 5 | Cm | Eb |
| 6 | Gm | Bb |
| 7 | Dm | F |
| 8 | Am | C |
| 9 | Em | G |
| 10 | Bm | D |
| 11 | F#m | A |
| 12 | C#m | E |

### Compatibility Rules

Two keys are compatible if their Camelot codes satisfy any of:

1. **Same code** (e.g. 8A → 8A) — perfect match
2. **Same number, different letter** (e.g. 8A → 8B) — relative major/minor
3. **Adjacent number, same letter** (e.g. 7A → 8A) — perfect fifth

### Scoring

| Score | Meaning | Example |
|-------|---------|---------|
| 0 | Perfect match | Am → Am |
| 1 | Compatible | Am → C, Am → Em |
| 2 | Usable (energy boost) | Am → Bm (+2 steps) |
| -1 | Key clash | Am → Fm |

## Consequences

- MixPlanner selects next track by lowest Camelot score.
- Unknown keys (empty string) are treated as always compatible (score 1).
- Key detection accuracy (libkeyfinder) directly affects mix quality.
