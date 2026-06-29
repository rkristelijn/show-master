// TrackMeta — complete analysis metadata for a track, JSON-serializable
#pragma once
#include <string>
#include <vector>

namespace show_master {

struct Cue {
  std::string type;  // "intro_end", "drop", "breakdown", "outro_start"
  float pos = 0;     // seconds
};

struct Loop {
  float start = 0;
  float end = 0;
  int bars = 0;
};

struct TrackMeta {
  // File info
  std::string path;
  std::string title;
  std::string artist;
  std::string remix;       // e.g. "Extended Mix", "Club Mix"
  std::string genre;       // from ID3 tags
  float duration_sec = 0;
  int sample_rate = 0;
  int channels = 0;

  // Analysis results
  float bpm = 0;
  std::string key;          // e.g. "Am", "C", "F#m"
  float first_beat = 0;     // seconds — position of first downbeat
  float mix_in = 0;         // seconds — suggested point to start this track in a mix
  float mix_out = 0;        // seconds — suggested point to start mixing out
  std::vector<Cue> cues;
  std::vector<Loop> loops;
  std::vector<float> energy; // normalized RMS per bar (0.0–1.0)
  std::vector<float> beat_density; // beats per bar normalized (0=no beats, 1=steady 4-on-floor)

  // Per-band energy per bar (for structure detection)
  std::vector<float> low_energy;   // 20-200Hz per bar (kick/bass presence)
  std::vector<float> mid_energy;   // 200-4kHz per bar (melody/vocal/synth)
  std::vector<float> high_energy;  // 4k-16kHz per bar (hihats/cymbals/air)

  // Kick pattern: 1 = kick onset detected, 0 = no kick. Per eighth note from first_beat.
  std::vector<uint8_t> kick_pattern;

  // Snare/clap pattern: 1 = snare onset detected, 0 = none. Per eighth note from first_beat.
  // Typically on the backbeat (beats 2 and 4).
  std::vector<uint8_t> snare_pattern;

  // Bassline presence: 1 = sustained bass note playing. Per eighth note from first_beat.
  std::vector<uint8_t> bass_pattern;

  // Lead melody presence: 1 = sustained melodic/tonal content. Per eighth note from first_beat.
  std::vector<uint8_t> melody_pattern;

  // Hi-hat / shaker pattern: 1 = bright transient. Per eighth note from first_beat.
  std::vector<uint8_t> hat_pattern;

  // Mood analysis (computed from spectral features + key mode)
  float valence = 0;    // −1 (dark/melancholic) to +1 (bright/uplifting)
  float intensity = 0;  // −1 (ambient/chill) to +1 (driving/hard)
  // Raw spectral features (0–1 normalized)
  float brightness = 0;      // spectral centroid ratio (high freq content)
  float warmth = 0;           // low-mid energy (200–800Hz)
  float vocal_presence = 0;   // energy in 1–4kHz band
  float drive = 0;            // onset density (rhythmic activity)

  // Derived helpers
  float beat_sec() const { return bpm > 0 ? 60.0f / bpm : 0.5f; }
  float bar_sec() const { return beat_sec() * 4.0f; }

  /** @brief Get beat position closest to a given time */
  float snap_to_beat(float t) const {
    if (bpm <= 0 || first_beat < 0) return t;
    float bs = beat_sec();
    float beats_from_first = (t - first_beat) / bs;
    float snapped = first_beat + std::round(beats_from_first) * bs;
    return snapped >= 0 ? snapped : first_beat;
  }

  /** @brief Get phrase boundary (every N bars) closest to a given time */
  float snap_to_phrase(float t, int bars_per_phrase = 8) const {
    float phrase_sec = bar_sec() * bars_per_phrase;
    if (phrase_sec <= 0) return t;
    float phrases_from_first = (t - first_beat) / phrase_sec;
    return first_beat + std::round(phrases_from_first) * phrase_sec;
  }
};

}  // namespace show_master
