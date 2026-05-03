// Show-Master — Autonomous DJ System
#include <csignal>
#include <iostream>
#include <memory>

#include "implementations/AfplayOutput.hpp"
#include "playlist/ShufflePlaylist.hpp"
#include "scanner/DirectoryScanner.hpp"

static volatile bool running = true;

static void signal_handler(int /*sig*/) {
  running = false;
  // Kill current afplay so we exit cleanly
  system("killall afplay 2>/dev/null");
}

int main(int argc, char* argv[]) {
  std::string music_dir = (argc > 1) ? argv[1] : "~/Music/Gius' Earcandy";

  // Expand ~ to HOME
  if (music_dir[0] == '~') {
    const char* home = getenv("HOME");
    if (home) music_dir = std::string(home) + music_dir.substr(1);
  }

  std::cout << "--- Show-Master ---" << std::endl;
  std::cout << "Scanning: " << music_dir << std::endl;

  // 1. Scan directory for mp3s
  auto tracks = show_master::DirectoryScanner::scan(music_dir);
  if (tracks.empty()) {
    std::cerr << "No mp3 files found in " << music_dir << std::endl;
    return 1;
  }
  std::cout << "Found " << tracks.size() << " tracks" << std::endl;

  // 2. Build shuffled playlist
  show_master::ShufflePlaylist playlist;
  for (const auto& t : tracks) playlist.add(t);
  playlist.shuffle();

  // 3. Setup audio output (30s per track for demo, Ctrl+C to skip/quit)
  auto output = std::make_shared<show_master::AfplayOutput>();
  output->set_time_limit(30);

  signal(SIGINT, signal_handler);
  std::cout << "Playing (30s per track, Ctrl+C to stop)...\n" << std::endl;

  // 4. Play
  int n = 1;
  while (playlist.has_next() && running) {
    auto track = playlist.next();
    std::cout << "[" << n++ << "/" << playlist.size() << "] " << track.title;
    if (track.bpm != 120.0f) std::cout << " (" << track.bpm << " BPM)";
    std::cout << std::endl;
    output->play_file(track.path);
  }

  std::cout << "\n--- Show-Master Shutdown ---" << std::endl;
  return 0;
}
