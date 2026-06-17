#!/usr/bin/env python3
"""Generate synthetic EDM test fixtures with known phrase structure.
Run: python3 tests/generate_fixtures.py
"""
import subprocess, struct, math, os, json, random

FIXTURES_DIR = "tests/fixtures"

def generate_track(name, bpm, num_phrases, phrase_energy, first_beat=0.0):
    """Generate a synthetic EDM track with known structure."""
    SR = 44100
    beat_sec = 60.0 / bpm
    bar_sec = beat_sec * 4
    phrase_sec = bar_sec * 8
    duration = num_phrases * phrase_sec + first_beat
    n_samples = int(duration * SR)
    samples = [0.0] * n_samples

    for i in range(n_samples):
        t = i / SR
        if t < first_beat:
            continue
        rel_t = t - first_beat
        phrase_idx = min(int(rel_t / phrase_sec), len(phrase_energy) - 1)
        energy = phrase_energy[phrase_idx]

        beat_pos = rel_t / beat_sec
        beat_frac = beat_pos % 1.0
        phrase_beat = int(beat_pos) % 32

        sample = 0.0

        # Kick on every beat
        if beat_frac < 0.05:
            kick_env = 1.0 - beat_frac / 0.05
            sample += math.sin(2 * math.pi * 60 * beat_frac * beat_sec) * kick_env * energy * 0.6

        # Hi-hat in high-energy sections
        if beat_frac < 0.01 and energy > 0.5:
            random.seed(int(beat_pos * 1000) + i % 100)
            sample += (random.random() * 2 - 1) * 0.2 * energy

        # Crash at phrase starts
        if phrase_beat == 0 and beat_frac < 0.1:
            random.seed(i)
            sample += (random.random() * 2 - 1) * (1.0 - beat_frac / 0.1) * 0.5

        # Bass in high energy
        if energy >= 0.8:
            sample += ((rel_t * 55) % 1.0 * 2 - 1) * 0.3

        samples[i] = max(-1.0, min(1.0, sample))

    # Write MP3
    os.makedirs(FIXTURES_DIR, exist_ok=True)
    raw_path = os.path.join(FIXTURES_DIR, f"{name}.raw")
    mp3_path = os.path.join(FIXTURES_DIR, f"{name}.mp3")

    with open(raw_path, "wb") as f:
        for s in samples:
            f.write(struct.pack('<h', int(s * 32767)))

    subprocess.run([
        "ffmpeg", "-y", "-f", "s16le", "-ar", str(SR), "-ac", "1",
        "-i", raw_path, "-b:a", "192k", mp3_path
    ], capture_output=True)
    os.remove(raw_path)

    # Determine structure cues from energy transitions
    structure = []
    for idx in range(1, len(phrase_energy)):
        delta = phrase_energy[idx] - phrase_energy[idx - 1]
        pos = first_beat + idx * phrase_sec
        if delta > 0.3:
            cue_type = "intro_end" if idx < len(phrase_energy) // 3 else "drop"
            structure.append({"type": cue_type, "pos": pos})
        elif delta < -0.3:
            cue_type = "outro_start" if idx > len(phrase_energy) * 2 // 3 else "breakdown"
            structure.append({"type": cue_type, "pos": pos})

    truth = {
        "bpm": bpm,
        "first_beat": first_beat,
        "duration": duration,
        "phrase_sec": phrase_sec,
        "phrase_boundaries": [first_beat + i * phrase_sec for i in range(num_phrases)],
        "structure": structure,
    }
    truth_path = os.path.join(FIXTURES_DIR, f"{name}.truth.json")
    with open(truth_path, "w") as f:
        json.dump(truth, f, indent=2)

    print(f"  {mp3_path} ({duration:.1f}s, {bpm} BPM, {num_phrases} phrases)")
    return mp3_path, truth_path

if __name__ == "__main__":
    print("Generating test fixtures...\n")

    # Track 1: Standard 128 BPM
    generate_track("synthetic_128bpm", bpm=128.0, num_phrases=8,
                   phrase_energy=[0.3, 0.6, 1.0, 1.0, 0.3, 1.0, 1.0, 0.4])

    # Track 2: Slower track (122 BPM) with offset first beat
    generate_track("synthetic_122bpm", bpm=122.0, num_phrases=6,
                   phrase_energy=[0.4, 0.7, 1.0, 0.3, 1.0, 0.5],
                   first_beat=0.5)

    # Track 3: Faster (135 BPM)
    generate_track("synthetic_135bpm", bpm=135.0, num_phrases=6,
                   phrase_energy=[0.3, 1.0, 1.0, 0.4, 1.0, 0.3])

    print("\nDone. Run: python3 tests/test_phrase_detection.py")
