// DirectoryScanner — finds mp3 files and creates Track objects
#pragma once
#include "analysis/BpmAnalyzer.hpp"
#include "model/Track.hpp"
#include <cstdio>
#include <string>
#include <vector>

namespace show_master {

class DirectoryScanner {
 public:
  /** @brief Fast: find mp3 files, no analysis. */
  static std::vector<Track> find_files(const std::string& dir) {
    std::vector<Track> tracks;
    std::string cmd = "find \"" + dir + "\" -name '*.mp3' -type f ! -name '._*' 2>/dev/null | sort";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return tracks;

    char line[1024];
    while (fgets(line, sizeof(line), pipe)) {
      std::string path(line);
      if (!path.empty() && path.back() == '\n') path.pop_back();
      if (path.empty()) continue;
      Track t;
      t.path = path;
      t.title = extract_title(path);
      tracks.push_back(t);
    }
    pclose(pipe);
    return tracks;
  }

  /** @brief Find + analyze (legacy, used by play). */
  static std::vector<Track> scan(const std::string& dir) {
    auto tracks = find_files(dir);
    for (auto& t : tracks) BpmAnalyzer::analyze(t);
    return tracks;
  }

 private:
  static std::string extract_title(const std::string& path) {
    auto slash = path.rfind('/');
    std::string name = (slash != std::string::npos) ? path.substr(slash + 1) : path;
    auto dot = name.rfind(".mp3");
    if (dot != std::string::npos) name.resize(dot);
    return name;
  }
};

}  // namespace show_master
