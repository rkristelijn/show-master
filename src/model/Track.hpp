// Track metadata for Show-Master
#pragma once
#include <string>

namespace show_master {

/**
 * @brief Represents a single audio track with analysis metadata.
 */
struct Track {
  std::string path;
  std::string title;
  float bpm = 0.0f;
  std::string key;       // e.g. "Am", "C", "F#m"
  float duration_sec = 0.0f;

  Track() = default;
  Track(const std::string& p, const std::string& t, float b, const std::string& k, float d)
      : path(p), title(t), bpm(b), key(k), duration_sec(d) {}
};

}  // namespace show_master
