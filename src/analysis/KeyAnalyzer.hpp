// KeyAnalyzer — musical key detection via libkeyfinder
#pragma once
#include "implementations/MiniMp3Decoder.hpp"
#include <keyfinder/keyfinder.h>
#include <string>

namespace show_master {

class KeyAnalyzer {
 public:
  /** @brief Detect musical key of an MP3 file. Returns e.g. "Am", "C", "F#m". */
  static std::string detect(const std::string& path) {
    auto buf = MiniMp3Decoder::decode(path);
    if (buf.samples.empty()) return "";

    KeyFinder::AudioData audio;
    audio.setFrameRate(buf.sample_rate);
    audio.setChannels(buf.channels);
    audio.addToSampleCount(buf.total_frames * buf.channels);

    for (size_t i = 0; i < buf.samples.size(); ++i)
      audio.setSample(i, static_cast<double>(buf.samples[i]));

    KeyFinder::KeyFinder kf;
    auto key = kf.keyOfAudio(audio);
    return key_to_string(key);
  }

  /** @brief Detect key from an already-decoded AudioBuffer (avoids double decode). */
  static std::string detect(const AudioBuffer& buf) {
    if (buf.samples.empty()) return "";

    KeyFinder::AudioData audio;
    audio.setFrameRate(buf.sample_rate);
    audio.setChannels(buf.channels);
    audio.addToSampleCount(buf.total_frames * buf.channels);

    for (size_t i = 0; i < buf.samples.size(); ++i)
      audio.setSample(i, static_cast<double>(buf.samples[i]));

    KeyFinder::KeyFinder kf;
    auto key = kf.keyOfAudio(audio);
    return key_to_string(key);
  }

 private:
  static std::string key_to_string(KeyFinder::key_t k) {
    switch (k) {
      case KeyFinder::A_MAJOR:      return "A";
      case KeyFinder::A_MINOR:      return "Am";
      case KeyFinder::B_FLAT_MAJOR: return "Bb";
      case KeyFinder::B_FLAT_MINOR: return "Bbm";
      case KeyFinder::B_MAJOR:      return "B";
      case KeyFinder::B_MINOR:      return "Bm";
      case KeyFinder::C_MAJOR:      return "C";
      case KeyFinder::C_MINOR:      return "Cm";
      case KeyFinder::D_FLAT_MAJOR: return "Db";
      case KeyFinder::D_FLAT_MINOR: return "Dbm";
      case KeyFinder::D_MAJOR:      return "D";
      case KeyFinder::D_MINOR:      return "Dm";
      case KeyFinder::E_FLAT_MAJOR: return "Eb";
      case KeyFinder::E_FLAT_MINOR: return "Ebm";
      case KeyFinder::E_MAJOR:      return "E";
      case KeyFinder::E_MINOR:      return "Em";
      case KeyFinder::F_MAJOR:      return "F";
      case KeyFinder::F_MINOR:      return "Fm";
      case KeyFinder::G_FLAT_MAJOR: return "Gb";
      case KeyFinder::G_FLAT_MINOR: return "Gbm";
      case KeyFinder::G_MAJOR:      return "G";
      case KeyFinder::G_MINOR:      return "Gm";
      case KeyFinder::A_FLAT_MAJOR: return "Ab";
      case KeyFinder::A_FLAT_MINOR: return "Abm";
      default:                      return "";
    }
  }
};

}  // namespace show_master
