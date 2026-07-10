# Contributing to Show-Master

## Build & Workflow

All lifecycle tasks run via **cpm** (project root symlink):

```bash
cpm build    # compile
cpm run      # build + run
cpm test     # run tests
cpm check    # format + build + lint + test
```

Never run raw `make` or compiler commands directly.

## Language & Standard

- **C++20** with `clang++`
- macOS only (CoreAudio, AudioToolbox frameworks)
- System deps: `brew install aubio libkeyfinder`

## Code Style

### Naming

| Element | Convention | Example |
|---------|-----------|---------|
| Namespace | `snake_case` | `show_master` |
| Class/Struct | `PascalCase` | `MixPlanner`, `TrackMeta` |
| Method/Function | `snake_case` | `analyze()`, `find_files()` |
| Member variable | `snake_case_` (trailing underscore) | `pos_`, `gain_`, `eq_low_` |
| Constants | `snake_case` or contextual | `bpm_start` |
| File names | `PascalCase.hpp` | `BpmAnalyzer.hpp`, `TrackMeta.hpp` |

### Formatting

- 2-space indentation
- `#pragma once` (no include guards)
- Opening brace on same line for functions/classes
- Doxygen `/** @brief ... */` for public API
- `// Comment` for inline explanations
- One blank line between method definitions

## Architecture

### Header-Only

All source files are `.hpp` — no separate `.cpp` files (except `main.cpp` and `tui_main.cpp`). This keeps the build simple: single compilation unit per binary.

### Directory Structure

```text
src/
├── main.cpp              # CLI entry, dispatches commands
├── interfaces/           # Pure abstract classes (IFileDecoder, IAudioOutput, IPlaylist)
├── model/                # Data structs (Track, TrackMeta, TrackMetaJson)
├── analysis/             # Static analyzers (BpmAnalyzer, KeyAnalyzer, StructureAnalyzer)
├── scanner/              # DirectoryScanner (finds mp3 files)
├── mix/                  # Camelot wheel, MixPlanner, Transition definitions
├── engine/               # Deck, AudioEngine, MiniAudioEngine, CueEditor
├── implementations/      # Concrete drivers (MiniMp3Decoder, AfplayOutput)
│   └── mocks/            # MockAudioOutput, MockDecoder
├── server/               # EventServer (SSE for TUI)
├── tui/                  # TuiClient (terminal UI)
└── playlist/             # SimplePlaylist, ShufflePlaylist
```

### Patterns

1. **Interface-Driven DI** — Hardware/audio is abstracted via interfaces (`I*.hpp`). Implementations are injected via constructor. This enables mock-based testing.

2. **Static Analyzer Classes** — Analysis components (BPM, key, structure) expose only `static` methods. No instantiation needed. Example:

   ```cpp
   BpmAnalyzer::analyze(track);
   KeyAnalyzer::detect(path);
   ```

3. **Single Namespace** — Everything lives in `namespace show_master { }`. Nested namespaces only for `mocks` and `transitions`.

4. **Struct-Heavy Models** — Data containers are plain structs with public fields. Helper methods live directly on the struct (`TrackMeta::snap_to_beat()`).

5. **JSON Sidecars** — Each MP3 gets a `.mp3.json` sidecar with analysis data. Incremental: only missing fields are computed on re-scan.

6. **CLI Dispatch** — `main.cpp` parses args and dispatches to `cmd_scan()`, `cmd_list()`, `cmd_play()`, etc. No framework, just if/else on command strings.

## Vendor Libraries

Third-party libs live in `vendor/` as header files:

| Library | File | Purpose |
|---------|------|---------|
| miniaudio | `vendor/miniaudio.h` | Audio output + mixing |
| minimp3 | `vendor/minimp3.h` | MP3 decoding |
| signalsmith-stretch | `vendor/signalsmith-stretch/` | Pitch-independent time-stretch |

System libraries (aubio, libkeyfinder) are installed via Homebrew and linked via `-L/opt/homebrew/lib`.

## Testing

- Test file: `tests/test_playlist.cpp`
- Framework: none — uses `<cassert>` and manual `main()`
- Pattern: one `void test_*()` function per case, called from `main()`
- Run: `cpm test`
- Tests must work headless (no audio output, no file I/O to real tracks)

### Writing a Test

```cpp
void test_my_feature() {
  // Arrange
  show_master::MyClass obj;
  // Act
  auto result = obj.do_thing();
  // Assert
  assert(result == expected);
  std::cout << "  ✓ my_feature" << std::endl;
}
```

## ADRs (Architecture Decision Records)

Every significant design choice is recorded in `adr/NNNN-title.md`. Check existing ADRs before proposing changes to architecture. Create a new ADR when:

- Adding a new external dependency
- Changing the audio pipeline
- Modifying the analysis strategy
- Altering the build system

## Adding a Feature

1. Check existing ADRs for context
2. Write code in the appropriate `src/` subdirectory
3. Follow header-only pattern (`.hpp`)
4. Add tests if the feature has testable logic
5. Run `cpm check` before committing
6. Create an ADR if the change is architectural

## Common Pitfalls

- Don't `#include` vendor headers with `IMPLEMENTATION` macros in multiple files — only in one compilation unit (already handled by header-only design)
- Aubio/libkeyfinder calls shell out to CLI tools — ensure paths are properly escaped for filenames with special characters
- `TrackMetaJson` handles incremental analysis — don't re-analyze fields that already exist in the sidecar
