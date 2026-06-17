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

## Score → 100/100 (currently 94)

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
