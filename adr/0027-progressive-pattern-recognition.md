# ADR-0027: Progressive Pattern Recognition

## Status

Accepted

## Context

Current analysis assumes 4/4 time, 8-bar phrases, and stable BPM. This works for mainstream EDM but fails on syncopated, polymetric, or odd-meter tracks. The long-term vision: an engine that autonomously detects tempo, time signature, phrase structure, and deviations — including edge cases that trip up commercial DJ software.

Small corrections (BPM drift, missed downbeats, off-by-one phrase boundaries) are already high-value. Detecting syncopation, polymeter, and odd meters is the differentiator.

## Decision

### Progressive Test Set

Validate the analysis engine against tracks of increasing complexity:

| Level | Category | Reference Tracks | Expects |
|-------|----------|-----------------|---------|
| 1 | Control (4/4) | Strobe, Levels, Opus, Ghosts 'n' Stuff | Clean 8/16/32-bar phrases, stable BPM |
| 2 | Phrase tricks | Language, Innerbloom, Opus, The Island | Long builds, delayed drops, non-obvious phrase lengths |
| 3 | Syncopation | Collider, Tentacles, Mosaik, Catalyst | Ghost notes, kicks don't reveal structure, heavy syncopation |
| 4 | Polymeter | Polyriddim, G Jones Edit, Music Is Math, Tetra-Sync | Multiple loop lengths, pattern shifts, downbeat persists but layers drift |
| 5 | Odd meters | Szamar Madar, Pwntendo, Seven Days of Falling, Money | 7/8, 7/4, changing time signatures |
| 6 | End boss | Vordhosbn, Mt Saint Michel, Gantz Graf, Megalodon, Hajnal | Tempo illusions, polymetrics, broken phrases, ambiguous downbeats |

### Odd Time Signature Reference (Techno/Electronic)

Curated from community sources — tracks confirmed in non-4/4 meters:

| Track | Artist | Time Sig | Notes |
|-------|--------|----------|-------|
| Flux | Gregor Tresher & Petar Dundov | 7/4 | |
| Scattered Across | Anthony Linell | 5/4 | |
| Hunt | Acronym | 5/4 | |
| Cold Response | Anthony Linell | 3/4 | |
| Moral Blinds | Abdulla Rashim | 3/4 | |
| Unanimity | Abdulla Rashim | 3/4 | |
| Space Debris | ASC | 3/4 | |
| Lost Transmission | ASC | 3/4 | |
| Lifeform | ASC | 3/4 | |
| Canopy | Acronym | 3/4 | |
| Quetzalli | Luigi Tozzi | 6/8 or 6/4 | |
| Razor Mesh Fencing | Ulwhednar | 7/4 | |
| Eresidae | Flogo | 3/4 | |
| Resisting a Distorting Influence | Symmetrical Behaviour | 5/4 | Middle section: different polyrhythm |
| Neon Pattern Drum | Jon Hopkins | 5/4 | |
| Talus | Tommy Four Seven | 3/4 | |
| Supersolid State EP | Ueno Masaaki | 3/4 + 2/4 | Phrase ends in different meter |
| Count It | Matt Lange | 21/8 | 3 bars 5/8 + 1 bar 6/8 |
| (unnamed) | zigzagflowerroll | 9/8 | Grouped 2+2+3+2 |
| Huone | Vladislav Delay | shifting | Crazy shifting time signature |
| Rotary | Steve Rachmad/Sterac | odd | |
| Pelican's Flight | Baikal | odd | |
| Convolute (Etapp Kyle Gamma Mix) | Slam | odd | |

**Pattern insight:** "Hypnotic techno" often uses 3/4 hats/percussion over a 4/4 kick — creating polymetric feel without changing the base meter. Also common: elements repeating every 7 bars over a 4/4 grid (resolves every 28 bars).

### Core 6 Validation Tracks

Minimum set that proves competence across all dimensions:

1. **Strobe** — baseline (4/4, clean phrases)
2. **Language** — phrase detection (long build, delayed drop)
3. **Collider** — syncopation (ghost notes, hidden structure)
4. **Polyriddim** — polymeter (concurrent loop lengths)
5. **Money** — odd meter (7/4)
6. **Hajnal** — everything at once

### Implementation Roadmap

**Phase 1 (current):** BPM + phrase detection for 4/4 material

- 8-beat span BPM from longest stable run ✅
- Anchor-based first_beat extrapolation ✅
- Iterative phrase grid with novelty validation ✅
- Target: Level 1–2 pass

**Phase 2:** Adaptive phrase length

- Detect phrase lengths != 8 bars (4, 12, 16, 32)
- Score multiple phrase hypotheses simultaneously
- Auto-similarity matrix for repetition detection
- Target: Level 2 fully pass

**Phase 3:** Syncopation awareness

- Separate kick detection from beat detection
- Onset pattern classification (straight vs syncopated)
- Confidence score per beat (strong/weak/ghost)
- Target: Level 3 pass

**Phase 4:** Time signature detection

- Hypothesis testing: 4/4 vs 3/4 vs 7/8 vs 7/4
- Accent pattern analysis (stress on which beats)
- TrackMeta gains `time_signature` field
- Target: Level 5 pass

**Phase 5:** Polymeter + advanced

- Multi-layer analysis (kick grid vs hihat grid vs melodic grid)
- Detect polymetric relationships (3 against 4, etc.)
- Pattern shift detection within sections
- Target: Level 4+6 pass

## Consequences

- TrackMeta will need new fields: `time_signature`, `phrase_length`, `syncopation_score`, `confidence`
- JSON sidecar format extends (backward compatible — new fields optional)
- Test infrastructure needs real audio fixtures at each level (licensing: use owned/CC tracks or short excerpts under fair use for testing)
- Analysis time may increase for higher-level detection — keep fast path for obvious 4/4
- Mix planning must adapt: odd-meter tracks can't use standard bar-aligned transitions
