# ADR-0030: Audio Source Separation for Stem Isolation

## Status

Research / Proposed

## Context

For accurate kick detection, beat-sync verification, and future creative features (remix, EQ-per-stem), we need to isolate individual musical elements from a mixed stereo track. The core insight: if you can extract a clean sample of an instrument (e.g. one kick hit), you can invert it and subtract it from the mix to remove that instrument. Repeat for each element and you decompose the entire track.

This ADR explores what's known, what's feasible, and what approach fits Show-Master.

## The Intuition (Phase Cancellation)

The principle is simple:

1. Find one clean instance of the kick in the track
2. Copy its waveform, invert the phase (multiply by -1)
3. Add it back at every position where a kick occurs
4. The kick cancels out — you're left with everything except the kick

This is **spectral subtraction** / **phase cancellation** — the same principle as noise-canceling headphones. In theory, you could iteratively peel away each layer: kick → hihat → bass → melody → vocals.

### Why it's harder in practice

- The kick waveform varies hit-to-hit (compression, EQ, velocity, context)
- Instruments overlap in frequency (bass guitar and kick share 40-100Hz)
- Phase alignment must be sample-accurate (1 sample = 0.02ms at 44.1kHz)
- Reverberation smears the template across time

## Known Approaches

### 1. Classical DSP (no ML)

| Method | How it works | Quality | Speed |
|--------|-------------|---------|-------|
| **HPSS** (Harmonic/Percussive Separation) | Spectrograms have horizontal lines (harmonic) and vertical lines (percussive). Median filtering separates them. | Good for drums vs. rest | Real-time capable |
| **NMF** (Non-negative Matrix Factorization) | Decompose spectrogram into basis vectors × activations. Each basis = one spectral shape (instrument). | Medium, needs tuning | Fast |
| **Spectral subtraction** | Subtract estimated noise/template spectrum from signal | Only works for stationary sounds | Real-time |
| **Bandpass + periodicity** | What we're doing now — filter by frequency, detect by rhythm | Coarse (can't separate overlapping instruments) | Very fast |
| **Comb filtering** | Use known pitch to extract harmonics of one note | Works for monophonic bass | Fast |

### 2. Deep Learning (ML-based)

| Model | Stems | License | How to run | Quality |
|-------|-------|---------|-----------|---------|
| **Demucs v4 (HTDemucs)** — Meta AI | vocals, drums, bass, other | Code: MIT, Weights: CC-BY-NC 4.0 | ONNX inference, no PyTorch needed. C++ implementation exists: `sevagh/demucs.onnx` | State of the art |
| **Open-Unmix** | vocals, drums, bass, other | MIT (code + weights) | ONNX, lightweight | Good, slightly below Demucs |
| **Spleeter** — Deezer | 2/4/5 stems | MIT | TensorFlow | Older, lower quality |
| **Band-Split RNN** | vocals, drums, bass, other | Research | PyTorch | Competitive with Demucs |

**How these work:**

- Trained on thousands of songs where individual stems are available (MUSDB18 dataset)
- Learn spectral masks: "which time-frequency bins belong to which instrument"
- Demucs v4 uses a hybrid approach: processes both the waveform AND spectrogram simultaneously, with a Transformer for context

### 3. The Template Approach (what you described)

Your intuition of iterative template subtraction is essentially **Iterative Subtraction / Deflation** — a known technique:

1. **Isolate the kick template** from a clean section (intro, where only kick plays)
2. **Cross-correlate** to find all occurrences
3. **Subtract** (phase-inverted addition) at each occurrence
4. Now the hihat is cleaner → extract hihat template
5. Repeat for bass (using pitch knowledge: 12-TET harmonics)
6. Repeat for melodic content

**Why this partially works for electronic music:**

- Electronic music uses sampled drums — the kick IS the same waveform repeated
- Bass is usually monophonic (one note at a time)
- The 12-TET system gives you exact harmonic ratios to search for

**Why it's harder for non-electronic music:**

- Live drums vary per hit
- Chords = multiple simultaneous notes with overlapping harmonics
- Room acoustics change the waveform over time

## Feasibility Assessment

| Approach | Feasibility for Show-Master | Effort | Benefit |
|----------|---------------------------|--------|---------|
| **HPSS** (drums vs harmonic) | High — pure C++, no dependencies, real-time | 1-2 days | Accurate kick detection, better structure analysis |
| **Template subtraction** (your idea) | Medium — works well for electronic music specifically | 2-3 days | Kick isolation, per-instrument energy tracking |
| **Demucs ONNX** (full stem separation) | High — C++ ONNX runtime exists (`demucs.onnx`), runs offline | 3-5 days + model download (~80MB) | Full stem isolation: vocals, drums, bass, other |
| **NMF** (spectral decomposition) | Medium — math-heavy, tuning required | 3-4 days | Flexible but less predictable |
| **Comb filtering for bass** | High — simple DSP, uses known key | 0.5 days | Bass presence detection per beat |

## Recommendation

A phased approach:

### Phase 1: HPSS (immediate, no ML)

- Separate percussive (drums) from harmonic (everything else) using median filtering on spectrograms
- This gives clean drum isolation for kick detection
- Pure C++, fast, no external dependencies
- Improves our kick_pattern accuracy dramatically

### Phase 2: Template matching on the percussion stem

- After HPSS isolates drums, find the kick template in the now-clean drum signal
- Cross-correlate to get sample-accurate kick positions
- This is your iterative subtraction idea but on an already-separated signal

### Phase 3: Demucs ONNX (optional, offline pre-processing)

- Full 4-stem separation during `scan` phase
- Store per-stem energy curves in JSON (not the audio itself)
- Enables: bass presence per beat, vocal detection, melodic content mapping
- Uses existing C++ ONNX implementation (`sevagh/demucs.onnx`, MIT licensed)
- Model weights are CC-BY-NC 4.0 (non-commercial use only) — or train our own on open data

## Consequences

- Phase 1 (HPSS) has zero licensing issues and zero dependencies beyond what we have
- Phase 2 builds on Phase 1 with your template idea — specifically designed for electronic music
- Phase 3 gives the ultimate decomposition but adds an ONNX runtime dependency (~5MB) and model weights (~80MB)
- All phases run during `scan` (offline) — no real-time performance impact
- Stem energy data stored in JSON sidecar enables all downstream features (visualization, mix decisions)

## References

- Demucs v4: <https://github.com/facebookresearch/demucs> (code MIT, weights CC-BY-NC 4.0)
- Demucs ONNX C++: <https://github.com/sevagh/demucs.onnx>
- HTDemucs ONNX models: <https://huggingface.co/StemSplitio/htdemucs-onnx>
- Open-Unmix: <https://sigsep.github.io/open-unmix/> (fully MIT)
- HPSS: <https://github.com/tachi-hi/HPSS> (median filtering, simple C++ implementation)
- NMF for source separation: Springer 2014, "Percussive/harmonic sound separation by NMF"
- Phase-aware HPSS: <https://arxiv.org/abs/1903.05600>
