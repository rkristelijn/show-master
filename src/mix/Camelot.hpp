// Camelot — harmonic mixing key compatibility (Camelot wheel)
#pragma once
#include <cstdlib>
#include <string>

namespace show_master {

struct CamelotCode {
  int number = 0;   // 1-12
  char letter = ' '; // A=minor, B=major
  bool valid() const { return number >= 1 && number <= 12 && (letter == 'A' || letter == 'B'); }
  bool operator==(const CamelotCode& o) const { return number == o.number && letter == o.letter; }
  std::string str() const { return valid() ? std::to_string(number) + letter : "?"; }
};

class Camelot {
 public:
  /** @brief Convert musical key string to Camelot code */
  static CamelotCode from_key(const std::string& key) {
    // Minor keys (A suffix)
    if (key == "Abm") return {1, 'A'};
    if (key == "Ebm") return {2, 'A'};
    if (key == "Bbm") return {3, 'A'};
    if (key == "Fm")  return {4, 'A'};
    if (key == "Cm")  return {5, 'A'};
    if (key == "Gm")  return {6, 'A'};
    if (key == "Dm")  return {7, 'A'};
    if (key == "Am")  return {8, 'A'};
    if (key == "Em")  return {9, 'A'};
    if (key == "Bm")  return {10, 'A'};
    if (key == "Gbm" || key == "F#m") return {11, 'A'};
    if (key == "Dbm" || key == "C#m") return {12, 'A'};
    // Major keys (B suffix)
    if (key == "B")   return {1, 'B'};
    if (key == "Gb" || key == "F#") return {2, 'B'};
    if (key == "Db" || key == "C#") return {3, 'B'};
    if (key == "Ab" || key == "G#") return {4, 'B'};
    if (key == "Eb")  return {5, 'B'};
    if (key == "Bb")  return {6, 'B'};
    if (key == "F")   return {7, 'B'};
    if (key == "C")   return {8, 'B'};
    if (key == "G")   return {9, 'B'};
    if (key == "D")   return {10, 'B'};
    if (key == "A")   return {11, 'B'};
    if (key == "E")   return {12, 'B'};
    return {};
  }

  /** @brief Check if two keys are compatible for harmonic mixing */
  static bool compatible(const std::string& key_a, const std::string& key_b) {
    auto a = from_key(key_a), b = from_key(key_b);
    if (!a.valid() || !b.valid()) return true;  // unknown key = always OK
    return compatible(a, b);
  }

  static bool compatible(CamelotCode a, CamelotCode b) {
    if (a == b) return true;                                    // same key
    if (a.number == b.number) return true;                      // relative major/minor (8A↔8B)
    if (a.letter == b.letter) {
      int diff = std::abs(a.number - b.number);
      if (diff == 1 || diff == 11) return true;                 // adjacent on wheel (+1/-1)
    }
    return false;
  }

  /** @brief Score compatibility: 0=perfect, 1=good, 2=ok, -1=clash */
  static int score(const std::string& key_a, const std::string& key_b) {
    auto a = from_key(key_a), b = from_key(key_b);
    if (!a.valid() || !b.valid()) return 1;
    if (a == b) return 0;
    if (a.number == b.number) return 1;  // relative major/minor
    if (a.letter == b.letter) {
      int diff = std::abs(a.number - b.number);
      if (diff == 1 || diff == 11) return 1;  // adjacent
    }
    // Energy boost: +1 semitone (number+1, same letter)
    if (a.letter == b.letter) {
      int diff = (b.number - a.number + 12) % 12;
      if (diff == 2) return 2;  // two steps = still usable
    }
    return -1;
  }
};

}  // namespace show_master
