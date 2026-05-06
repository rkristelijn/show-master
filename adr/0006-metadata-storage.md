# ADR 0006: Metadata Storage

## Status

Decided (supersedes previous SQLite proposal)

## Context

We need to store analysis results (BPM, key, cue points, energy profiles) persistently so tracks don't need re-analysis on every run.

## Considered Options

1. **SQLite** — structured queries, single file, but adds a dependency and schema management.
2. **JSON sidecars** — one `.json` file per `.mp3`, human-readable, no dependencies.
3. **ID3 tags** — embedded in MP3, but limited to simple text fields, can't store arrays/objects.

## Decision

**JSON sidecar files**. Each `track.mp3` gets a `track.mp3.json` next to it.

## Rationale

- No external dependency (hand-written JSON parser, ~150 lines).
- Human-readable and editable — users can manually adjust mix points.
- Incremental: read existing JSON, only compute missing fields.
- Microsecond precision for all time values.
- Portable: copy the mp3 + json together and all analysis travels with it.

See [ADR 0016](0016-offline-analysis-json-sidecars.md) for full details.

## Consequences

- No structured queries (can't do "find all tracks in Am at 128 BPM" without loading all JSONs).
- File count doubles (one json per mp3). Acceptable for libraries up to ~10K tracks.
