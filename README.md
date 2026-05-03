# Show-Master

Autonomous DJ system — scans your music library, shuffles tracks, and plays them. Built in C++17 with a modular architecture designed for future audio analysis, harmonic mixing, and DMX lighting control.

## Quick Start

```bash
cpm build
./show-master                          # plays ~/Music/Gius' Earcandy
./show-master ~/Music/other-folder     # custom path
```

Ctrl+C to stop. Each track plays 30 seconds (demo mode).

## Built with cpm (beta)

This project uses [cpm](../cpm) — a zero-config C Project Manager. No Makefile or CMakeLists.txt needed.

```bash
cpm build              # compile
cpm run                # build + run
cpm test               # run unit tests
cpm lint               # 13-point quality gate
cpm check              # format + build + lint + test
cpm check --fast       # format + build only
cpm check --full       # everything + coverage
cpm coverage           # line/function coverage report
cpm clean              # remove artifacts
```

## Architecture

```
src/
├── main.cpp                          # entry point — scan, shuffle, play
├── model/Track.hpp                   # track metadata (title, bpm, key)
├── interfaces/
│   ├── IAudioOutput.hpp              # audio output interface
│   ├── IFileDecoder.hpp              # decoder interface
│   └── IPlaylist.hpp                 # playlist interface
├── engine/AudioEngine.hpp            # playback engine (DI pattern)
├── analysis/BpmAnalyzer.hpp          # BPM detection (filename stub)
├── scanner/DirectoryScanner.hpp      # mp3 directory scanner
├── playlist/
│   ├── SimplePlaylist.hpp            # sequential playlist
│   └── ShufflePlaylist.hpp           # randomized playlist
└── implementations/
    ├── AfplayOutput.hpp              # macOS afplay audio output
    └── mocks/MockDrivers.hpp         # mock drivers for testing
```

All modules use **Dependency Injection** — swap implementations without changing core logic.

## Roadmap

| Phase | Goal | Status |
|-------|------|--------|
| 1 | MP3 player with shuffle | ✅ Done |
| 2 | BPM/Key detection (Aubio) | Planned |
| 3 | Crossfade + beat-sync mixing | Planned |
| 4 | DMX lighting + hardware control | Planned |

See `adr/` for architecture decision records.

## Quality

```
cpm lint → 7/7 checks passed
cpm test → 4/4 tests passed
cpm coverage → 98.7% line coverage
```

## Requirements

- macOS (uses `afplay` for audio playback)
- C++17 compiler (g++ or clang++)
- [cpm](../cpm) for build management
