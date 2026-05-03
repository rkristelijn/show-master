# ADR 0007: DMX Control Protocol

## Status

Proposed

## Context

To achieve the vision of synchronized lighting, the system must communicate with DMX-capable lighting fixtures.

## Decision Drivers

- **Standardization**: Must use industry-standard protocols.
- **Networkability**: Support for remote lighting control over Ethernet.
- **Latency**: Low-latency updates for strobe and movement synchronization.

## Decision

Use **Art-Net** or **sACN (E1.31)**. These protocols allow DMX data to be sent over standard Ethernet, making it easy to drive multiple lighting universes from the software.

## Consequences

- Requires UDP-based networking implementation.
- Requires a way to map software 'events' (e.s. 'drop') to DMX channel values.
