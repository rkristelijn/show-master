// BPM analyzer — detects BPM via Aubio CLI, falls back to filename parsing
#pragma once
#include "model/Track.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace show_master {

/**
 * @brief BPM analyzer using Aubio CLI for real audio analysis.
 *
 * Strategy: try `aubio tempo` first, fall back to filename pattern "[NNNbpm]".
 */
class BpmAnalyzer {
 public:
  /** @brief Analyze a track: BPM via Aubio, first beat position, filename fallback. */
  static void analyze(Track& track) {
    float bpm = analyze_with_aubio(track.path);
    if (bpm <= 0.0f) bpm = parse_bpm_from_filename(track.path);
    track.bpm = bpm;
    track.first_beat_sec = detect_first_beat(track.path);
  }

  /** @brief Run `aubio tempo` on a file and return detected BPM. */
  static float analyze_with_aubio(const std::string& path) {
    std::string escaped;
    for (char c : path) {
      if (c == '\'')
        escaped += "'\\''";
      else
        escaped += c;
    }
    std::string cmd = "aubio tempo -i '" + escaped + "' 2>/dev/null";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return 0.0f;

    // aubio tempo outputs "125.03 bpm\n"
    float bpm = 0.0f;
    char line[256];
    while (fgets(line, sizeof(line), pipe)) {
      if (strstr(line, "bpm")) {
        bpm = std::strtof(line, nullptr);
      }
    }
    pclose(pipe);
    return (bpm >= 60.0f && bpm <= 200.0f) ? bpm : 0.0f;
  }

  /** @brief Extract BPM from filename pattern "[NNNbpm]". Returns 0 if not found. */
  static float parse_bpm_from_filename(const std::string& filename) {
    auto pos = filename.find("bpm]");
    if (pos == std::string::npos) pos = filename.find("bpm.");
    if (pos == std::string::npos) return 0.0f;

    auto num_end = pos;
    auto num_start = pos;
    while (num_start > 0 && filename[num_start - 1] >= '0' && filename[num_start - 1] <= '9') {
      --num_start;
    }
    if (num_start == num_end) return 0.0f;

    float bpm = std::stof(filename.substr(num_start, num_end - num_start));
    return (bpm >= 60.0f && bpm <= 200.0f) ? bpm : 0.0f;
  }

  /** @brief Calculate playback rate to match target BPM. Returns 1.0 if no adjustment needed. */
  static float playback_rate(float track_bpm, float target_bpm) {
    if (track_bpm <= 0.0f || target_bpm <= 0.0f) return 1.0f;
    float rate = target_bpm / track_bpm;
    return (rate >= 0.5f && rate <= 2.0f) ? rate : 1.0f;
  }

  /** @brief Detect first beat position in seconds via `aubio beat`. */
  static float detect_first_beat(const std::string& path) {
    std::string escaped;
    for (char c : path) {
      if (c == '\'') escaped += "'\\''";
      else escaped += c;
    }
    std::string cmd = "aubio beat -i '" + escaped + "' 2>/dev/null";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return 0.0f;

    float first = 0.0f;
    char line[256];
    if (fgets(line, sizeof(line), pipe)) {
      first = std::strtof(line, nullptr);
    }
    pclose(pipe);
    return first;
  }
};

}  // namespace show_master
