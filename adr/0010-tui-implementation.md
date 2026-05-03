# ADR 0010: TUI Implementation

## Status

Proposed

## Context

The primary user interface for the headless mode needs to be a Terminal User Interface (TUI) that can display track info, progress, and status.

## Decision Drivers

- **Ease of Development**: Rapidly building complex terminal layouts.
- **Performance**: Low overhead.
- **Modern Look**: Support for mouse interaction and smooth animations (for transitions).

## Decision

Use **FTXUI** (Functional Terminal User Interface). It is a modern C++ library that allows for highly customizable and responsive terminal layouts, making it perfect for a 'dashboard' style interface.

## Consequences

- Requires C++17/20 compatible compiler.
- Dependency on FTXUI library.
