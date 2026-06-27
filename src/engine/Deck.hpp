// Deck — single playback unit: decoded audio + time-stretch + gain
#pragma once

#include "implementations/MiniMp3Decoder.hpp"
#include "signalsmith-stretch.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <string>
#include <vector>

namespace show_master {

class Deck {
 public:
  void load(const std::string& path) {
    buffer_ = MiniMp3Decoder::decode(path);
    pos_ = 0;
    playing_ = false;
    deinterleave();
    stretch_.presetDefault(buffer_.channels, buffer_.sample_rate);
    stretch_.setTransposeFactor(1.0f);
  }

  void play() { playing_ = true; }
  void stop() { playing_ = false; }

  /** @brief Seek to a position in seconds (for cueing to first beat) */
  void seek_to(float seconds) {
    size_t frame = static_cast<size_t>(seconds * buffer_.sample_rate);
    pos_ = std::min(frame, buffer_.total_frames);
    stretch_.reset();
  }
  bool is_playing() const { return playing_; }
  bool is_loaded() const { return !buffer_.samples.empty(); }
  bool is_finished() const { return pos_ >= buffer_.total_frames; }

  void set_gain(float g) { gain_ = g; }
  float gain() const { return gain_; }

  /** @brief 3-band EQ gains: 0.0 = kill, 1.0 = unity */
  void set_eq_low(float g) { eq_low_ = g; }
  void set_eq_mid(float g) { eq_mid_ = g; }
  void set_eq_high(float g) { eq_high_ = g; }
  float eq_low() const { return eq_low_; }
  float eq_mid() const { return eq_mid_; }
  float eq_high() const { return eq_high_; }

  void set_rate(float r) { rate_ = r; }
  float rate() const { return rate_; }

  int channels() const { return buffer_.channels; }
  int sample_rate() const { return buffer_.sample_rate; }
  size_t total_frames() const { return buffer_.total_frames; }
  size_t position() const { return pos_; }

  float duration_sec() const { return buffer_.duration_sec(); }
  float position_sec() const {
    return buffer_.sample_rate > 0 ? static_cast<float>(pos_) / buffer_.sample_rate : 0;
  }

  // Loop: set loop region in frames. 0,0 = no loop.
  void set_loop(size_t start, size_t end) {
    loop_start_ = start;
    loop_end_ = end;
  }
  void clear_loop() { loop_start_ = loop_end_ = 0; }

  /**
   * @brief Render frames into interleaved output buffer.
   *
   * Reads from decoded audio, applies time-stretch at current rate,
   * applies gain. Returns number of frames actually written.
   */
  size_t render(float* output, size_t frames_requested) {
    if (!playing_ || !is_loaded() || is_finished()) {
      std::fill(output, output + frames_requested * buffer_.channels, 0.0f);
      return 0;
    }

    int ch = buffer_.channels;

    // For small rate differences (±4%), use simple resampling (pitch shifts with speed,
    // like a vinyl pitch slider). This keeps timing exact — no stretch buffer latency.
    if (rate_ > 0.96f && rate_ < 1.04f) {
      return render_resampled(output, frames_requested);
    }

    size_t frames_written = 0;
    while (frames_written < frames_requested && !is_finished()) {
      size_t chunk = std::min<size_t>(256, frames_requested - frames_written);
      size_t input_frames = static_cast<size_t>(std::ceil(chunk * rate_));
      input_frames = std::min(input_frames, available_frames());
      if (input_frames == 0) break;

      size_t output_frames = static_cast<size_t>(input_frames / rate_);
      output_frames = std::min(output_frames, frames_requested - frames_written);
      if (output_frames == 0) output_frames = 1;

      std::vector<const float*> in_ptrs(ch);
      std::vector<float*> out_ptrs(ch);
      std::vector<std::vector<float>> out_ch(ch, std::vector<float>(output_frames));
      for (int c = 0; c < ch; ++c) {
        in_ptrs[c] = channels_[c].data() + pos_;
        out_ptrs[c] = out_ch[c].data();
      }

      stretch_.process(in_ptrs, static_cast<int>(input_frames),
                       out_ptrs, static_cast<int>(output_frames));

      float g = gain_;
      for (size_t i = 0; i < output_frames; ++i)
        for (int c = 0; c < ch; ++c)
          output[(frames_written + i) * ch + c] = out_ch[c][i] * g;

      pos_ += input_frames;
      frames_written += output_frames;
      check_loop();
    }

    zero_fill(output, frames_written, frames_requested);
    if (is_finished() && !(loop_end_ > loop_start_)) playing_ = false;
    apply_eq(output, frames_written);
    return frames_written;
  }

 private:
  AudioBuffer buffer_;
  std::vector<std::vector<float>> channels_;  // deinterleaved per channel
  signalsmith::stretch::SignalsmithStretch<float> stretch_;

  size_t pos_ = 0;
  bool playing_ = false;
  float gain_ = 1.0f;
  float rate_ = 1.0f;
  float eq_low_ = 1.0f;
  float eq_mid_ = 1.0f;
  float eq_high_ = 1.0f;

  size_t loop_start_ = 0;
  size_t loop_end_ = 0;

  // Simple 2-pole crossover EQ state per channel (low < 200Hz, high > 3kHz)
  static constexpr int MAX_CH = 2;
  float lp1_[MAX_CH] = {};  // lowpass state for low band
  float lp2_[MAX_CH] = {};  // lowpass state for mid/high split

  /** @brief Apply 3-band EQ to interleaved output buffer in-place */
  void apply_eq(float* output, size_t frames) {
    if (eq_low_ >= 0.99f && eq_mid_ >= 0.99f && eq_high_ >= 0.99f) return;
    int ch = buffer_.channels;
    // Crossover coefficients (1-pole): fc=200Hz and fc=3000Hz at 44100Hz
    float a_lo = 0.0284f;   // 2*pi*200/44100
    float a_hi = 0.3593f;   // 2*pi*3000/44100 (clamped)
    for (size_t i = 0; i < frames; ++i) {
      for (int c = 0; c < ch && c < MAX_CH; ++c) {
        float s = output[i * ch + c];
        // Low band: lowpass at 200Hz
        lp1_[c] += a_lo * (s - lp1_[c]);
        float low = lp1_[c];
        float rest = s - low;
        // Mid/High split: lowpass at 3kHz on the rest
        lp2_[c] += a_hi * (rest - lp2_[c]);
        float mid = lp2_[c];
        float high = rest - mid;
        output[i * ch + c] = low * eq_low_ + mid * eq_mid_ + high * eq_high_;
      }
    }
  }

  size_t available_frames() const {
    if (loop_end_ > loop_start_ && pos_ < loop_end_) return loop_end_ - pos_;
    return (pos_ < buffer_.total_frames) ? buffer_.total_frames - pos_ : 0;
  }

  void check_loop() {
    if (loop_end_ > loop_start_ && pos_ >= loop_end_) {
      pos_ = loop_start_;
      stretch_.reset();
    }
  }

  void zero_fill(float* output, size_t written, size_t requested) {
    size_t remaining = (requested - written) * buffer_.channels;
    if (remaining > 0)
      std::fill(output + written * buffer_.channels,
                output + written * buffer_.channels + remaining, 0.0f);
  }

  /** @brief Direct copy without time-stretch — used when rate ~= 1.0 */
  size_t render_passthrough(float* output, size_t frames_requested) {
    int ch = buffer_.channels;
    size_t frames = std::min(frames_requested, available_frames());
    float g = gain_;
    for (size_t i = 0; i < frames; ++i)
      for (int c = 0; c < ch; ++c)
        output[i * ch + c] = channels_[c][pos_ + i] * g;
    pos_ += frames;
    check_loop();
    zero_fill(output, frames, frames_requested);
    if (is_finished() && !(loop_end_ > loop_start_)) playing_ = false;
    apply_eq(output, frames);
    return frames;
  }

  /** @brief Simple resampling: reads source at rate_, pitch shifts with speed.
   *  Timing is exact — pos_ advances by exactly frames_requested * rate_. */
  size_t render_resampled(float* output, size_t frames_requested) {
    int ch = buffer_.channels;
    float g = gain_;
    size_t frames_written = 0;

    for (size_t i = 0; i < frames_requested; ++i) {
      float src_pos = pos_ + i * rate_;
      size_t idx = static_cast<size_t>(src_pos);
      if (idx + 1 >= buffer_.total_frames) break;
      float frac = src_pos - idx;
      for (int c = 0; c < ch; ++c) {
        float s0 = channels_[c][idx];
        float s1 = channels_[c][idx + 1];
        output[i * ch + c] = (s0 + (s1 - s0) * frac) * g;
      }
      frames_written++;
    }

    pos_ += static_cast<size_t>(frames_written * rate_);
    check_loop();
    zero_fill(output, frames_written, frames_requested);
    if (is_finished() && !(loop_end_ > loop_start_)) playing_ = false;
    apply_eq(output, frames_written);
    return frames_written;
  }

  void deinterleave() {
    int ch = buffer_.channels;
    channels_.resize(ch);
    for (int c = 0; c < ch; ++c) {
      channels_[c].resize(buffer_.total_frames);
    }
    for (size_t i = 0; i < buffer_.total_frames; ++i) {
      for (int c = 0; c < ch; ++c) {
        channels_[c][i] = buffer_.samples[i * ch + c];
      }
    }
  }
};

}  // namespace show_master
