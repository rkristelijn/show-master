// AudioEngine — the heart of Show-Master
#pragma once
#include "interfaces/IAudioOutput.hpp"
#include "interfaces/IFileDecoder.hpp"
#include "interfaces/IPlaylist.hpp"
#include <iostream>
#include <memory>

namespace show_master {

/**
 * @brief The heart of Show-Master.
 *
 * Uses Dependency Injection to control audio playback via
 * injected drivers and decoders.
 */
class AudioEngine {
 public:
  AudioEngine(std::shared_ptr<IAudioOutput> output, std::shared_ptr<IFileDecoder> decoder)
      : m_output(std::move(output)), m_decoder(std::move(decoder)) {
    std::cout << "[AudioEngine] Initialized." << std::endl;
  }

  /** @brief Load and play a single track by path. */
  void load_and_play(const std::string& path) {
    std::cout << "[AudioEngine] Loading: " << path << std::endl;
    try {
      auto buffer = m_decoder->decode(path);
      if (!buffer.empty()) {
        m_output->play_buffer(buffer.data(), buffer.size());
      }
    } catch (const std::exception& e) {
      std::cerr << "[AudioEngine] Error: " << e.what() << std::endl;
    }
  }

  /** @brief Play all tracks from a playlist sequentially. */
  void play_playlist(IPlaylist& playlist) {
    std::cout << "[AudioEngine] Playing playlist (" << playlist.size() << " tracks)" << std::endl;
    int n = 1;
    while (playlist.has_next()) {
      auto track = playlist.next();
      std::cout << "[AudioEngine] Track " << n++ << ": " << track.title
                << " (" << track.bpm << " BPM, key=" << track.key << ")" << std::endl;
      load_and_play(track.path);
    }
    std::cout << "[AudioEngine] Playlist finished." << std::endl;
  }

  /** @brief Stop playback. */
  void stop() {
    std::cout << "[AudioEngine] Stop." << std::endl;
    m_output->stop();
  }

 private:
  std::shared_ptr<IAudioOutput> m_output;
  std::shared_ptr<IFileDecoder> m_decoder;
};

}  // namespace show_master
