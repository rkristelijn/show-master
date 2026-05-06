// MiniMp3Decoder — decodes MP3 to interleaved float PCM using minimp3
#pragma once

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_FLOAT_OUTPUT
#include "minimp3_ex.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace show_master {

/**
 * @brief Decoded audio buffer: interleaved float samples + metadata.
 */
struct AudioBuffer {
  std::vector<float> samples;  // interleaved: [L0,R0,L1,R1,...]
  int channels = 0;
  int sample_rate = 0;
  size_t total_frames = 0;  // samples.size() / channels

  float duration_sec() const {
    return sample_rate > 0 ? static_cast<float>(total_frames) / sample_rate : 0;
  }
};

/**
 * @brief Decodes an entire MP3 file into memory as float PCM.
 */
class MiniMp3Decoder {
 public:
  static AudioBuffer decode(const std::string& path) {
    mp3dec_ex_t dec{};
    if (mp3dec_ex_open(&dec, path.c_str(), MP3D_SEEK_TO_SAMPLE)) {
      throw std::runtime_error("Failed to open: " + path);
    }

    AudioBuffer buf;
    buf.channels = dec.info.channels;
    buf.sample_rate = dec.info.hz;
    buf.total_frames = dec.samples / dec.info.channels;
    buf.samples.resize(dec.samples);

    size_t read = mp3dec_ex_read(&dec, buf.samples.data(), dec.samples);
    buf.samples.resize(read);
    buf.total_frames = read / buf.channels;

    mp3dec_ex_close(&dec);
    return buf;
  }
};

}  // namespace show_master
