# ADR 0013: Cue Point and Structural Analysis

## Status

Decided

## Context

An autonomous DJ needs to know the structure of each track: where the intro ends, where the drop hits, where to loop, and where to start mixing out. This information drives transition timing, loop selection, and lighting cues.

## What We Detect

| Cue Point | Description | Method |
|-----------|-------------|--------|
| **Beat grid** | Position of every beat + downbeat | Aubio `aubio_tempo` |
| **Bar boundaries** | Every 4 beats (or time-signature aware) | Derived from beat grid |
| **Phrase boundaries** | Every 8/16/32 bars | Derived from bar count |
| **Intro end** | Where energy first reaches sustained high level | Energy envelope threshold |
| **Drop** | Sudden energy spike after a buildup/breakdown | Energy delta detection |
| **Breakdown** | Mid-track energy dip | Energy envelope valley |
| **Outro start** | Where energy begins final decline | Energy envelope threshold |
| **Mix-in point** | Suggested point to start incoming track | First phrase boundary after intro |
| **Mix-out point** | Suggested point to start outgoing transition | First phrase boundary of outro |
| **Loop regions** | Stable-energy sections at phrase boundaries | Energy variance + beat alignment |

## Algorithm: Energy-Based Section Detection

1. Decode full track to PCM (minimp3).
2. Run Aubio beat tracker → beat positions + BPM.
3. Compute RMS energy per bar (sum samples² over bar duration).
4. Smooth energy curve (moving average, window = 4 bars).
5. Detect transitions:
   - **Intro end**: first bar where energy > 60% of track max.
   - **Drop**: bar where energy delta > 30% of max within 2 bars.
   - **Breakdown**: local minimum in energy, at least 4 bars long.
   - **Outro start**: last bar where energy drops below 60% of max and stays low.
6. Snap all cue points to nearest phrase boundary (8 or 16 bars).

## Loop Detection

- Scan for regions where energy variance is low (< 10% of mean) over 8+ bars.
- Mark loop-in at phrase start, loop-out at phrase end.
- Prefer 8-bar and 16-bar loops (most natural for dance music).
- Store multiple loop suggestions per track, ranked by stability.

## Data Model

```cpp
struct CuePoints {
    float intro_end_sec;
    float drop_sec;
    float breakdown_sec;      // 0 if not detected
    float outro_start_sec;
    float mix_in_sec;         // suggested
    float mix_out_sec;        // suggested
    std::vector<Loop> loops;  // {start_sec, end_sec, bars}
};
```

## Future: ML-Based Segmentation

The energy-based approach works well for structured dance music (house, trance, techno) but may struggle with:

- Tracks with multiple drops at similar energy levels.
- Genre transitions (e.g., ambient intros on hard tracks).
- Non-4/4 time signatures.

If needed, we can add:

- Essentia's TensorFlow-based segmentation models (C++ integration).
- The `all-in-one` Python tool as an offline pre-processor.
- Self-similarity matrix (SSM) analysis for repetition-based structure detection.

## Consequences

- Analysis is offline (at library scan time), not real-time.
- Energy thresholds (60%, 30%) need tuning per genre — consider making them configurable.
- All cue points are stored in the metadata DB (SQLite) alongside BPM and key.
- No additional library dependency — pure DSP on decoded PCM + Aubio beats.
