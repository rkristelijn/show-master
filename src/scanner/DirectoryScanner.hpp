// DirectoryScanner — finds mp3 files and creates Track objects
#pragma once
#include "analysis/BpmAnalyzer.hpp"
#include "model/Track.hpp"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace show_master {

/**
 * @brief Scans a directory for mp3 files and builds Track objects.
 */
class DirectoryScanner {
 public:
  /**
   * @brief Scan a directory for mp3 files.
   * @param dir Path to scan.
   * @return Vector of Track objects with title and BPM populated.
   */
  static std::vector<Track> scan(const std::string& dir) {
    std::vector<Track> tracks;
    std::string cmd = "find \"" + dir + "\" -name '*.mp3' -type f ! -name '._*' 2>/dev/null";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return tracks;

    char line[1024];
    while (fgets(line, sizeof(line), pipe)) {
      std::string path(line);
      // Remove trailing newline
      if (!path.empty() && path.back() == '\n') path.pop_back();
      if (path.empty()) continue;

      Track t;
      t.path = path;
      t.title = extract_title(path);
      BpmAnalyzer::analyze(t);
      tracks.push_back(t);
    }
    pclose(pipe);
    return tracks;
  }

 private:
  /** @brief Extract a readable title from a file path. */
  static std::string extract_title(const std::string& path) {
    auto slash = path.rfind('/');
    std::string name = (slash != std::string::npos) ? path.substr(slash + 1) : path;
    // Remove .mp3 extension
    auto dot = name.rfind(".mp3");
    if (dot != std::string::npos) name.resize(dot);
    return name;
  }
};

}  // namespace show_master
