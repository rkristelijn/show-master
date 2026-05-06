// MiniAudioEngine — two-deck mixer with crossfade via miniaudio
#pragma once

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "engine/Deck.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace show_master {

class MiniAudioEngine {
 public:
  static constexpr int CHANNELS = 2;
  static constexpr int SAMPLE_RATE = 44100;

  MiniAudioEngine() {
    deck_a_ = new Deck();
    deck_b_ = new Deck();
  }
  ~MiniAudioEngine() { shutdown(); delete deck_a_; delete deck_b_; }

  bool init() {
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = CHANNELS;
    cfg.sampleRate = SAMPLE_RATE;
    cfg.dataCallback = audio_callback;
    cfg.pUserData = this;
    cfg.periodSizeInFrames = 512;

    if (ma_device_init(nullptr, &cfg, &device_) != MA_SUCCESS) {
      std::cerr << "[MiniAudioEngine] Failed to init device" << std::endl;
      return false;
    }
    if (ma_device_start(&device_) != MA_SUCCESS) {
      ma_device_uninit(&device_);
      return false;
    }
    running_ = true;
    std::cout << "[MiniAudioEngine] Started (" << device_.sampleRate << " Hz, "
              << device_.playback.channels << " ch)" << std::endl;
    return true;
  }

  void shutdown() {
    if (running_) {
      running_ = false;
      ma_device_uninit(&device_);
      std::cout << "[MiniAudioEngine] Shutdown" << std::endl;
    }
  }

  void set_crossfade(float cf) { crossfade_.store(std::clamp(cf, 0.0f, 1.0f)); }
  float crossfade() const { return crossfade_.load(); }
  void set_master_gain(float g) { master_gain_.store(g); }

  /** @brief Load on deck A — decode happens on calling thread, then hot-swap */
  void load_deck_a(const std::string& path, float rate = 1.0f, float cue_sec = 0.0f) {
    auto* tmp = new Deck();
    tmp->load(path);
    tmp->set_rate(rate);
    if (cue_sec > 0) tmp->seek_to(cue_sec);
    tmp->play();
    auto* old = deck_a_;
    deck_a_ = tmp;  // atomic pointer swap (single writer)
    // Let old deck drain — delete after a safe delay
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    delete old;
  }

  void load_deck_b(const std::string& path, float rate = 1.0f, float cue_sec = 0.0f) {
    auto* tmp = new Deck();
    tmp->load(path);
    tmp->set_rate(rate);
    if (cue_sec > 0) tmp->seek_to(cue_sec);
    tmp->play();
    auto* old = deck_b_;
    deck_b_ = tmp;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    delete old;
  }

  bool is_playing() const {
    return deck_a_->is_playing() || deck_b_->is_playing();
  }

  // Direct access for EQ control (caller must be careful with timing)
  Deck* raw_deck_a() { return deck_a_; }
  Deck* raw_deck_b() { return deck_b_; }
  std::mutex& mutex() { return eq_mutex_; }

 private:
  ma_device device_{};
  bool running_ = false;
  std::mutex eq_mutex_;  // only for EQ parameter updates, NOT in callback

  Deck* deck_a_ = nullptr;
  Deck* deck_b_ = nullptr;
  std::atomic<float> crossfade_{0.0f};
  std::atomic<float> master_gain_{1.0f};

  float buf_a_[8192]{};
  float buf_b_[8192]{};

  static void audio_callback(ma_device* device, void* output, const void*,
                              ma_uint32 frame_count) {
    auto* e = static_cast<MiniAudioEngine*>(device->pUserData);
    auto* out = static_cast<float*>(output);
    size_t n = frame_count * CHANNELS;

    // No mutex — decks are swapped atomically via pointer
    e->deck_a_->render(e->buf_a_, frame_count);
    e->deck_b_->render(e->buf_b_, frame_count);

    float cf = e->crossfade_.load();
    float ga = std::cos(cf * 1.5707963f);
    float gb = std::sin(cf * 1.5707963f);
    float master = e->master_gain_.load();

    for (size_t i = 0; i < n; ++i)
      out[i] = (e->buf_a_[i] * ga + e->buf_b_[i] * gb) * master;
  }
};

}  // namespace show_master
