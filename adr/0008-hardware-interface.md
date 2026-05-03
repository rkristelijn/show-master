# ADR 0008: Hardware Interface (MIDI/HID)

## Status

Proposed

## Context

The system must support custom hardware controllers (encoders, sliders) for manual DJing and visual feedback of the autopilot state.

## Decision Drivers

- **Low Latency**: Immediate response to physical movement.
- **Standardization**: Using existing protocols for easier hardware prototyping.

## Decision

Support **MIDI** for control inputs (sliders/knobs) and **HID** (Human Interface Device) for custom USB controllers. This allows both professional MIDI gear and DIY custom boards to drive the software.

## Consequences

- Requires a MIDI driver integration (e.g., RtMidi).
- Need to map physical hardware axes to software parameters (volume, pitch, effect intensity).
