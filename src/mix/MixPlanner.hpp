// MixPlanner — generates a mix plan with BPM journey, mood flow, and harmonic mixing
#pragma once
#include "mix/Camelot.hpp"
#include "mix/Transition.hpp"
#include "model/TrackMeta.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <vector>

namespace show_master {

struct MixStep {
  size_t track_idx;
  float cue_in;
  float cue_out;
  float loop_start, loop_end;
  Transition transition;
  float playback_rate;
  float play_bpm;       // actual BPM this track plays at
  float track_energy;
};

struct MixPlan {
  float bpm_start = 122;
  float bpm_peak = 132;
  float bpm_end = 128;
  float peak_position = 0.75f;  // peak at 75% of the set
  std::vector<MixStep> steps;

  float bpm_at(float p) const {
    if (p < peak_position)
      return bpm_start + (bpm_peak - bpm_start) * (p / peak_position);
    else
      return bpm_peak + (bpm_end - bpm_peak) * ((p - peak_position) / (1.0f - peak_position));
  }
};

class MixPlanner {
 public:
  /** @brief Plan a mix with BPM curve and mood-aware track selection.
   *  target_bpm is used as the peak BPM; start is -6, end is -4. */
  static MixPlan plan(const std::vector<TrackMeta>& tracks, float target_bpm,
                      int max_tracks = 0, unsigned seed = 0) {
    MixPlan plan;
    plan.bpm_peak = target_bpm > 0 ? target_bpm : 128;
    plan.bpm_start = plan.bpm_peak - 6;
    plan.bpm_end = plan.bpm_peak - 4;
    if (tracks.empty()) return plan;

    std::mt19937 rng(seed ? seed : std::random_device{}());

    // Build candidate pool: all tracks with valid BPM
    std::vector<size_t> pool;
    for (size_t i = 0; i < tracks.size(); ++i)
      if (tracks[i].bpm > 0) pool.push_back(i);
    if (pool.empty()) return plan;

    int limit = max_tracks > 0 ? max_tracks : std::min(16, static_cast<int>(pool.size()));

    std::vector<bool> used(tracks.size(), false);
    std::string prev_artist;
    std::string current_key;

    for (int slot = 0; slot < limit; ++slot) {
      float p = limit > 1 ? static_cast<float>(slot) / (limit - 1) : 0.5f;
      float slot_bpm = plan.bpm_at(p);
      float target_energy = energy_curve(p);
      float target_valence = valence_curve(p);

      size_t best = SIZE_MAX;
      float best_score = 999;
      std::shuffle(pool.begin(), pool.end(), rng);

      for (auto idx : pool) {
        if (used[idx]) continue;
        auto& t = tracks[idx];
        float score = 0;

        // BPM fit: how much stretching needed? (weight: 4.0)
        float rate = slot_bpm / t.bpm;
        if (rate < 0.92f || rate > 1.08f) { score += 20; continue; }  // skip if >8% stretch
        score += std::abs(rate - 1.0f) * 4.0f;  // prefer less stretching

        // Energy match (weight: 2.0)
        score += std::abs(track_energy(t) - target_energy) * 2.0f;

        // Mood/valence match (weight: 1.5)
        score += std::abs(t.valence - target_valence) * 1.5f;

        // Spectral density: sparse tracks early, dense tracks later (weight: 1.5)
        float density = t.warmth * 0.6f + t.brightness * 0.4f;
        float target_density = density_curve(p);
        score += std::abs(density - target_density) * 1.5f;

        // Key compatibility (weight: 2.0)
        int ks = Camelot::score(current_key, t.key);
        if (ks <= 0) score += 0;
        else if (ks == 1) score += 0.5f;
        else if (ks == 2) score += 1.5f;
        else score += 5.0f;

        // Artist repeat penalty
        if (!t.artist.empty() && t.artist == prev_artist) score += 4.0f;

        if (score < best_score) { best_score = score; best = idx; }
      }

      if (best == SIZE_MAX) break;
      used[best] = true;
      current_key = tracks[best].key;
      prev_artist = tracks[best].artist;

      MixStep step;
      step.track_idx = best;
      step.track_energy = track_energy(tracks[best]);
      step.play_bpm = slot_bpm;
      step.playback_rate = slot_bpm / tracks[best].bpm;
      step.cue_in = tracks[best].mix_in;
      step.cue_out = tracks[best].mix_out;
      step.loop_start = step.loop_end = 0;

      // Pick transition to next track
      if (slot < limit - 1) {
        step.transition = pick_transition(tracks[best], p, rng);
      }

      plan.steps.push_back(step);
    }

    return plan;
  }

  static void print(const MixPlan& plan, const std::vector<TrackMeta>& tracks) {
    auto fmt = [](float sec) {
      int m = static_cast<int>(sec) / 60, s = static_cast<int>(sec) % 60;
      char buf[16]; std::snprintf(buf, sizeof(buf), "%d:%02d", m, s); return std::string(buf);
    };
    auto mood = [](float v) {
      if (v > 0.2f) return "bright";
      if (v > -0.1f) return "neutral";
      if (v > -0.3f) return "deep";
      return "dark";
    };

    std::cout << "=== Mix Plan (" << plan.steps.size() << " tracks, "
              << static_cast<int>(plan.bpm_start) << "→"
              << static_cast<int>(plan.bpm_peak) << "→"
              << static_cast<int>(plan.bpm_end) << " BPM) ===\n" << std::endl;

    for (size_t i = 0; i < plan.steps.size(); ++i) {
      auto& s = plan.steps[i];
      auto& t = tracks[s.track_idx];
      auto cam = Camelot::from_key(t.key);

      std::cout << "  " << i + 1 << ". " << t.artist << " - " << t.title;
      if (!t.remix.empty()) std::cout << " (" << t.remix << ")";
      std::cout << "\n     " << std::fixed << std::setprecision(1)
                << t.bpm << "→" << s.play_bpm << " BPM"
                << "  " << t.key << "[" << cam.str() << "]"
                << "  " << mood(t.valence)
                << "  " << fmt(s.cue_in) << "→" << fmt(s.cue_out);
      if (i < plan.steps.size() - 1)
        std::cout << "\n     ↔ " << s.transition.name << " (" << s.transition.bars << " bars)";
      std::cout << "\n" << std::endl;
    }
  }

 private:
  /** @brief Energy curve: warm-up → peak → slight cooldown */
  static float energy_curve(float p) {
    // Gradual build, peak at 80%, slight drop at end
    if (p < 0.8f) return 0.5f + p * 0.5f;   // 0.5 → 0.9
    return 0.9f - (p - 0.8f) * 0.5f;          // 0.9 → 0.8
  }

  /** @brief Valence curve: neutral → body → deep → emotional → up for finale */
  static float valence_curve(float p) {
    if (p < 0.2f) return -0.1f;              // start: slightly dark/neutral
    if (p < 0.4f) return 0.05f;              // body: neutral/warm
    if (p < 0.6f) return -0.15f;             // go deeper
    if (p < 0.8f) return -0.25f;             // emotional/deep
    return -0.1f;                              // finale: back up slightly
  }

  /** @brief Density curve: sparse → full → dense */
  static float density_curve(float p) {
    return 0.35f + p * 0.4f;                  // 0.35 → 0.75
  }

  static float track_energy(const TrackMeta& t) {
    if (t.energy.empty()) return 0.5f;
    auto sorted = t.energy;
    std::sort(sorted.begin(), sorted.end());
    size_t start = sorted.size() / 2;
    if (start >= sorted.size()) return 0.5f;
    return sorted[start + (sorted.size() - start) / 2];
  }

  /** @brief Pick transition based on track content and set position */
  static Transition pick_transition(const TrackMeta& outgoing, float set_pos, std::mt19937& rng) {
    // Check if outgoing track has melody at the end (near mix_out)
    bool outro_has_melody = false;
    for (auto& c : outgoing.cues) {
      if (c.type == "melody_end" && c.pos > outgoing.mix_out - 8 * outgoing.bar_sec())
        outro_has_melody = true;
    }

    // Check if there's a breakdown near the end
    bool has_late_breakdown = false;
    for (auto& c : outgoing.cues) {
      if (c.type == "breakdown" && c.pos > outgoing.duration_sec * 0.6f)
        has_late_breakdown = true;
    }

    // Deep/chill tracks → long blend
    if (outgoing.valence < -0.2f && outgoing.intensity < 0.5f) {
      return transitions::long_blend();
    }
    // Melody runs to the end → filter sweep or hard cut
    if (outro_has_melody) {
      std::uniform_int_distribution<int> d(0, 1);
      return d(rng) ? transitions::filter_sweep() : transitions::drop_swap();
    }
    // Late breakdown → drop swap (time the incoming drop)
    if (has_late_breakdown && set_pos > 0.4f) {
      return transitions::drop_swap();
    }
    // Peak of the set → bass swap (punchy)
    if (set_pos > 0.6f) {
      return transitions::bass_swap();
    }
    // Early/mid set: vary between eq_fade and bass_swap based on energy
    if (set_pos > 0.3f && outgoing.intensity > 0.0f) {
      std::uniform_int_distribution<int> d(0, 2);
      int r = d(rng);
      if (r == 0) return transitions::bass_swap();
      if (r == 1) return transitions::filter_sweep();
    }
    // Default: eq fade
    return transitions::eq_fade();
  }
};

}  // namespace show_master
