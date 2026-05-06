// Tests for SimplePlaylist, BpmAnalyzer, and playback rate calculation
#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>

#include "analysis/BpmAnalyzer.hpp"
#include "model/Track.hpp"
#include "playlist/SimplePlaylist.hpp"

void test_playlist_basic() {
  show_master::SimplePlaylist pl;
  assert(pl.size() == 0);
  assert(!pl.has_next());

  pl.add({"a.mp3", "Track A", 120, "Am", 200});
  pl.add({"b.mp3", "Track B", 130, "Cm", 300});
  assert(pl.size() == 2);
  assert(pl.has_next());

  auto t1 = pl.next();
  assert(t1.title == "Track A");
  auto t2 = pl.next();
  assert(t2.title == "Track B");
  assert(!pl.has_next());

  pl.reset();
  assert(pl.has_next());
  assert(pl.next().title == "Track A");
  std::cout << "  ✓ playlist_basic" << std::endl;
}

void test_playlist_empty_throws() {
  show_master::SimplePlaylist pl;
  bool threw = false;
  try {
    pl.next();
  } catch (const std::out_of_range&) {
    threw = true;
  }
  assert(threw);
  std::cout << "  ✓ playlist_empty_throws" << std::endl;
}

void test_bpm_from_filename() {
  using A = show_master::BpmAnalyzer;
  assert(A::parse_bpm_from_filename("DJ - Track [128bpm].mp3") == 128.0f);
  assert(A::parse_bpm_from_filename("DJ - Track [140bpm].mp3") == 140.0f);
  assert(A::parse_bpm_from_filename("DJ - Track [75bpm].mp3") == 75.0f);
  assert(A::parse_bpm_from_filename("no-bpm-here.mp3") == 0.0f);
  assert(A::parse_bpm_from_filename("weird [999bpm].mp3") == 0.0f);  // out of range
  std::cout << "  ✓ bpm_from_filename" << std::endl;
}

void test_bpm_analyze_track() {
  show_master::Track t("music/Artist - Song [145bpm].mp3", "Song", 0, "Am", 300);
  show_master::BpmAnalyzer::analyze(t);
  // Aubio won't find the file, so falls back to filename
  assert(t.bpm == 145.0f);
  std::cout << "  ✓ bpm_analyze_track" << std::endl;
}

void test_playback_rate() {
  using A = show_master::BpmAnalyzer;
  // Exact match → no adjustment
  assert(A::playback_rate(128.0f, 128.0f) == 1.0f);
  // Speed up: 128 → 140
  float rate = A::playback_rate(128.0f, 140.0f);
  assert(std::fabs(rate - 140.0f / 128.0f) < 0.001f);
  // Slow down: 140 → 128
  rate = A::playback_rate(140.0f, 128.0f);
  assert(std::fabs(rate - 128.0f / 140.0f) < 0.001f);
  // No target → 1.0
  assert(A::playback_rate(128.0f, 0.0f) == 1.0f);
  // No source → 1.0
  assert(A::playback_rate(0.0f, 128.0f) == 1.0f);
  // Extreme ratio clamped to 1.0
  assert(A::playback_rate(60.0f, 200.0f) == 1.0f);
  std::cout << "  ✓ playback_rate" << std::endl;
}

void test_playback_rate_edge_cases() {
  using A = show_master::BpmAnalyzer;
  // Boundary: exactly 2x should still be valid
  assert(A::playback_rate(64.0f, 128.0f) == 2.0f);
  // Boundary: exactly 0.5x should still be valid
  assert(A::playback_rate(128.0f, 64.0f) == 0.5f);
  // Negative values → 1.0
  assert(A::playback_rate(-10.0f, 128.0f) == 1.0f);
  assert(A::playback_rate(128.0f, -10.0f) == 1.0f);
  std::cout << "  ✓ playback_rate_edge_cases" << std::endl;
}

int main() {
  std::cout << "Running tests..." << std::endl;
  test_playlist_basic();
  test_playlist_empty_throws();
  test_bpm_from_filename();
  test_bpm_analyze_track();
  test_playback_rate();
  test_playback_rate_edge_cases();
  std::cout << "All tests passed." << std::endl;
  return 0;
}
