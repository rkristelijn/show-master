// AfplayOutput — plays audio via macOS afplay command
#pragma once
#include "interfaces/IAudioOutput.hpp"
#include <cstdlib>
#include <iostream>
#include <string>

namespace show_master {

/**
 * @brief Real audio output using macOS afplay.
 *
 * Spawns afplay as a child process. Supports time-limited playback,
 * playback rate adjustment (-r flag), and high-quality rate scaling (-q 1).
 *
 * Note: afplay -r changes speed AND pitch together. There is no
 * pitch-independent time-stretch in afplay. For pitch-correct tempo
 * adjustment, a real DSP pipeline (rubberband/soundtouch) would be needed.
 */
class AfplayOutput : public IAudioOutput {
 public:
  /** @brief Set max seconds per track (0 = full track). */
  void set_time_limit(float seconds) { time_limit_ = seconds; }

  /** @brief Set playback rate (1.0 = normal, >1 = faster, <1 = slower). */
  void set_rate(float rate) { rate_ = rate; }

  void play_buffer(const float* /*buffer*/, size_t /*frames*/) override {}

  /** @brief Play an mp3 file via afplay with optional rate adjustment. */
  void play_file(const std::string& path) {
    std::string cmd = "afplay";
    if (time_limit_ > 0)
      cmd += " -t " + std::to_string(static_cast<int>(time_limit_));
    if (rate_ != 1.0f) {
      cmd += " -r " + std::to_string(rate_);
      cmd += " -q 1";  // high quality rate scaling
    }
    // Escape single quotes in path for shell
    std::string escaped;
    for (char c : path) {
      if (c == '\'')
        escaped += "'\\''";
      else
        escaped += c;
    }
    cmd += " '" + escaped + "' 2>/dev/null";
    int rc = system(cmd.c_str());
    if (rc != 0 && rc != 2) {
      std::cerr << "[AfplayOutput] playback error: " << rc << std::endl;
    }
  }

  void set_volume(float volume) override { volume_ = volume; }

  void stop() override { system("killall afplay 2>/dev/null"); }

 private:
  float time_limit_ = 0;
  float rate_ = 1.0f;
  float volume_ = 1.0f;
};

}  // namespace show_master
