// Tests for SimplePlaylist and BpmAnalyzer
#include <cassert>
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
  assert(A::parse_bpm_from_filename("no-bpm-here.mp3") == 120.0f);
  assert(A::parse_bpm_from_filename("weird [999bpm].mp3") == 120.0f);  // out of range
  std::cout << "  ✓ bpm_from_filename" << std::endl;
}

void test_bpm_analyze_track() {
  show_master::Track t("music/Artist - Song [145bpm].mp3", "Song", 0, "Am", 300);
  show_master::BpmAnalyzer::analyze(t);
  assert(t.bpm == 145.0f);
  std::cout << "  ✓ bpm_analyze_track" << std::endl;
}

int main() {
  std::cout << "Running tests..." << std::endl;
  test_playlist_basic();
  test_playlist_empty_throws();
  test_bpm_from_filename();
  test_bpm_analyze_track();
  std::cout << "All tests passed." << std::endl;
  return 0;
}
