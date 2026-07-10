# ADR 0005: Audio Playback and Mixing Engine

## Status

Decided (supersedes previous proposal for SDL2 + FFmpeg)

## Context

Phase 1 used macOS `afplay` for playback — one track at a time, no mixing, no real-time control. For a real DJ engine we need: two simultaneous decks, crossfading, time-stretching, looping, and sample-level control. The stack must be lightweight and prefer header-only libraries.

## Decision Drivers

- **Real-time mixing**: Two decks playing simultaneously with crossfade.
- **Time-stretch**: Change tempo without changing pitch.
- **Low latency**: < 20ms audio output latency.
- **Minimal dependencies**: Prefer single-header / header-only libraries.
- **macOS ARM64**: Native support required.

## Considered Options

| Component | Option A | Option B | Option C |
|-----------|----------|----------|----------|
| Decoder | FFmpeg | libmpg123 | **minimp3** |
| Output | SDL2 | PortAudio | **miniaudio** |
| Time-stretch | Rubber Band | SoundTouch | **Signalsmith Stretch** |

## Decision

### MP3 Decoding: minimp3

- Single-header (CC0 / public domain), zero dependencies.
- Streaming decode via `mp3dec_ex_read()`, seeking via `mp3dec_ex_seek()`.
- Outputs float PCM samples directly.
- ARM64 NEON SIMD support.

### Audio Output + Mixing: miniaudio

- Single-header (MIT), zero dependencies.
- Built-in mixing engine: multiple sound sources with per-source volume.
- Callback-based audio pipeline — we feed processed samples per frame.
- CoreAudio backend on macOS, < 20ms latency.
- Handles device enumeration, format conversion, resampling.

### Time-Stretching: Signalsmith Stretch

- Header-only (MIT), modern C++.
- Pitch-independent tempo change in real-time.
- `process()` / `splitComputation()` for even CPU distribution.
- Sits between decoder and mixer in the audio pipeline.

## Architecture

```text
┌─────────────┐    ┌─────────────────────┐    ┌──────────────┐
│   minimp3   │───▶│ Signalsmith Stretch  │───▶│   miniaudio  │───▶ Speakers
│  (decode)   │    │ (time-stretch/pitch) │    │ (mix/output) │
└─────────────┘    └─────────────────────┘    └──────────────┘
     Deck A              rate = target/src          ▲
                                                    │ crossfade
     Deck B         (same pipeline)  ───────────────┘
```

### Audio callback flow

1. miniaudio requests N frames via callback.
2. For each active deck:
   a. minimp3 decodes next chunk of MP3 → float PCM.
   b. Signalsmith Stretch processes chunk at `rate = target_bpm / track_bpm`.
   c. Volume/gain applied (for crossfade).
3. Decks are summed (mixed) into the output buffer.
4. miniaudio sends to CoreAudio.

### Looping

- Loop points defined as sample positions (from beat grid).
- When playback reaches loop-end, seek decoder back to loop-start.
- Seamless because loop points are on beat boundaries.

## Consequences

- `afplay` is fully replaced — all audio is in-process.
- Three header-only dependencies, no system library builds needed.
- Real-time constraints: decode + stretch + mix must complete within callback deadline (~5ms at 48kHz/256 frames).
- Thread safety: audio callback runs on a separate thread — shared state needs atomic/lock-free access.
