# ADR 0023: CDJ-Style Cue Point Editor

## Status

In Progress

## Context

The automated analysis (StructureAnalyzer) detects cue points algorithmically, but results are often imprecise — first_beat can be off by a fraction, phrase boundaries don't always align with the musical structure, and the 32-beat counter drifts. A manual editor is needed to verify and correct analysis results, similar to how a CDJ player allows setting cue points by ear.

## Decision

Implement a terminal-based cue editor (`./show-master cue <file.mp3>`) that replicates the workflow of a classic CDJ:

- **Play/Pause with micro-loop**: On pause, a 0.25-second loop plays at the current position so you can hear exactly where you are (like CDJ jog-pause).
- **Scrub with arrows**: ← → move the position, ↑ ↓ change step size (0.01s to 10s).
- **Cue points**: `c` adds numbered cues (cue1, cue2...), `1`-`9` jumps to that cue.
- **Phrase markers**: `p` marks phrase starts (phrase1, phrase2...) for 32-beat boundaries.
- **Structure markers**: `d`=drop, `i`=intro_end, `o`=outro_start (unique, one per track).
- **Grid alignment**: `t` sets first_beat to current position, resetting the 32-beat counter.
- **Loops**: `l`=loop-in, `e`=loop-out.
- **Delete**: Uppercase version of any key deletes (C, P, D, I, O, L, T).
- **Save**: `s` writes to JSON sidecar.

### Display Layout (full terminal width)

```text
 Track Name.mp3  132.0 BPM  ▶  1:23.45  12345678 12345678 12345678 12345678  step:0.10s
 c=cue p=phrase d=drop i=intro o=outro l/e=loop t=grid | UPPER=del | 1-9=jump | s=save q=quit
      T    I         D              B              O          (structure row)
           1         2              3                         (cue numbers row)
      |              |              |              |          (phrase markers row)
 ████████████████████████████████████████████████████████████ (waveform 5 rows)
 ██████████████████  ██████████████████████████████  ████████
 ████████████████    ████████████████████████████
 ██████████          ████████████████████████
 ████████            ██████████████████
 0:00.00                    1:25.00                    2:50.00
 intro_end=0:16.15 drop=0:30.87 outro_start=2:27.09         (cue list)
```

### Architecture

- `CueEditor` is a single static class in `src/engine/CueEditor.hpp`.
- Reuses `Deck` for audio playback (decode + loop + seek).
- Uses miniaudio directly (single deck, no crossfade needed).
- Terminal raw mode for non-blocking key input.
- Waveform rendered from `meta.energy[]` array (per-bar RMS from analysis).
- Beat counter computed from `first_beat` + BPM.

### Key Technical Decisions

1. **0.25s loop** (not 1s): Shorter loop gives more precise positioning, closer to CDJ feel.
2. **Start in play mode**: Track plays immediately so you can hear it and pause where needed.
3. **Numbered cues**: Multiple cues allowed (cue1-cue9), jump with number keys.
4. **Phrase markers**: Separate from structure cues — used to mark every 32-beat boundary for analysis tuning.
5. **Old numbered cues cleared on open**: Previous `cue1`-`cueN` from failed sessions are wiped to start fresh.
6. **Redraw throttled to 200ms**: Prevents I/O flooding that causes missed keystrokes.
7. **Deck keepalive**: Main loop restarts deck if audio callback stops it (race condition at loop boundaries).

## Build

The project uses `cpm` (a custom C Project Manager, symlinked at `./cpm`). It is NOT installed globally — use `./cpm build` (not `cpm build` or `make build`). There is no Makefile.

For manual compilation:

```bash
clang++ -std=c++20 -O2 -I src -I vendor -I vendor/signalsmith-stretch -I /opt/homebrew/include \
  src/main.cpp -o show-master \
  -framework CoreAudio -framework AudioToolbox -framework CoreFoundation \
  -lpthread -L/opt/homebrew/lib -lkeyfinder
```

## Known Issues

- **Beat counter drift**: If BPM detection is slightly off (e.g., 131.97 vs 132.0), the counter drifts over time. Fix: use `t` to re-align grid, or manually correct BPM in JSON.
- **Phrase marker 'p' not registering**: Was caused by excessive redraw (every 50ms) flooding stdout and causing read() to miss keystrokes. Fixed by throttling redraws to 200ms and draining all pending keys before drawing.
- **Deck stops playing unexpectedly**: The Deck's render function sets `playing_ = false` when it reaches the end of audio AND no loop is active. During the brief moment between `clear_loop()` and `seek_to()`, the audio callback can trigger this. Fixed with keepalive check in main loop.

## Consequences

- Users can manually verify and correct all analysis results.
- Phrase markers enable tuning the StructureAnalyzer by comparing detected vs actual boundaries.
- Grid alignment (`t`) fixes the most common analysis error (first_beat offset).
- All edits persist in the same JSON sidecar used by the mix planner.
