# DJ Software Architecture & Design

## Core Components of DJ Software

### Audio Engine

- Real-time audio processing with low latency (<10ms perceptible, <5ms ideal)
- Sample-accurate playback and mixing
- Ring buffer / circular buffer for audio streaming
- Callback-based audio I/O (pull model): audio device requests samples
- Sample rates: 44.1kHz (CD quality), 48kHz (professional), 96kHz (studio)
- Bit depth: 16-bit (CD), 24-bit (professional), 32-bit float (internal processing)
- Buffer sizes: 64-512 samples (lower = less latency, more CPU)
- Thread priority: audio thread must be real-time priority (no allocations, no locks)

### Deck Architecture

- Minimum 2 decks (A/B), professional software supports 4+
- Each deck maintains independent state:
  - Current position (samples or microseconds)
  - Playback speed (pitch/tempo)
  - Play/pause/cue state
  - Loop points (in/out)
  - Hot cue points (8-16 per deck)
  - EQ state (low/mid/high gain)
  - Filter state (high-pass/low-pass cutoff + resonance)
  - Key lock on/off
  - Gain/trim level
- Deck reads from decoded audio buffer, applies DSP chain, outputs to mixer

### Mixer

- Sums deck outputs with gain/EQ/filter applied
- Crossfader: maps position to volume curves for each deck
- Crossfader curves: linear, logarithmic, constant power, sharp cut
- Channel faders: individual volume per deck
- Master output: final summed signal with limiter
- Headphone/cue bus: separate mix for monitoring (pre-fader)
- Send/return for effects

### DSP Chain (per deck, in order)

1. Time-stretch (change tempo without pitch, or vice versa)
2. Key shift (pitch without tempo change)
3. EQ (3-band or 4-band parametric)
4. Filter (high-pass / low-pass with resonance)
5. Effects (reverb, delay, flanger, phaser, etc.)
6. Gain staging

### Time-Stretching Algorithms

- Phase vocoder: frequency-domain, good for large stretches, can smear transients
- WSOLA (Waveform Similarity Overlap-Add): time-domain, preserves transients
- Elastique (commercial): high quality, used in Traktor/Serato
- Rubber Band (open source): good quality, LGPL
- Signalsmith Stretch: lightweight, MIT licensed, good for real-time
- Key lock = time-stretch that compensates for pitch change from speed adjustment
- Quality vs latency tradeoff: higher quality needs more lookahead

### Beat Detection & Grid

- Onset detection: find transient attacks (spectral flux, energy envelope)
- Tempo estimation: autocorrelation, comb filter, or ML-based
- Beat grid: evenly spaced markers at detected BPM from first downbeat
- Variable BPM: some tracks change tempo — need multiple grid segments
- Downbeat detection: find beat 1 of a bar (harder than finding any beat)
- Phase: offset from grid start to first beat
- Libraries: aubio, essentia, librosa (Python), madmom (ML-based)

### Key Detection

- Chromagram: 12-bin representation of pitch class energy
- Profile matching: compare chromagram to major/minor key profiles (Krumhansl-Schmuckler)
- Libraries: libkeyfinder (C++), essentia, keyfinder
- Accuracy: ~70-80% for single-key tracks, harder for key changes
- Output: musical key (Am, C, F#m) or Camelot notation (8A, 8B, 11A)

### Waveform Display

- Overview waveform: entire track, color-coded by frequency content
- Detailed waveform: zoomed view around playhead
- Color coding: bass=red/blue, mid=green, high=white/yellow (varies by software)
- Beat grid overlay: vertical lines at each beat
- Phrase markers: every 4 or 8 bars
- Hot cue markers: colored triangles/flags
- Scrolling vs fixed playhead: playhead moves or waveform scrolls

### Audio File Handling

- Decode on load: decompress entire file to PCM in memory (fast seeking)
- Streaming decode: decode chunks on demand (less memory, slower seeking)
- Supported formats: MP3, AAC, FLAC, WAV, AIFF, OGG
- Metadata: ID3 tags (MP3), Vorbis comments (FLAC/OGG), MP4 atoms (AAC)
- Caching: store decoded audio or analysis results for fast reload

## Mix Automation & Planning

### Transition Engine

- Define transition as a timeline of parameter changes over N bars
- Parameters: crossfader, EQ bands, filters, effects wet/dry, gain
- Automation curves: linear, exponential, S-curve, step
- Trigger: start transition at a specific beat/bar of outgoing track
- Align: incoming track's mix-in point lands on the transition start
- Duration: measured in bars (4, 8, 16, 32, 64) at current BPM

### Mix Planning Algorithm

1. Select candidate next tracks based on:
   - BPM compatibility (within ±3-5% of current, or exact match)
   - Key compatibility (Camelot wheel rules)
   - Energy progression (match desired arc)
   - Genre coherence
   - Avoid recently played tracks
2. Score candidates by weighted criteria
3. Choose transition type based on:
   - Genre conventions
   - Energy difference between tracks
   - Available mix points (outro length, intro length)
4. Calculate mix point:
   - Outgoing: start transition at mix-out point (or N bars before end)
   - Incoming: align mix-in point with transition start
5. Apply time-stretch to match BPMs exactly
6. Execute transition automation

### Cue Point Detection

- Intro end: where full arrangement begins (first bass drop or full drums)
- Drop: maximum energy point, usually after a build
- Breakdown: energy dip, often melodic/atmospheric section
- Outro start: where arrangement begins to thin out
- Mix-in point: where incoming track should start playing
- Mix-out point: where outgoing track should begin transitioning out
- Detection methods: energy envelope analysis, spectral change detection, ML segmentation

### Energy Analysis

- Compute energy envelope: RMS or spectral energy per segment (e.g., per bar)
- Normalize to 0-1 scale
- Segment into sections based on energy changes
- Tag sections: low/medium/high energy
- Use for: track ordering, transition timing, set planning

## Software Architecture Patterns

### Real-Time Audio Thread Rules

- No memory allocation (use pre-allocated buffers)
- No locks (use lock-free queues for communication)
- No I/O (no file reads, no network, no logging)
- No system calls that can block
- Deterministic execution time per callback
- Communication with UI thread via lock-free ring buffers or atomic variables

### Thread Model

- Audio thread: highest priority, processes audio callbacks
- Analysis thread: background, runs BPM/key/structure detection
- UI thread: renders waveforms, responds to user input
- File I/O thread: loads/decodes audio files
- Communication: lock-free SPSC (single-producer single-consumer) queues

### State Management

- Deck state: position, speed, play/pause, loop, cues
- Mixer state: fader positions, EQ values, crossfader
- Transport state: master clock, sync mode, tempo
- Library state: track metadata, playlists, search results
- Separate audio-thread state from UI state; sync via message passing

### Sync Modes

- Internal sync: one deck is master, others follow its tempo
- Manual: no sync, DJ beatmatches by ear
- Beat sync: match tempo only
- Bar sync: match tempo and phase (beat 1 aligned)
- Phrase sync: match tempo, phase, and phrase position

### Library & Database

- SQLite or similar for track metadata storage
- Fields: path, title, artist, album, genre, BPM, key, duration, energy, rating, play count, date added, cue points, loops
- Full-text search on title/artist
- Smart filters: BPM range, key, genre, energy, rating
- Playlists: ordered lists of track references
- Crates: unordered collections for organization
- History: log of played tracks with timestamps
- Related tracks: pre-computed compatibility scores

### File Analysis Pipeline

1. Scan directory for audio files
2. Read metadata (ID3 tags)
3. Decode audio to PCM
4. Run BPM detection
5. Run key detection
6. Run structure/cue detection
7. Compute energy envelope
8. Store results (sidecar JSON or database)
9. Incremental: skip files already analyzed (check modification time)

## Professional DJ Software Reference

### Traktor (Native Instruments)

- 4 decks, remix decks, stem decks
- Internal effects engine (30+ effects)
- Flux mode (slip), beat jump, loop recorder
- MIDI/HID mapping for any controller
- Sync with phase detection

### Rekordbox (Pioneer DJ)

- Industry standard for CDJ preparation
- Export mode: prepare USB drives for CDJs
- Performance mode: laptop DJing
- Cloud library sync
- Lighting mode (DMX control)

### Serato DJ

- Vinyl emulation (DVS) focused
- Tight hardware integration (Pioneer, Rane, Denon)
- Serato Stems: real-time stem separation
- Practice mode with visual aids
- Expansion packs for effects/visuals

### VirtualDJ

- Video mixing support
- Real-time stem separation
- Automix with AI-powered transitions
- Broadcast/streaming integration
- Sandbox mode (preview next mix in headphones)

### Key Design Decisions for DJ Software

- Latency budget: how much processing can fit in one buffer callback?
- Decode strategy: full decode to RAM vs streaming?
- Analysis: on-import vs on-demand vs background?
- Sync model: who is master? How to handle tempo changes?
- Transition automation: pre-programmed vs real-time parameter control?
- Waveform rendering: GPU-accelerated vs CPU? Update rate?
- Plugin architecture: VST/AU support for effects?
- Controller mapping: MIDI learn? HID? OSC?
- File format support: which codecs to include?
- Cross-platform: macOS + Windows + Linux? Or single platform?

## Audio Processing Fundamentals

### Sample Rate & Buffer Math

- At 44100 Hz, 1 beat at 120 BPM = 22050 samples
- Buffer of 256 samples at 44100 Hz = 5.8ms latency
- Buffer of 512 samples at 44100 Hz = 11.6ms latency
- Stereo: multiply buffer size by 2 (left + right interleaved)
- Total roundtrip latency = input buffer + processing + output buffer

### Crossfade Math

- Linear crossfade: out = (1-x), in = x — causes volume dip at center
- Constant power: out = cos(x·π/2), in = sin(x·π/2) — maintains perceived volume
- Equal power: out = sqrt(1-x), in = sqrt(x)
- For DJ mixing, constant power or custom curves preferred

### EQ Implementation

- Biquad filters: efficient, 2nd order IIR filters
- Low shelf, high shelf, peaking (parametric) for each band
- Coefficients calculated from: frequency, Q (bandwidth), gain
- Apply per-sample: y[n] = b0·x[n] + b1·x[n-1] + b2·x[n-2] - a1·y[n-1] - a2·y[n-2]
- Smooth parameter changes to avoid clicks (interpolate coefficients)

### Time-Stretch Implementation

- WSOLA: find similar waveform segments, overlap-add with cross-correlation alignment
- Phase vocoder: FFT → modify phase/magnitude → IFFT, with phase unwrapping
- Granular: chop audio into grains, reposition in time, crossfade overlaps
- For real-time: need low latency variant with small lookahead

### Metering

- Peak meter: maximum sample value in buffer (fast attack, slow release)
- RMS meter: root mean square over window (closer to perceived loudness)
- LUFS (Loudness Units Full Scale): broadcast standard loudness measurement
- Clip indicator: lights when signal exceeds 0 dBFS
- Typical update rate: 30-60 fps for smooth visual response
