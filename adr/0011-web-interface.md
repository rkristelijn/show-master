# ADR 0011: Web Interface (Monitoring)

## Status

Proposed

## Context

While the TUI is the primary interface, a web-based dashboard is needed for remote monitoring and advanced configuration.

## Decision Drivers

- **Accessibility**: View the current track, BPM, and DMX status from any browser on the network.
- **Real-time**: Live updates of waveforms or track info.

## Decision

Implement a **Web-Socket based lightweight Web Server** (using a library like or ). This will serve a simple HTML/JavaScript dashboard that communicates with the C++ core via JSON.

## Consequences

- Adds a networking layer to the core engine.
- Requires JSON serialization of internal engine states.
