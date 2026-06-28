# TODO

## Build

- [x] Fix `cpm build` — Makefile with separate targets
- [x] Stop using manual `clang++` command — everything via `cpm build`

## CueEditor

- [x] Waveform graph does not scale when zooming in (3-zone zoom implemented)

## Testing

- [ ] Port tests/generate_fixtures.py and tests/test_phrase_detection.py to C++ (keep single-language codebase)

## Phrase Detection (ADR-0024 Phase 2)

- [ ] Implement iterative anchor-based detection (find first kick → count → validate → refine)
- [ ] Fix BPM drift (~1.5 BPM too high from aubio beat grid)
- [ ] Fix first_beat anchoring (circular dependency with cue detection)

## Complexity Reduction Plan (threshold: 10, no performance cost)

Top offenders and how to split them:

### `cmd_play` (100) → target: 5 functions of ~20 each

- Extract `build_mix_plan_json()` — JSON serialization of plan
- Extract `start_transition()` — load incoming track, phase-lock, set state
- Extract `update_eq_mix()` — EQ interpolation during MIXING state
- Extract `finish_transition()` — swap decks, advance step
- Keep `cmd_play()` as orchestrator: init → loop { play | transition } → cleanup

### `CueEditor::run` (50) → target: 3 functions of ~15 each

- Extract `handle_key_input()` — all key dispatch (arrows, cues, save)
- Extract `update_playback_state()` — pause/play/seek logic
- Keep `run()` as: init → loop { read_keys | update | draw } → teardown

### `CueEditor::draw` (47) → target: already split by row, just extract

- Already has logical sections (row 1-12), extract each as `draw_title()`, `draw_waveform()`, `draw_ruler()` etc.
- Each is a simple printf with no branching — will drop to <5 each

### `analyze_incremental` (43) → target: 3 functions of ~15

- Extract `needs_reanalysis()` — returns bitmask of what's missing
- Extract `run_analysis()` — does the actual computation
- Keep `analyze_incremental()` as: load JSON → check → analyze → save

### `compute_mood` (36) → leave for now

- It's a pure computation, splitting it won't reduce cognitive load
- Could extract `compute_spectral_features()` and `compute_valence_intensity()`

### `detect_cues` (30) → already reworked, will shrink with Phase 2

### Rules

- All extractions are `static` helper methods (zero overhead, inlined at -O2)
- No virtual dispatch, no heap allocation, no performance cost
- Functions get `[[gnu::always_inline]]` if compiler doesn't inline them

### Errors (check failures)

- [ ] code-cpp-complexity-measure: refactor functions exceeding cyclomatic complexity threshold (10)
- [ ] code-cpp-comment-measure: add comments to files below 20% comment ratio
- [ ] code-generic-secrets-fast: review/suppress false positives in gitleaks
- [ ] owasp-empty-catch: add error handling to empty catch blocks
- [ ] owasp-cors-wildcard: review CORS wildcard usage (likely vendor false positive)

### Warnings (score deductions)

- [x] Add LICENSE file
- [x] Add .editorconfig for editor-agnostic formatting
- [x] Add SECURITY.md (vulnerability disclosure policy)
- [ ] Move tests/ to be discoverable by cpm (test directory detection)

## Notes

- LICENSE is MIT but binary links GPL libs (aubio, libkeyfinder) — consider GPL-3.0 for honesty
