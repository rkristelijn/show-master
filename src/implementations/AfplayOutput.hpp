// AfplayOutput — plays audio via macOS afplay command
#pragma once
#include "interfaces/IAudioOutput.hpp"
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>

namespace show_master {

/**
 * @brief Real audio output using macOS afplay.
 *
 * Spawns afplay as a child process. Supports time-limited playback
 * and stop via SIGTERM to the child process.
 */
class AfplayOutput : public IAudioOutput {
 public:
  /** @brief Set max seconds per track (0 = full track). */
  void set_time_limit(float seconds) { time_limit_ = seconds; }

  void play_buffer(const float* /*buffer*/, size_t /*frames*/) override {
    // Not used — we play files directly via play_file()
  }

  /** @brief Play an mp3 file via afplay. */
  void play_file(const std::string& path) {
    std::string cmd = "afplay";
    if (time_limit_ > 0) {
      cmd += " -t " + std::to_string(static_cast<int>(time_limit_));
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
    pid_ = 0;
    int rc = system(cmd.c_str());
    if (rc != 0 && rc != 2) {  // 2 = SIGINT
      std::cerr << "[AfplayOutput] playback error: " << rc << std::endl;
    }
  }

  void set_volume(float volume) override {
    volume_ = volume;
    std::cout << "[AfplayOutput] Volume: " << static_cast<int>(volume * 100) << "%" << std::endl;
  }

  void stop() override {
    // Kill any running afplay
    system("killall afplay 2>/dev/null");
  }

 private:
  float time_limit_ = 0;
  float volume_ = 1.0f;
  pid_t pid_ = 0;
};

}  // namespace show_master
