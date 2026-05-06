# ADR-0019: TUI Event Server Architecture

## Status

Accepted

## Context

Show-Master needs real-time visualization of deck state, EQ automation, transitions, and mix plan to allow the operator to evaluate mix quality. The audio engine runs in a single process with a real-time audio callback that cannot be blocked.

## Decision

Split into two processes connected via a Unix domain socket (`/tmp/show-master.sock`):

- **show-master** (server): emits JSON-line events from the main loop (not the audio callback) at ~100Hz
- **show-master-tui** (client): connects to the socket, parses JSON events, renders ANSI TUI at ~30fps

Events: `mix_plan` (emitted at start + every 2s for late clients), `state` (deck positions, EQ values, beat counter, section, transition progress).

## Rationale

- Unix socket: zero dependencies, low latency, works locally
- JSON lines: human-readable, easy to debug with `nc -U /tmp/show-master.sock`
- Separate binary: TUI crash doesn't affect audio; multiple clients possible
- No FTXUI/ncurses dependency: pure ANSI escape codes, compiles instantly
- Events from main loop (not audio callback): no lock contention on the real-time thread

## Consequences

- TUI sees state with ~10ms latency (acceptable for visualization)
- Multiple TUI clients can connect simultaneously
- Socket file must be cleaned up on shutdown (handled in EventServer destructor)
