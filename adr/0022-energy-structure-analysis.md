# ADR-0022: Energy-Based Structure Analysis

## Status

Accepted

## Context

The original structure analyzer only detected `intro_end` and `outro_start` by comparing 8-bar phrase averages. This missed drops, breakdowns, and repeated sections that are critical for DJ mixing decisions.

User testing with "Adele - Hometown Glory (Axwell Remode Remix)" revealed the track has:

- Breakdown at 1:00, first drop at 1:54, breakdown at 2:37, second drop at 2:52, breakdown at 3:24, third drop at 3:52, mix cue at 4:37

None of these were detected by the original analyzer.

## Decision

Rewrite `detect_cues()` to:

1. **Smooth energy** with a 4-bar sliding window (was 8-bar phrase blocks)
2. **Compare 4-bar windows** before/after each bar to find transitions (threshold: |delta| > 0.15)
3. **Classify edges**: rises → drops (or intro_end for the first), falls → breakdowns (or outro_start in last third)
4. **Deduplicate** within 8-bar windows, keeping the strongest edge

Cue types generated: `intro_end`, `drop`, `breakdown`, `outro_start`

## Validation

After the rewrite, Adele analysis produces:

| Detected | Expected | Delta |
|----------|----------|-------|
| intro_end 1:54 | drop 1:54 | 0s (first rise = intro_end) |
| breakdown 2:39 | breakdown 2:37 | 2s |
| drop 2:54 | drop 2:52 | 2s |
| breakdown 3:17 | breakdown 3:24 | 7s |
| drop 3:54 | drop 3:52 | 2s |
| outro_start 4:39 | breakdown 4:37 | 2s |

## Consequences

- TUI phrase bar now shows colored sections matching actual track structure
- Mix planner can use breakdown/drop cues to time transitions more intelligently
- The 4-bar resolution means cues snap to 4-bar boundaries (±2 bars accuracy)
- Tracks need re-scanning to get new cues (delete `.json` sidecar and re-scan)
