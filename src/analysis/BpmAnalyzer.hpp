// BPM analyzer stub — estimates BPM from filename convention
#pragma once
#include "model/Track.hpp"
#include <string>

namespace show_master {

/**
 * @brief Stub BPM analyzer.
 *
 * Parses BPM from filename convention: "Artist - Title [120bpm].mp3"
 * Falls back to a default 120 BPM if no pattern is found.
 * In Phase 2 this will be replaced by real audio analysis (Aubio).
 */
class BpmAnalyzer {
 public:
  /**
   * @brief Analyze a track and populate its BPM field.
   * @param track Track to analyze (modified in place).
   */
  static void analyze(Track& track) {
    track.bpm = parse_bpm_from_filename(track.path);
  }

  /**
   * @brief Extract BPM from filename pattern "[NNNbpm]".
   * @return Parsed BPM or 120.0 as default.
   */
  static float parse_bpm_from_filename(const std::string& filename) {
    auto pos = filename.find("bpm]");
    if (pos == std::string::npos) pos = filename.find("bpm.");
    if (pos == std::string::npos) return 120.0f;

    // Walk backwards to find the start of the number
    auto num_end = pos;
    auto num_start = pos;
    while (num_start > 0 && (filename[num_start - 1] >= '0' && filename[num_start - 1] <= '9')) {
      --num_start;
    }
    if (num_start == num_end) return 120.0f;

    float bpm = std::stof(filename.substr(num_start, num_end - num_start));
    return (bpm >= 60.0f && bpm <= 200.0f) ? bpm : 120.0f;
  }
};

}  // namespace show_master
