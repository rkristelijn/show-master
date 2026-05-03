// Simple sequential playlist
#pragma once
#include "interfaces/IPlaylist.hpp"
#include <stdexcept>

namespace show_master {

/**
 * @brief Sequential playlist — plays tracks in order of addition.
 */
class SimplePlaylist : public IPlaylist {
 public:
  void add(const Track& track) override { tracks_.push_back(track); }

  Track next() override {
    if (!has_next()) throw std::out_of_range("Playlist empty");
    return tracks_[pos_++];
  }

  bool has_next() const override { return pos_ < tracks_.size(); }
  size_t size() const override { return tracks_.size(); }

  /** @brief Reset playback to the beginning. */
  void reset() { pos_ = 0; }

 private:
  std::vector<Track> tracks_;
  size_t pos_ = 0;
};

}  // namespace show_master
