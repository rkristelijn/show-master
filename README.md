# Show-Master

Autonomous DJ system — scans your music library, analyzes BPM/key/structure, and plays tracks with beat-synced mixing. Built in C++20 with real-time audio processing, harmonic mixing via the Camelot wheel, and 5 transition types with 3-band EQ automation.

## Quick Start

```bash
brew install aubio libkeyfinder
cpm build
./show-master scan ~/Music                # analyze library
./show-master list ~/Music                # view library table
./show-master play ~/Music --bpm 128      # mix at 128 BPM
./show-master ~/Music --bpm 128           # auto scan + play
```

Ctrl+C to stop.

## Commands

| Command | Description |
|---------|-------------|
| `scan [dir]` | Analyze MP3s: BPM, key, energy envelope, cue points (intro/drop/breakdown/outro), mix-in/mix-out, loops. Writes `.json` sidecars. Incremental — only computes missing fields. |
| `list [dir]` | Table view: artist, title, mix, genre, BPM, key, duration, mix-in, mix-out |
| `dupes [dir]` | Find duplicate tracks (same artist+title, ignores different mixes) |
| `play [dir] [--bpm N]` | Generate mix plan (Camelot wheel, BPM matching), play with two-deck engine, 5 transition types, 3-band EQ automation, pitch-independent time-stretch |

## Stack

| Component | Library | License |
|-----------|---------|---------|
| Audio output + mixing | miniaudio | MIT |
| MP3 decoding | minimp3 | CC0 |
| Time-stretch | Signalsmith Stretch | MIT |
| BPM + beat grid | Aubio | GPL-3.0 |
| Key detection | libkeyfinder | GPL-3.0 |

## Architecture

```text
src/
├── main.cpp                    # CLI entry point
├── model/                      # Track metadata + JSON persistence
├── analysis/                   # BPM, key, structure analysis
├── scanner/                    # Directory scanning
├── mix/                        # Camelot wheel, mix planning, transitions
├── engine/                     # Two-deck playback, crossfade, EQ
└── implementations/            # miniaudio, minimp3 drivers
```

See [docs/architecture_c4.md](docs/architecture_c4.md) for C4 diagrams.

## Analysis Output

Each MP3 gets a `.json` sidecar with microsecond-precision analysis:

```json
{
  "bpm": 128.034,
  "key": "Am",
  "first_beat": 1.686145,
  "mix_in": 32.512340,
  "mix_out": 285.341200,
  "cues": [{"type": "intro_end", "pos": 32.512}, {"type": "drop", "pos": 64.800}],
  "loops": [{"start": 64.800, "end": 96.000, "bars": 16}],
  "energy": [0.1, 0.3, 0.8, 1.0, 0.4, 0.9]
}
```

## Transitions

| Type | Bars | Description |
|------|------|-------------|
| bass_swap | 16 | Incoming track enters without bass, bass swaps at halfway |
| eq_fade | 32 | Gradual blend of all EQ bands |
| long_blend | 64 | Trance-style slow transition |
| drop_swap | 4 | Hard cut at the drop |
| filter_sweep | 8 | High-pass filter on outgoing track |

## Cleanup

Edit `cleanup.txt` to configure filename/tag cleanup:

```text
remove: www.myfreemp3.click
replace: &amp; → &
replace: _ → (space)
```

## Roadmap

| Phase | Goal | Status |
|-------|------|--------|
| 1 | MP3 player with shuffle + BPM detection | ✅ Done |
| 2 | Real audio engine: miniaudio + minimp3 + time-stretch + crossfade | ✅ Done |
| 3 | Analysis: beat grid, key detection, cue points, harmonic mixing | ✅ Done |
| 4 | DMX lighting + hardware control + autopilot | Planned |

## Build

```bash
cpm build              # compile
cpm run                # build + run
cpm test               # run tests
cpm check              # format + build + lint + test
```

## Requirements

- macOS
- C++20 compiler (clang++)
- `brew install aubio libkeyfinder`
- [cpm](https://github.com/user/cpm) for build management
