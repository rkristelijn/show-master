# TODO

## Build
- [ ] Fix `cpm build` — currently fails on duplicate `_main` (tui_main.cpp + main.cpp linked together). Need Makefile or cpm config that builds separate binaries
- [ ] Stop using manual `clang++` command — everything via `cpm build`

## CueEditor
- [ ] Waveform graph does not scale when zooming in

## Testing
- [ ] Port tests/generate_fixtures.py and tests/test_phrase_detection.py to C++ (keep single-language codebase)

## Score → 100/100

### Errors (check failures)
- [ ] code-cpp-complexity-measure: refactor functions exceeding cyclomatic complexity threshold (10)
- [ ] code-cpp-comment-measure: add comments to files below 20% comment ratio
- [ ] code-generic-secrets-fast: review/suppress false positives in gitleaks
- [ ] owasp-empty-catch: add error handling to empty catch blocks
- [ ] owasp-cors-wildcard: review CORS wildcard usage (likely vendor false positive)

### Warnings (score deductions)
- [ ] Add LICENSE file
- [ ] Add .editorconfig for editor-agnostic formatting
- [ ] Add SECURITY.md (vulnerability disclosure policy)
- [ ] Move tests/ to be discoverable by cpm (test directory detection)
