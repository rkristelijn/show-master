# TODO

## Build
- [ ] Fix duplicate `_main` symbol: tui_main.cpp and main.cpp link together in cpm check — need separate build targets

## CueEditor
- [ ] Waveform graph does not scale when zooming in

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
