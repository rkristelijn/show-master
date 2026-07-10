# ADR-0028: Phrase-First TUI View

## Status

Proposed

## Context

The current TUI displays time in seconds and a beat grid with abstract symbols (⬤●◦). As a DJ you need to read ahead and anticipate what's coming — exactly like reading a piano roll or guitar tab instead of sheet music. Information must be instantly interpretable without mental translation. Seconds are meaningless in a DJ context: music consists of phrases, bars, and beats. A DJ thinks "4 phrases until the drop", not "64 seconds remaining".

### Requirements

1. **Phrase count as primary unit** — no seconds displayed; everything expressed in phrases (8 bars) and bars (4 beats). A DJ counts phrases, not time.

2. **Read ahead** — the view must show what's *coming*, not just where you are. How many phrases until the next section (drop, breakdown, outro), how many phrases remaining.

3. **Instant readability without interpretation** — information must be visually self-explanatory, like a piano roll or guitar tab. No abstract symbols that your brain has to decode first. Patterns must be literally visible: kick on/off, bass on/off, melody on/off.

4. **Musical layers visible** — separate visual tracks for the elements a DJ hears and mixes:
   - Kick (bass drum)
   - Percussion (hihats, claps)
   - Bassline
   - Melody/synth
   - Vocals

5. **Section recognition via color** — each structural section (intro, buildup, drop, breakdown, outro) gets its own color. No legend needed after familiarization.

6. **Compact** — maximum 6-8 lines per deck. Must fit on a standard terminal alongside the other deck.

7. **Toggleable** — multiple view modes switchable with a key (e.g. `[v]`). The existing deck view remains available.

## Decision

Build a `PhraseView` as an alternative render mode in the TUI alongside the existing `DeckView`. Toggle with `[v]`.

The phrase view shows per deck:

```text
 ▶ Frank Antony - Sunshine Desire  Em  128 BPM
   phr 3/16  ←5 to DROP  ←13 to end
   KICK  X · · · X · · · X · · · X · · ·
   PERC  · · ◦ · · · ◦ · · · ◦ · · · ◦ ·
   BASS  ▬ ▬ ▬ ▬ ▬ ▬ ▬ ▬ · · · · · · · ·
   MELO  ~ ~ ~ ~ · · · · ~ ~ ~ ~ · · · ·
   VOX   · · · · · · · · · · · · · · · ·
```

- Each column = 1 beat in the current phrase (32 beats = 8 bars)
- Layers are on/off based on section type (derived from cue points)
- Current beat is highlighted
- Phrase countdown prominently visible

Layer activation per section (default heuristic):

| Section   | Kick | Perc | Bass | Melo | Vox |
|-----------|------|------|------|------|-----|
| Intro     | ·    | ·    | ·    | ~    | ·   |
| Buildup   | X    | ◦    | ·    | ~    | ∿   |
| Drop      | X    | ◦    | ▬    | ~    | ·   |
| Breakdown | ·    | ·    | ·    | ~    | ∿   |
| Outro     | X    | ·    | ▬    | ·    | ·   |

## Rationale

- **Phrase > time**: a DJ anticipates structure, not seconds. "4 phrases left" is actionable, "64 seconds left" is not.
- **Piano roll metaphor**: layers stacked vertically, on/off per beat, reads left to right. No translation needed — you see what you hear.
- **Guitar tab metaphor**: each layer is a "string" with its own symbol. Pattern recognition is visual, not cognitive.
- **Neurodivergent-friendly**: minimal abstraction, direct mapping from sound to visual. No double translation step (symbol → meaning → action), but direct coupling (visual → action).
- **Toggleable**: not everyone works the same way; multiple views let the operator choose what works.

## Consequences

- New view mode in `TuiRenderer` with a `view_mode` enum
- Layer activation is a heuristic based on existing cue points — not perfect, but usable as a starting point
- Refinable later with real spectral analysis per phrase (when analysis provides that data)
- Existing deck view remains the default; phrase view is opt-in via toggle
