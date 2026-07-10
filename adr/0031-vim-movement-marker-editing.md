# ADR-0031: Vim-Movement Marker Editing in the Phrase View

## Status

Proposed

## Context

The single-track phrase view (`show-master solo`) renders the analyzed structure of a
track as a grid: per phrase, two lanes (drums and tonal) at 4 cells per beat, with
kick/snare/hat and bass/lead derived from spectral analysis. A playhead slides through
the grid at 16th-note resolution.

The automatic analysis is good but not perfect. Section boundaries (intro end, drop,
breakdown, outro) and per-element patterns are heuristic. A DJ reading the grid can
instantly see where the *real* boundaries are — often better than the analyzer. We want
the operator to be able to **correct and annotate** the grid directly: mark where the
intro ends, where a drop lands, where the outro begins, and fix mis-detected hits.

The grid is fundamentally a 2D text buffer with a cursor. This maps naturally onto a
modal, keyboard-driven editing model. Rather than invent ad-hoc keybindings, we adopt
**vim motions** — a muscle-memory standard for many developers and power users — so
navigation and editing feel familiar and fast, with no mouse and no menus.

### Requirements

1. **Modal editing** — a NORMAL mode for navigation, an INSERT/MARK mode for placing
   markers, mirroring vim's mental model.
2. **Vim motions for navigation** — `h`/`l` move by beat, `j`/`k` move by lane/phrase,
   `w`/`b` jump by phrase (word ≈ phrase), `0`/`$` to phrase start/end, `gg`/`G` to track
   start/end, `{`/`}` to previous/next section boundary.
3. **Marker placement** — set section markers at the cursor: e.g. `mi` = intro end,
   `md` = drop, `mb` = breakdown, `mo` = outro start (mnemonic, like vim marks).
4. **Edit hits** — toggle a kick/snare/hat/bass/lead cell under the cursor (for fixing
   obvious analyzer mistakes), with an operator+motion grammar where it makes sense.
5. **Counts** — vim-style numeric prefixes (`4l` = right 4 beats, `2}` = forward 2
   sections).
6. **Persistence** — edits write back to the `.mp3.json` sidecar (new fields for
   user-confirmed markers, kept separate from auto-detected ones so re-analysis does not
   clobber manual work).
7. **Non-destructive** — manual markers take precedence in the view but the original
   auto-detected analysis is preserved.
8. **Undo/redo** — `u` / `Ctrl-r`, since editing without undo is hostile.

## Decision

Add an editing layer to the single-track phrase view, driven by vim motions. Defer the
full implementation; this ADR records the design so it can be built deliberately later.

Proposed command surface (initial subset):

```text
NORMAL mode (navigation)
  h l            move cursor ∓1 beat
  j k            move cursor between lanes / phrases
  w b            jump forward/back one phrase
  0 $            phrase start / end
  gg G           track start / end
  { }            previous / next section boundary
  <n>{motion}    repeat motion n times (e.g. 8l)

MARK (section markers, mnemonic)
  mi             set intro_end at cursor
  md             set drop at cursor
  mb             set breakdown at cursor
  mo             set outro_start at cursor
  dm             delete marker at/under cursor

EDIT (hit toggles, optional later)
  x              toggle the hit under the cursor on the active lane
  space          same, ergonomic alternative

GENERAL
  u  Ctrl-r      undo / redo
  :w             write sidecar
  q              quit (prompt if unsaved)
```

### Data model

Introduce a separate, user-authored marker list in `TrackMeta` / the sidecar, e.g.
`user_cues` (same `{type, pos}` shape as `cues`), plus optional `user_*_pattern`
overrides. The view merges: user data wins where present, auto-detected fills the rest.
Re-analysis (`rescan`) only recomputes the auto fields and never touches `user_*`.

### Architecture

- A `PhraseEditor` component owns the cursor state, mode, pending count, and an undo
  stack. It is headless and testable (no terminal dependency), consistent with the
  Headless-First principle (design_principles.md).
- The render loop in `cmd_play_single` queries the editor for cursor/mode and overlays
  the cursor and any user markers on top of the existing grid.
- Key handling routes through the editor's motion/command parser. Raw terminal input is
  already available via `RawTerminal`.

## Rationale

- **Familiarity**: vim motions are widely known; reusing them avoids inventing and
  documenting a bespoke scheme.
- **Keyboard-only, modal**: fits a live performance / preparation context — fast, no
  mouse, eyes on the grid.
- **Grid == text buffer**: the phrase view is already a 2D character grid with a moving
  cursor, so a modal cursor-editing model is a natural fit.
- **Non-destructive + separate user data**: keeps the analyzer free to improve without
  destroying the operator's hand corrections.
- **Headless editor core**: testable without audio or a terminal, matching the project's
  interface-driven, headless-first conventions.

## Consequences

- New `PhraseEditor` (header-only) with unit tests for motion/command parsing and the
  undo stack — no audio or terminal needed to test.
- Sidecar schema gains `user_cues` (and possibly `user_*_pattern`) fields;
  `TrackMetaJson` read/write and the incremental `analyze_incremental` must preserve them.
- The single-track view gains modal state and an input parser; complexity rises, so it is
  scoped as a follow-up rather than bundled with the visualization work.
- Opens the door to exporting confirmed markers for the mix engine (accurate mix-in /
  mix-out points), improving transitions downstream.
