# ADR 0005: Audio Playback and Mixing Engine

## Status

Proposed

## Context

The core requirement for MVP 1 is playing MP3 files. Later, we need to handle crossfades and seamless transitions.

## Decision Drivers

- **Format Support**: MP3 decoding.
- **Latency**: Low-latency audio output.
- **Mixing Capability**: Ability to overlap two audio streams during transitions.

## Decision

- **Decoder**: **FFmpeg (libavcodec/libavformat)**. It is the industry standard for robust audio decoding.
- **Audio Output API**: **SDL2** or **PortAudio**. SDL2 is preferred for its simplicity and cross-platform stability for the TUI/Game-like loop.
- **Architecture**: A single-threaded playback loop for MVP 1, transitioning to a multi-threaded engine (Decode Thread + Audio Callback Thread) for Phase 2.

## Consequences

- Increased complexity in managing audio buffers and synchronization.
- Dependence on SDL2/FFmpeg libraries.
