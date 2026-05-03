# ADR 0006: Metadata and Feature Storage

## Status

Proposed

## Context

We need a way to store extracted features (BPM, Key, etc.) so we don't have to re-analyze every MP3 file every time the application starts.

## Decision Drivers

- **Performance**: Fast lookup of song data.
- **Simplicity**: Easy to read/write.
- **Portability**: Single file or simple directory structure.

## Decision

Use **SQLite** for the metadata database. It provides structured querying (e.g., 'find all house tracks with BPM 128') and is a single, portable file.

## Consequences

- Requires managing a database schema.
- Adds a dependency on the SQLite C library.
