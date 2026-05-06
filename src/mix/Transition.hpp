// Transition — defines how two tracks are mixed together
#pragma once
#include <string>

namespace show_master {

/**
 * @brief EQ state at a point in the transition (0.0 = kill, 1.0 = full)
 */
struct EqState {
  float low = 1.0f, mid = 1.0f, high = 1.0f, gain = 1.0f;
};

/**
 * @brief A transition defines how deck A fades out and deck B fades in.
 *
 * The transition is defined in bars. At each point (0.0 → 1.0),
 * the EQ/gain for both decks is interpolated.
 */
struct Transition {
  std::string name;
  int bars = 16;  // total transition length in bars

  // EQ curves: start and end state for each deck
  EqState a_start, a_end;  // outgoing track
  EqState b_start, b_end;  // incoming track

  /** @brief Interpolate EQ state at progress p (0.0 → 1.0) */
  EqState a_at(float p) const { return lerp(a_start, a_end, p); }
  EqState b_at(float p) const { return lerp(b_start, b_end, p); }

 private:
  static EqState lerp(const EqState& a, const EqState& b, float t) {
    return {a.low + (b.low - a.low) * t,
            a.mid + (b.mid - a.mid) * t,
            a.high + (b.high - a.high) * t,
            a.gain + (b.gain - a.gain) * t};
  }
};

/**
 * @brief Library of standard DJ transitions
 */
namespace transitions {

/** Bass swap: B comes in without bass, then bass swaps at halfway */
inline Transition bass_swap() {
  return {"bass_swap", 16,
    {1, 1, 1, 1},    {0, 0, 0, 0},     // A: full → silent
    {0, 0.5, 0.7, 0.8}, {1, 1, 1, 1}};  // B: no bass, partial mids → full
}

/** EQ fade: gradual blend over 32 bars */
inline Transition eq_fade() {
  return {"eq_fade", 32,
    {1, 1, 1, 1},    {0, 0, 0, 0},     // A: full → silent
    {0, 0.3, 0.5, 0.6}, {1, 1, 1, 1}};  // B: minimal → full
}

/** Long blend: trance-style 64-bar transition */
inline Transition long_blend() {
  return {"long_blend", 64,
    {1, 1, 1, 1},    {0, 0.3, 0, 0},   // A: full → faded
    {0, 0.2, 0.3, 0.4}, {1, 1, 1, 1}};  // B: barely there → full
}

/** Drop swap: hard cut at 4 bars */
inline Transition drop_swap() {
  return {"drop_swap", 4,
    {1, 1, 1, 1},    {0, 0, 0, 0},     // A: full → cut
    {0, 0, 0, 0},    {1, 1, 1, 1}};     // B: silent → full drop
}

/** Filter sweep: HPF on outgoing, 8 bars */
inline Transition filter_sweep() {
  return {"filter_sweep", 8,
    {1, 1, 1, 1},    {0, 0, 0.3, 0},   // A: full → only highs → cut
    {0.3, 0.5, 0.5, 0.7}, {1, 1, 1, 1}}; // B: partial → full
}

/** All available transitions */
inline std::vector<Transition> all() {
  return {bass_swap(), eq_fade(), long_blend(), drop_swap(), filter_sweep()};
}

}  // namespace transitions
}  // namespace show_master
