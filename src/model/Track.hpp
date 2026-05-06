// Track metadata for Show-Master
#pragma once
#include <string>

namespace show_master {

struct Track {
  std::string path;
  std::string title;
  float bpm = 0.0f;
  std::string key;
  float duration_sec = 0.0f;
  float first_beat_sec = 0.0f;  // position of first downbeat

  Track() = default;
  Track(const std::string& p, const std::string& t, float b, const std::string& k, float d)
      : path(p), title(t), bpm(b), key(k), duration_sec(d) {}
};

}  // namespace show_master
