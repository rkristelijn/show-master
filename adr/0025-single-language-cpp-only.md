# ADR-0025: Single Language — C++ Only

## Status

Accepted

## Context

The project is a C++20 codebase. During development of phrase detection tests, Python scripts were introduced for fixture generation and test validation. This creates a split toolchain: developers need both a C++ compiler and Python to work on tests.

## Decision

All production code and tests must be in C++. Python scripts are acceptable as **temporary scaffolding** during development but must be ported to C++ before merging to main.

Rationale:

- Single build toolchain (cpm handles everything)
- Tests run via `cpm test` without extra dependencies
- No Python version/venv issues
- Fixture generation can use the same audio primitives the app already has

## Consequences

- `tests/generate_fixtures.py` and `tests/test_phrase_detection.py` are temporary — port to C++
- Fixture MP3s can be generated once and committed, or generated in C++ at test time
- All future tests follow the existing pattern: `tests/test_*.cpp` with `<cassert>`
