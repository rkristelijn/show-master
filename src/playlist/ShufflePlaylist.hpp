// ShufflePlaylist — randomized track order
#pragma once
#include "interfaces/IPlaylist.hpp"
#include <algorithm>
#include <random>
#include <stdexcept>

namespace show_master {

/**
 * @brief Playlist that shuffles tracks randomly.
 */
class ShufflePlaylist : public IPlaylist {
 public:
  void add(const Track& track) override { tracks_.push_back(track); }

  /** @brief Shuffle all tracks using a random seed. */
  void shuffle() {
    std::random_device rd;
    std::mt19937 rng(rd());
    std::shuffle(tracks_.begin(), tracks_.end(), rng);
    pos_ = 0;
  }

  Track next() override {
    if (!has_next()) throw std::out_of_range("Playlist empty");
    return tracks_[pos_++];
  }

  bool has_next() const override { return pos_ < tracks_.size(); }
  size_t size() const override { return tracks_.size(); }

 private:
  std::vector<Track> tracks_;
  size_t pos_ = 0;
};

}  // namespace show_master
