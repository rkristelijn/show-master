# ADR 0016: Offline Analysis + JSON Sidecars

**Status:** Accepted

**Date:** 2026-05-03

## Context

Show-Master needs to analyze tracks for BPM, key, cue points, and other metadata. Running analysis at play time would introduce latency and require expensive libraries in the real-time audio path.

## Decision Drivers

- Analysis libraries (Aubio, libkeyfinder) are computationally expensive
- Real-time audio path must have minimal latency
- Users want fast startup and track switching
- Metadata should persist across sessions
- Incremental rescans avoid re-analyzing unchanged files

## Considered Options

| Option | Description | Pros | Cons |
|--------|-------------|------|------|
| Real-time analysis | Analyze on first play | Always up-to-date | Slow first play, blocks UI |
| Embedded metadata | Store in ID3 tags | Single file, portable | Limited fields, tag size limits |
| SQLite database | Centralized metadata store | Fast queries, relational | Single point of failure, migration complexity |
| JSON sidecars | Separate .json files per track | Human-readable, portable, versionable | Extra files, must stay with MP3 |

## Decision

Use **offline analysis with JSON sidecar files**:

1. **Analysis workflow:**
   - User runs `scan` command to analyze library
   - Analysis done offline, not at play time
   - Results stored in `.json` files next to each `.mp3`

2. **Incremental rescans:**
   - Only missing fields are computed
   - Existing data preserved unless explicitly refreshed

3. **Stored fields:**
   - `bpm` (float)
   - `key` (Camelot code, e.g., "8A")
   - `first_beat` (microseconds)
   - `mix_in`, `mix_out` (microseconds)
   - `cues[]`, `loops[]` (microsecond ranges)
   - `energy[]` (per-segment energy levels)
   - `artist`, `title`, `remix`, `genre` (strings)

4. **Metadata sources (priority order):**
   - ID3v2 tags (highest priority)
   - ID3v1 tags
   - Filename parsing with `cleanup.txt` rules

5. **cleanup.txt:**
   - User-configurable patterns for junk removal
   - Applied to tags and filenames before display

6. **Time precision:**
   - All time values in microseconds for sample-accurate positioning

## Consequences

**Positive:**

- Fast playback startup (no analysis at play time)
- Human-readable metadata for debugging
- Easy to back up, version, and share analysis results
- Incremental scans are efficient for large libraries
- No database migration complexity

**Negative:**

- Sidecar files can be accidentally separated from MP3s
- JSON parsing overhead (minimal, cached in memory)
- Two files per track to manage

**Trade-offs:**

- Accepting file management overhead for simplicity and portability
- Favoring human-readable JSON over binary formats
