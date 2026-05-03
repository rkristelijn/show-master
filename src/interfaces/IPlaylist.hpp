// Playlist interface
#pragma once
#include "model/Track.hpp"
#include <vector>

namespace show_master {

/**
 * @brief Abstract interface for playlist management.
 */
class IPlaylist {
 public:
  virtual ~IPlaylist() = default;
  virtual void add(const Track& track) = 0;
  virtual Track next() = 0;
  virtual bool has_next() const = 0;
  virtual size_t size() const = 0;
};

}  // namespace show_master
