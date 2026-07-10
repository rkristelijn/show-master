# ADR 0016: Offline Analysis + JSON Sidecars

## Status

Decided

## Context

Audio analysis (BPM detection, key detection, energy profiling) is CPU-intensive — 2-3 seconds per track. Running this at play time would cause delays and make the system unpredictable. We need to separate analysis from playback.

## Decision

### Two-phase architecture

1. **`scan` command** — offline analysis, writes results to disk
2. **`play` command** — reads pre-computed results, executes deterministically

### Storage: JSON sidecar files

Each `track.mp3` gets a `track.mp3.json` alongside it:

```text
music/
├── Artist - Title.mp3
└── Artist - Title.mp3.json
```

### JSON schema

```json
{
  "title": "...", "artist": "...", "remix": "...", "genre": "...",
  "duration": 285.341200, "sample_rate": 44100, "channels": 2,
  "bpm": 128.034, "key": "Am", "first_beat": 1.686145,
  "mix_in": 32.512340, "mix_out": 285.341200,
  "cues": [{"type": "intro_end", "pos": 32.512340}],
  "loops": [{"start": 64.800, "end": 96.000, "bars": 16}],
  "energy": [0.1, 0.3, 0.8, 1.0, 0.4, 0.9]
}
```

All time values are in seconds with microsecond precision (6 decimal places).

### Incremental scanning

On rescan, existing JSON is read first. Only missing fields are computed:

- Has BPM but no key? → only run libkeyfinder
- Has everything but no artist? → only parse ID3/filename
- All fields present? → "up to date", skip (0ms)

### Metadata sources (priority order)

1. **ID3v2 tags** — artist, title, genre (from MP3 header)
2. **ID3v1 tags** — fallback (last 128 bytes of file)
3. **Filename parsing** — `Artist - Title (Mix).mp3` pattern
4. **cleanup.txt** — configurable rules for junk removal (`remove:`, `replace:`)

## Consequences

- MP3 files are never modified — all data lives in sidecars.
- JSON is human-readable and editable — users can manually correct mix points.
- Incremental scan makes rescans fast (0ms for up-to-date tracks).
- No database dependency (SQLite was considered but JSON is simpler for per-file data).
- Sidecar files should be added to `.gitignore` if the music directory is in a repo.
