// StructureAnalyzer — offline analysis: BPM, beats, energy, cue points, loops
#pragma once
#include "implementations/MiniMp3Decoder.hpp"
#include "analysis/KeyAnalyzer.hpp"
#include "analysis/Id3Reader.hpp"
#include "mix/Camelot.hpp"
#include "model/TrackMeta.hpp"
#include "model/TrackMetaJson.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <string>
#include <vector>

namespace show_master {

class StructureAnalyzer {
 public:
  /** @brief Full analysis of a single track. */
  static TrackMeta analyze(const std::string& path) {
    TrackMeta m;
    m.path = path;
    m.title = extract_title(path);

    // 0. Metadata from ID3 tags + filename
    auto tags = Id3Reader::read(path);
    static auto rules = FilenameParser::load_rules();
    auto parsed = FilenameParser::parse(path, rules);
    m.artist = tags.artist.empty() ? parsed.artist : tags.artist;
    m.title = tags.title.empty() ? parsed.title : tags.title;
    m.remix = parsed.mix;
    m.genre = tags.genre;
    FilenameParser::apply_rules(m.artist, rules);
    FilenameParser::apply_rules(m.title, rules);
    FilenameParser::apply_rules(m.remix, rules);

    // 1. Decode MP3
    auto buf = MiniMp3Decoder::decode(path);
    m.duration_sec = buf.duration_sec();
    m.sample_rate = buf.sample_rate;
    m.channels = buf.channels;

    // 2. BPM + beat grid via Aubio CLI
    m.bpm = detect_bpm(path);
    auto beats = detect_beat_grid(path);
    if (m.bpm <= 0) m.bpm = 128.0f;
    // Snap BPM to nearest integer if within 0.1 (DAW-produced tracks are exact)
    float rounded = std::round(m.bpm);
    if (std::abs(m.bpm - rounded) < 0.1f) m.bpm = rounded;
    m.first_beat = find_first_beat(beats, m.bpm);
    if (m.first_beat < 0) m.first_beat = 0;

    // 3. Energy envelope per bar
    m.energy = compute_energy(buf, m.bpm, m.first_beat);

    // 3a. Per-band energy (low/mid/high) for structure detection
    compute_band_energy(buf, m);

    // 3b. Beat density per bar (detects breakdowns/white spots)
    m.beat_density = compute_beat_density(beats, m.bpm, m.first_beat, m.duration_sec);

    // 4. Key detection (reuse decoded buffer)
    m.key = KeyAnalyzer::detect(buf);

    // 5. Cue points from energy + band analysis
    detect_cues(m);

    // 5b. Anchor beat grid on kick drum (most reliable downbeat)
    anchor_first_beat(m, buf);

    // 5c. Kick pattern per eighth note (for visualizer)
    detect_kick_pattern(m, buf);

    // 6. Loop suggestions
    detect_loops(m);

    // 7. Mix in/out points
    compute_mix_points(m);

    // 8. Mood analysis (spectral features → valence/intensity)
    compute_mood(buf, m);

    return m;
  }

  /** @brief Incremental: read existing JSON, only compute missing fields. Returns what was done. */
  static TrackMeta analyze_incremental(const std::string& path, std::string& work_done) {
    TrackMeta m;
    bool had_json = TrackMetaJson::read(path, m);
    m.path = path;
    if (m.title.empty()) m.title = extract_title(path);

    bool need_aubio = (m.bpm <= 0 || m.first_beat <= 0);
    bool need_key = m.key.empty();
    bool need_energy = m.energy.empty();
    bool need_cues = m.cues.empty();
    bool need_bd = m.beat_density.empty();
    bool need_meta = m.artist.empty() || has_junk(m.title) || has_junk(m.remix) || has_junk(m.artist);
    bool need_mood = (m.valence == 0 && m.intensity == 0 && m.brightness == 0);
    bool need_bands = m.mid_energy.empty();
    bool need_kick = m.kick_pattern.empty() || m.snare_pattern.empty() || m.bass_pattern.empty() || m.melody_pattern.empty() || m.hat_pattern.empty();

    if (had_json && !need_aubio && !need_key && !need_energy && !need_cues && !need_meta && !need_bd && !need_mood && !need_bands && !need_kick) {
      work_done = "up to date";
      return m;
    }

    std::vector<std::string> did;

    // Metadata from ID3 tags + filename
    if (need_meta) {
      auto tags = Id3Reader::read(path);
      static auto rules = FilenameParser::load_rules();
      auto parsed = FilenameParser::parse(path, rules);
      m.artist = tags.artist.empty() ? parsed.artist : tags.artist;
      m.title = tags.title.empty() ? parsed.title : tags.title;
      if (m.remix.empty()) m.remix = parsed.mix;
      if (m.genre.empty()) m.genre = tags.genre;
      // Apply cleanup rules to all text fields
      FilenameParser::apply_rules(m.artist, rules);
      FilenameParser::apply_rules(m.title, rules);
      FilenameParser::apply_rules(m.remix, rules);
      did.push_back("meta");
    }
    AudioBuffer buf;

    if (need_aubio || need_bd) {
      m.bpm = detect_bpm(path);
      auto beats = detect_beat_grid(path);
      if (m.bpm <= 0) m.bpm = 128.0f;
      float rounded = std::round(m.bpm);
      if (std::abs(m.bpm - rounded) < 0.1f) m.bpm = rounded;
      m.first_beat = find_first_beat(beats, m.bpm);
      if (m.first_beat < 0) m.first_beat = 0;
      if (need_bd && m.duration_sec > 0)
        m.beat_density = compute_beat_density(beats, m.bpm, m.first_beat, m.duration_sec);
      did.push_back("bpm");
    }
    if (need_energy || need_cues || need_key || need_mood || need_bands || need_kick) {
      buf = MiniMp3Decoder::decode(path);
      if (m.duration_sec <= 0) {
        m.duration_sec = buf.duration_sec();
        m.sample_rate = buf.sample_rate;
        m.channels = buf.channels;
      }
    }
    if (need_energy) {
      m.energy = compute_energy(buf, m.bpm, m.first_beat);
      did.push_back("energy");
    }
    if (need_bands) {
      compute_band_energy(buf, m);
      did.push_back("bands");
    }
    if (need_key) {
      m.key = KeyAnalyzer::detect(buf);
      did.push_back("key");
    }
    if (need_cues || need_bd || need_bands) {
      m.cues.clear(); m.loops.clear();
      detect_cues(m);
      anchor_first_beat(m, buf);
      detect_kick_pattern(m, buf);
      detect_loops(m);
      compute_mix_points(m);
      did.push_back("cues");
    } else if (need_kick) {
      detect_kick_pattern(m, buf);
      did.push_back("kick");
    }
    if (need_mood) {
      compute_mood(buf, m);
      did.push_back("mood");
    }

    work_done = "";
    for (size_t i = 0; i < did.size(); ++i) {
      if (i) work_done += "+";
      work_done += did[i];
    }
    return m;
  }

 private:
  static std::string extract_title(const std::string& path) {
    auto slash = path.rfind('/');
    std::string name = (slash != std::string::npos) ? path.substr(slash + 1) : path;
    auto dot = name.rfind(".mp3");
    if (dot != std::string::npos) name.resize(dot);
    return name;
  }

  static float detect_bpm(const std::string& path) {
    auto cmd = shell_escape("aubio tempo -i", path);
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return 0;
    float bpm = 0;
    char line[256];
    while (fgets(line, sizeof(line), pipe))
      if (strstr(line, "bpm")) bpm = std::strtof(line, nullptr);
    pclose(pipe);
    if (bpm < 60 || bpm > 200) bpm = 0;

    // Grid BPM (8-beat spans with outlier rejection) is more reliable
    auto beats = detect_beat_grid(path);
    float grid_bpm = bpm_from_beat_grid(beats);
    if (grid_bpm > 0) return grid_bpm;  // always prefer grid when available
    return bpm;
  }

  /** @brief Find the true first beat by extrapolating backward from the beat grid.
   *  Aubio often misses the first 1-2 beats. We find the stable interval,
   *  then extrapolate back to find the earliest downbeat after t=0.
   *  We average the phase of multiple stable beats to reduce jitter. */
  static float find_first_beat(const std::vector<float>& beats, float bpm) {
    if (beats.empty() || bpm <= 0) return 0;
    float beat_sec = 60.0f / bpm;

    // Find first stable region (consecutive beats at ~beat_sec intervals)
    size_t stable_start = 0;
    bool found = false;
    for (size_t i = 0; i + 3 < beats.size(); ++i) {
      float d1 = beats[i+1] - beats[i];
      float d2 = beats[i+2] - beats[i+1];
      float d3 = beats[i+3] - beats[i+2];
      if (d1 > beat_sec * 0.85f && d1 < beat_sec * 1.15f &&
          d2 > beat_sec * 0.85f && d2 < beat_sec * 1.15f &&
          d3 > beat_sec * 0.85f && d3 < beat_sec * 1.15f) {
        stable_start = i;
        found = true;
        break;
      }
    }
    if (!found) return beats[0];

    // Average the phase offset of beats in the stable region relative to beat grid
    // This cancels out aubio's jitter (sometimes early, sometimes late)
    float anchor = beats[stable_start];
    float phase_sum = 0;
    int phase_count = 0;
    for (size_t i = stable_start; i < std::min(stable_start + 32, beats.size()); ++i) {
      float dt = beats[i] - anchor;
      if (dt < 0) continue;
      float phase = std::fmod(dt, beat_sec);
      if (phase > beat_sec * 0.5f) phase -= beat_sec;  // wrap to [-half, +half]
      phase_sum += phase;
      phase_count++;
    }
    float avg_phase = phase_count > 0 ? phase_sum / phase_count : 0;
    anchor += avg_phase;  // shift anchor to averaged position

    // Extrapolate backward to first beat after t=0
    float fb = anchor;
    while (fb - beat_sec >= 0) fb -= beat_sec;
    return fb;
  }

  static float detect_first_beat(const std::string& path) {
    auto beats = detect_beat_grid(path);
    return beats.empty() ? 0 : beats[0];
  }

  /** @brief Get full beat grid from aubio */
  static std::vector<float> detect_beat_grid(const std::string& path) {
    auto cmd = shell_escape("aubio beat -i", path);
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return {};
    std::vector<float> beats;
    char line[256];
    while (fgets(line, sizeof(line), pipe)) {
      float t = std::strtof(line, nullptr);
      if (t > 0) beats.push_back(t);
    }
    pclose(pipe);
    return beats;
  }

  /** @brief Derive BPM from beat grid using the longest stable run of beats.
   *  Aubio often misses beats in intros/breakdowns. We find the longest consecutive
   *  section where beat intervals are consistent, then measure BPM from that. */
  static float bpm_from_beat_grid(const std::vector<float>& beats) {
    if (beats.size() < 16) return 0;

    // Use 12-beat spans: cancels aubio's per-beat jitter while remaining
    // robust against occasional missed beats
    constexpr int SPAN = 12;
    std::vector<float> span_intervals;
    span_intervals.reserve(beats.size() - SPAN);
    for (size_t i = SPAN; i < beats.size(); ++i)
      span_intervals.push_back((beats[i] - beats[i - SPAN]) / SPAN);

    std::sort(span_intervals.begin(), span_intervals.end());
    float median = span_intervals[span_intervals.size() / 2];

    float bpm = 60.0f / median;
    return (bpm >= 60 && bpm <= 200) ? bpm : 0;
  }

  /** @brief Compute BPM locally between two time positions using beat grid. */
  static float local_bpm(const std::vector<float>& beats, float t_start, float t_end) {
    std::vector<float> local;
    for (float b : beats)
      if (b >= t_start && b <= t_end) local.push_back(b);
    if (local.size() < 8) return 0;
    float dt = (local.back() - local.front()) / (local.size() - 1);
    float bpm = 60.0f / dt;
    return (bpm >= 60 && bpm <= 200) ? bpm : 0;
  }

  /** @brief Find first kick: first position where low_energy rises significantly
   *  and beat density confirms a steady pulse. Returns bar index. */
  static int detect_first_kick_bar(const TrackMeta& m) {
    if (m.low_energy.size() < 8) return 0;
    int n = static_cast<int>(m.low_energy.size());
    // Find first bar where low energy exceeds 0.2 and stays high for 4+ bars
    for (int i = 0; i + 4 <= n; ++i) {
      bool stable = true;
      for (int j = i; j < i + 4; ++j) {
        if (m.low_energy[j] < 0.15f) { stable = false; break; }
        if (!m.beat_density.empty() && j < (int)m.beat_density.size() && m.beat_density[j] < 0.7f) {
          stable = false; break;
        }
      }
      if (stable) return i;
    }
    return 0;
  }

  /** @brief Iterative anchor-based phrase detection.
   *  1. Find first kick as anchor
   *  2. Project 32-beat phrase grid forward
   *  3. Score each boundary with novelty
   *  4. Confirmed boundaries become new anchors
   *  5. Refine BPM between anchors */
  static std::vector<float> iterate_anchors(const TrackMeta& m, const std::vector<float>& beats,
                                             const std::vector<float>& novelty) {
    if (m.bpm <= 0 || m.energy.empty()) return {};

    float bar_sec = m.bar_sec();
    int n = static_cast<int>(m.energy.size());
    int first_kick_bar = detect_first_kick_bar(m);
    float phrase_bars = 8.0f;

    // Start with first kick as anchor
    std::vector<float> anchors;  // positions in seconds
    float anchor_sec = m.first_beat + first_kick_bar * bar_sec;
    anchors.push_back(anchor_sec);

    // Project forward in phrase steps, validate with novelty
    float novelty_threshold = 0;
    // Compute mean novelty to set adaptive threshold
    if (!novelty.empty()) {
      float sum = 0;
      for (float v : novelty) sum += v;
      novelty_threshold = (sum / novelty.size()) * 1.2f;  // 20% above mean
    }

    for (float t = anchor_sec + phrase_bars * bar_sec; t < m.duration_sec - bar_sec * 4; t += phrase_bars * bar_sec) {
      // Which bar does this correspond to?
      int bar = static_cast<int>((t - m.first_beat) / bar_sec);
      if (bar < 0 || bar >= n) continue;

      // Check novelty in a ±1 bar window around projected position
      float best_nov = 0;
      int best_bar = bar;
      for (int off = -1; off <= 1; ++off) {
        int b = bar + off;
        if (b >= 0 && b < (int)novelty.size() && novelty[b] > best_nov) {
          best_nov = novelty[b];
          best_bar = b;
        }
      }

      // Accept if novelty is above threshold, or if it's at the exact projected position
      if (best_nov >= novelty_threshold || best_bar == bar) {
        anchors.push_back(m.first_beat + best_bar * bar_sec);
      }
    }

    // Refine: if we have multiple anchors, recompute local BPM between them
    // and adjust positions for consistency
    if (anchors.size() >= 3 && !beats.empty()) {
      float refined_bpm = local_bpm(beats, anchors.front(), anchors.back());
      if (refined_bpm > 0 && std::abs(refined_bpm - m.bpm) < 3.0f) {
        // Rebuild grid from first anchor with refined BPM
        float ref_bar = 240.0f / refined_bpm;
        float ref_phrase = ref_bar * phrase_bars;
        std::vector<float> refined_anchors;
        for (float t = anchors[0]; t < m.duration_sec - ref_bar * 4; t += ref_phrase)
          refined_anchors.push_back(t);
        return refined_anchors;
      }
    }

    return anchors;
  }

  /** @brief Compute beat density per bar: how many beats land in each bar (0-1) */
  static std::vector<float> compute_beat_density(const std::vector<float>& beats,
                                                  float bpm, float first_beat, float duration) {
    if (beats.empty() || bpm <= 0) return {};
    float bar_sec = 240.0f / bpm;
    int num_bars = static_cast<int>((duration - first_beat) / bar_sec);
    if (num_bars <= 0) return {};

    std::vector<float> density(num_bars, 0);
    for (float b : beats) {
      int bar = static_cast<int>((b - first_beat) / bar_sec);
      if (bar >= 0 && bar < num_bars) density[bar] += 1.0f;
    }
    // Normalize: 4 beats per bar = 1.0
    for (auto& d : density) d = std::min(d / 4.0f, 1.0f);
    return density;
  }

  /** @brief Compute RMS energy per bar, normalized 0–1 */
  static std::vector<float> compute_energy(const AudioBuffer& buf, float bpm, float first_beat) {
    float bar_sec = 240.0f / bpm;  // 4 beats
    int bar_samples = static_cast<int>(bar_sec * buf.sample_rate) * buf.channels;
    if (bar_samples <= 0) return {};

    // Mono mixdown for energy
    std::vector<float> mono(buf.total_frames);
    for (size_t i = 0; i < buf.total_frames; ++i) {
      float sum = 0;
      for (int c = 0; c < buf.channels; ++c)
        sum += buf.samples[i * buf.channels + c];
      mono[i] = sum / buf.channels;
    }

    int start_frame = static_cast<int>(first_beat * buf.sample_rate);
    int mono_bar = static_cast<int>(bar_sec * buf.sample_rate);
    std::vector<float> energy;

    for (int pos = start_frame; pos + mono_bar <= static_cast<int>(mono.size()); pos += mono_bar) {
      float rms = 0;
      for (int i = 0; i < mono_bar; ++i)
        rms += mono[pos + i] * mono[pos + i];
      rms = std::sqrt(rms / mono_bar);
      energy.push_back(rms);
    }

    // Normalize to 0–1
    float max_e = *std::max_element(energy.begin(), energy.end());
    if (max_e > 0)
      for (auto& e : energy) e /= max_e;

    return energy;
  }

  /** @brief Compute per-band energy (low/mid/high) per bar using FFT */
  static void compute_band_energy(const AudioBuffer& buf, TrackMeta& m) {
    if (buf.samples.empty() || m.bpm <= 0) return;
    int sr = buf.sample_rate;
    float bar_sec = m.bar_sec();
    int bar_samples = static_cast<int>(bar_sec * sr);
    int start_sample = static_cast<int>(m.first_beat * sr);

    // Mono mixdown
    std::vector<float> mono(buf.total_frames);
    for (size_t i = 0; i < buf.total_frames; ++i) {
      float sum = 0;
      for (int c = 0; c < buf.channels; ++c)
        sum += buf.samples[i * buf.channels + c];
      mono[i] = sum / buf.channels;
    }

    // FFT size: power of 2 that fits in a bar (or 2048, whichever is smaller)
    int fft_size = 2048;
    while (fft_size > bar_samples && fft_size > 256) fft_size >>= 1;
    int half = fft_size / 2;
    float bin_hz = static_cast<float>(sr) / fft_size;

    // Band boundaries in bins
    int bin_lo_end = std::min(static_cast<int>(200.0f / bin_hz), half);   // 200Hz
    int bin_mid_end = std::min(static_cast<int>(4000.0f / bin_hz), half); // 4kHz

    m.low_energy.clear();
    m.mid_energy.clear();
    m.high_energy.clear();

    std::vector<float> re(fft_size), im(fft_size);

    for (int pos = start_sample; pos + fft_size <= static_cast<int>(mono.size()); pos += bar_samples) {
      // Hann window + FFT
      for (int i = 0; i < fft_size; ++i) {
        float w = 0.5f - 0.5f * std::cos(2.0f * 3.14159265f * i / (fft_size - 1));
        re[i] = mono[pos + i] * w;
        im[i] = 0;
      }
      fft(re, im);

      // Sum energy per band
      float e_low = 0, e_mid = 0, e_high = 0;
      for (int i = 1; i < bin_lo_end; ++i)
        e_low += re[i] * re[i] + im[i] * im[i];
      for (int i = bin_lo_end; i < bin_mid_end; ++i)
        e_mid += re[i] * re[i] + im[i] * im[i];
      for (int i = bin_mid_end; i < half; ++i)
        e_high += re[i] * re[i] + im[i] * im[i];

      m.low_energy.push_back(std::sqrt(e_low / std::max(1, bin_lo_end)));
      m.mid_energy.push_back(std::sqrt(e_mid / std::max(1, bin_mid_end - bin_lo_end)));
      m.high_energy.push_back(std::sqrt(e_high / std::max(1, half - bin_mid_end)));
    }

    // Normalize each band independently to 0–1
    auto normalize = [](std::vector<float>& v) {
      if (v.empty()) return;
      float mx = *std::max_element(v.begin(), v.end());
      if (mx > 0) for (auto& x : v) x /= mx;
    };
    normalize(m.low_energy);
    normalize(m.mid_energy);
    normalize(m.high_energy);
  }

  /** @brief Anchor first_beat on the kick drum using low-frequency onset detection.
   *  aubio detects beats on any transient (hi-hat, snare, bass). This corrects
   *  first_beat by finding the nearest kick onset, giving tight bass drum sync. */
  static void anchor_first_beat(TrackMeta& m, const AudioBuffer& buf) {
    if (m.bpm <= 0 || buf.samples.empty() || buf.sample_rate <= 0) return;
    float beat_sec = 60.0f / m.bpm;

    // Low-pass filter the audio to isolate kick (< 150 Hz)
    // Then find onset times by detecting transients in the filtered signal
    int sr = buf.sample_rate;
    int ch = buf.channels;
    float cutoff = 150.0f;
    float rc = 1.0f / (2.0f * 3.14159f * cutoff);
    float dt = 1.0f / sr;
    float alpha = dt / (rc + dt);

    // Only analyze first 10 seconds (enough to find kick pattern)
    size_t analyze_frames = std::min<size_t>(buf.total_frames, sr * 10);

    // Low-pass and compute envelope
    float lp = 0;
    std::vector<float> kick_env(analyze_frames, 0);
    for (size_t i = 0; i < analyze_frames; ++i) {
      float s = 0;
      for (int c = 0; c < ch; ++c) s += buf.samples[i * ch + c];
      s /= ch;
      lp += alpha * (s - lp);
      kick_env[i] = std::abs(lp);
    }

    // Smooth envelope (window = ~5ms)
    int smooth_w = sr / 200;
    for (size_t i = smooth_w; i < kick_env.size(); ++i) {
      float sum = 0;
      for (int j = 0; j < smooth_w; ++j) sum += kick_env[i - j];
      kick_env[i] = sum / smooth_w;
    }

    // Find kick onsets: local peaks in envelope that exceed threshold
    float max_env = *std::max_element(kick_env.begin(), kick_env.end());
    float threshold = max_env * 0.3f;
    int min_gap = static_cast<int>(beat_sec * 0.7f * sr);  // min gap between kicks

    std::vector<float> kick_times;
    size_t last_kick = 0;
    for (size_t i = 1; i < kick_env.size() - 1; ++i) {
      if (kick_env[i] > threshold && kick_env[i] > kick_env[i-1] && kick_env[i] >= kick_env[i+1]) {
        if (i - last_kick > (size_t)min_gap) {
          kick_times.push_back(static_cast<float>(i) / sr);
          last_kick = i;
        }
      }
    }

    if (kick_times.size() < 4) return;

    // Find the offset between our current first_beat grid and the detected kicks
    // For each kick, compute its phase relative to the beat grid
    float phase_sum_sin = 0, phase_sum_cos = 0;
    for (float kt : kick_times) {
      float phase = std::fmod(kt - m.first_beat, beat_sec);
      if (phase < 0) phase += beat_sec;
      // Convert to angle for circular mean
      float angle = phase / beat_sec * 2.0f * 3.14159f;
      phase_sum_sin += std::sin(angle);
      phase_sum_cos += std::cos(angle);
    }

    // Circular mean gives average phase offset
    float mean_angle = std::atan2(phase_sum_sin, phase_sum_cos);
    if (mean_angle < 0) mean_angle += 2.0f * 3.14159f;
    float offset = mean_angle / (2.0f * 3.14159f) * beat_sec;

    // Only correct if the offset is small (< half a beat) — otherwise grid is totally wrong
    if (offset > beat_sec * 0.5f) offset -= beat_sec;
    if (std::abs(offset) > beat_sec * 0.4f) return;  // too large, don't correct

    m.first_beat += offset;
    if (m.first_beat < 0) m.first_beat += beat_sec;
  }

  /** @brief Median of a window (sorts in place, returns middle element). */
  static float window_median(std::vector<float>& window) {
    if (window.empty()) return 0.0f;
    std::sort(window.begin(), window.end());
    return window[window.size() / 2];
  }

  /** @brief Detect kick onsets via HPSS (Harmonic/Percussive Source Separation).
   *
   *  In a raw mix the bassline shares the kick's 40-150Hz band, so plain
   *  bandpass energy can't tell "kick + bass" from "bass only". HPSS separates
   *  steady tonal content (harmonic = horizontal lines in the spectrogram, i.e.
   *  the bassline) from broadband transients (percussive = vertical lines, i.e.
   *  the kick), so we measure ONLY the kick transient energy.
   *
   *  1. Mono mixdown.
   *  2. STFT (fft_size=2048, hop=512, Hann window). Only low bins (~0-600Hz)
   *     are stored to keep median filtering cheap.
   *  3. Harmonic estimate = horizontal (time) median per bin, window 17 frames.
   *     Percussive estimate = vertical (frequency) median per frame, window 17 bins.
   *  4. Wiener-style soft mask P^2/(P^2+H^2) applied to original magnitude.
   *  5. Per frame, sum masked (percussive) magnitude in the 20-150Hz kick range
   *     → a percussive-low energy envelope over time.
   *  6. Map envelope to eighth-note slots (peak within each slot window).
   *  7. Otsu's method picks the kick/no-kick threshold automatically.
   *  8. Populate m.kick_pattern (1/0 per eighth note). */
  static void detect_kick_pattern(TrackMeta& m, const AudioBuffer& buf) {
    if (m.bpm <= 0 || buf.samples.empty() || buf.sample_rate <= 0) return;

    int sr = buf.sample_rate;
    int ch = std::max(1, buf.channels);
    float eighth_sec = 60.0f / m.bpm / 2.0f;
    int total_eighths = static_cast<int>((m.duration_sec - m.first_beat) / eighth_sec);
    if (total_eighths <= 0 || eighth_sec <= 0) return;

    size_t n_frames = buf.total_frames;

    // ── 1. Mono mixdown ──
    std::vector<float> mono(n_frames);
    for (size_t i = 0; i < n_frames; ++i) {
      float s = 0;
      for (int c = 0; c < ch; ++c) s += buf.samples[i * ch + c];
      mono[i] = s / ch;
    }

    // ── 2. STFT (only low bins stored) ──
    const int fft_size = 2048;
    const int hop = 512;
    if ((int)n_frames < fft_size) { m.kick_pattern.assign(total_eighths, 0); return; }

    int num_frames = static_cast<int>((n_frames - fft_size) / hop) + 1;
    if (num_frames < 4) { m.kick_pattern.assign(total_eighths, 0); return; }

    float bin_hz = static_cast<float>(sr) / fft_size;
    // Store only low bins (~600Hz) for the kick's HPSS median filtering — keeping
    // this small is what makes the 2D median cheap. The snare/bass/melody bands are
    // summed directly from the full spectrum during the STFT (no per-bin median).
    int store_bins = std::min(fft_size / 2, static_cast<int>(600.0f / bin_hz) + 1);
    int lo_bin = std::max(1, static_cast<int>(20.0f / bin_hz));
    int hi_bin = std::min(store_bins - 1, static_cast<int>(150.0f / bin_hz) + 1);
    if (hi_bin < lo_bin) { m.kick_pattern.assign(total_eighths, 0); return; }

    int half_bins = fft_size / 2;
    auto hz_bin = [&](float hz) { return std::min(half_bins - 1, std::max(1, (int)(hz / bin_hz))); };
    // Snare "crack" noise: 1500-4500Hz, well above the kick. Bass: 40-250Hz
    // (sustained tone, separated from the kick by a temporal median). Lead melody:
    // 300-2500Hz sustained tonal content.
    int snare_lo_bin = hz_bin(1500.0f), snare_hi_bin = hz_bin(4500.0f);
    int bass_lo_bin = hz_bin(40.0f), bass_hi_bin = hz_bin(250.0f);
    int mel_lo_bin = hz_bin(300.0f), mel_hi_bin = hz_bin(2500.0f);
    // Hi-hats / shakers: bright broadband transients, 6-14kHz.
    int hat_lo_bin = hz_bin(6000.0f), hat_hi_bin = hz_bin(14000.0f);

    // Hann window
    std::vector<float> hann(fft_size);
    for (int i = 0; i < fft_size; ++i)
      hann[i] = 0.5f * (1.0f - std::cos(2.0f * 3.14159265f * i / (fft_size - 1)));

    // spectrogram[frame][bin] = magnitude (low bins only, for kick HPSS)
    std::vector<std::vector<float>> spec(num_frames, std::vector<float>(store_bins, 0.0f));
    // Per-frame band energy sums (computed from the full spectrum on the fly)
    std::vector<float> snare_sum(num_frames, 0.0f);
    std::vector<float> bass_sum(num_frames, 0.0f);
    std::vector<float> mel_sum(num_frames, 0.0f);
    std::vector<float> hat_sum(num_frames, 0.0f);

    std::vector<float> re(fft_size), im(fft_size);
    for (int t = 0; t < num_frames; ++t) {
      size_t base = static_cast<size_t>(t) * hop;
      for (int i = 0; i < fft_size; ++i) {
        re[i] = mono[base + i] * hann[i];
        im[i] = 0.0f;
      }
      fft(re, im);
      for (int b = 0; b < store_bins; ++b)
        spec[t][b] = std::sqrt(re[b] * re[b] + im[b] * im[b]);
      // Band sums from the full spectrum
      float sn = 0, bs = 0, ml = 0, ht = 0;
      for (int b = snare_lo_bin; b <= snare_hi_bin; ++b) sn += std::sqrt(re[b] * re[b] + im[b] * im[b]);
      for (int b = bass_lo_bin; b <= bass_hi_bin; ++b) bs += std::sqrt(re[b] * re[b] + im[b] * im[b]);
      for (int b = mel_lo_bin; b <= mel_hi_bin; ++b) ml += std::sqrt(re[b] * re[b] + im[b] * im[b]);
      for (int b = hat_lo_bin; b <= hat_hi_bin && b < half_bins; ++b) ht += std::sqrt(re[b] * re[b] + im[b] * im[b]);
      snare_sum[t] = sn;
      bass_sum[t] = bs;
      mel_sum[t] = ml;
      hat_sum[t] = ht;
    }

    // ── 3+4+5. HPSS median filtering, soft mask, percussive-low envelope (KICK) ──
    const int h_win = 17;        // horizontal (time) median window  → harmonic
    const int p_win = 17;        // vertical (frequency) median window → percussive
    const int h_half = h_win / 2;
    const int p_half = p_win / 2;

    std::vector<float> envelope(num_frames, 0.0f);
    std::vector<float> wbuf;
    wbuf.reserve(std::max(h_win, p_win));

    // Percussive-masked magnitude for one bin at frame t (kick band only).
    auto percussive_mag = [&](int t, int b) -> float {
      wbuf.clear();
      for (int dt = -h_half; dt <= h_half; ++dt) {
        int tt = t + dt;
        if (tt < 0 || tt >= num_frames) continue;
        wbuf.push_back(spec[tt][b]);
      }
      float H = window_median(wbuf);
      wbuf.clear();
      for (int db = -p_half; db <= p_half; ++db) {
        int bb = b + db;
        if (bb < 0 || bb >= store_bins) continue;
        wbuf.push_back(spec[t][bb]);
      }
      float P = window_median(wbuf);
      float denom = P * P + H * H;
      float mask = (denom > 1e-12f) ? (P * P) / denom : 0.0f;
      return mask * spec[t][b];
    };

    for (int t = 0; t < num_frames; ++t) {
      float ksum = 0;
      for (int b = lo_bin; b <= hi_bin; ++b) ksum += percussive_mag(t, b);
      envelope[t] = ksum;
    }

    // Onset flux: positive rise of the kick and snare band envelopes.
    std::vector<float> onset(num_frames, 0.0f);
    std::vector<float> snare_onset_flux(num_frames, 0.0f);
    std::vector<float> hat_onset_flux(num_frames, 0.0f);
    for (int t = 1; t < num_frames; ++t) {
      onset[t] = std::max(0.0f, envelope[t] - envelope[t - 1]);
      snare_onset_flux[t] = std::max(0.0f, snare_sum[t] - snare_sum[t - 1]);
      hat_onset_flux[t] = std::max(0.0f, hat_sum[t] - hat_sum[t - 1]);
    }

    // Sustained level for bass/melody: temporal median over ~1 beat removes the
    // brief kick transient, leaving the continuously-held tonal energy.
    int med_win = std::max(5, (int)((60.0f / m.bpm) * sr / hop));  // ~1 beat in frames
    int med_half = med_win / 2;
    auto sustained = [&](const std::vector<float>& sig) {
      std::vector<float> out(num_frames, 0.0f);
      std::vector<float> w;
      w.reserve(med_win);
      for (int t = 0; t < num_frames; ++t) {
        w.clear();
        for (int dt = -med_half; dt <= med_half; ++dt) {
          int tt = t + dt;
          if (tt < 0 || tt >= num_frames) continue;
          w.push_back(sig[tt]);
        }
        out[t] = window_median(w);
      }
      return out;
    };
    std::vector<float> bass_level = sustained(bass_sum);
    std::vector<float> mel_level = sustained(mel_sum);

    // ── 6. Detect at BEAT (quarter-note) resolution ──
    // In 4-on-the-floor the kick is on every beat. A beat window (~234ms at
    // 128 BPM) captures the kick regardless of small grid-alignment errors and
    // avoids the on/off-beat ambiguity of eighth-note slots.
    float beat_sec = 60.0f / m.bpm;
    int total_beats = static_cast<int>((m.duration_sec - m.first_beat) / beat_sec);
    if (total_beats <= 0) { m.kick_pattern.assign(total_eighths, 0); return; }

    std::vector<float> beat_onset(total_beats, 0.0f);
    for (int b = 0; b < total_beats; ++b) {
      float t_start = m.first_beat + b * beat_sec;
      float t_end = t_start + beat_sec;
      int f_start = std::max(0, static_cast<int>(t_start * sr / hop));
      int f_end = std::min(num_frames - 1, static_cast<int>(t_end * sr / hop));
      float peak = 0;
      for (int f = f_start; f <= f_end; ++f) peak = std::max(peak, onset[f]);
      beat_onset[b] = peak;
    }

    // ── 7. Adaptive local threshold ──
    // A single global Otsu threshold misses softer intro/outro kicks because the
    // loud drop sections dominate. Instead we threshold each beat against a LOCAL
    // baseline (sliding window), so softer sections are judged on their own terms.
    // A global noise floor (fraction of global Otsu) still rejects true silence.
    float global_otsu = otsu_threshold(beat_onset);
    float global_max = *std::max_element(beat_onset.begin(), beat_onset.end());
    float noise_floor = std::max(global_otsu * 0.25f, global_max * 0.04f);

    const int win = 16;  // local window radius in beats (±4 bars)
    std::vector<uint8_t> beat_kick(total_beats, 0);
    for (int b = 0; b < total_beats; ++b) {
      // Local max over the surrounding window
      int lo = std::max(0, b - win);
      int hi = std::min(total_beats - 1, b + win);
      float local_max = 0;
      for (int j = lo; j <= hi; ++j) local_max = std::max(local_max, beat_onset[j]);

      // Kick if onset is a meaningful fraction of the local energy AND above the
      // global noise floor. 0.30 catches steady kicks while ignoring ghost notes.
      float local_thresh = std::max(local_max * 0.30f, noise_floor);
      beat_kick[b] = (beat_onset[b] >= local_thresh) ? 1 : 0;
    }

    // Morphological closing: fill single-beat gaps (kick doesn't drop for 1 beat
    // mid-section). If both neighbours kick but this beat doesn't, fill it.
    std::vector<uint8_t> closed = beat_kick;
    for (int b = 1; b < total_beats - 1; ++b)
      if (!beat_kick[b] && beat_kick[b - 1] && beat_kick[b + 1]) closed[b] = 1;
    beat_kick = closed;

    // ── 8. Populate kick pattern: expand each kicking beat to its 2 eighth slots ──
    m.kick_pattern.assign(total_eighths, 0);
    for (int b = 0; b < total_beats; ++b) {
      if (!beat_kick[b]) continue;
      int e0 = b * 2;
      if (e0 < total_eighths) m.kick_pattern[e0] = 1;
      if (e0 + 1 < total_eighths) m.kick_pattern[e0 + 1] = 1;
    }

    // ── 9. Snare detection (backbeat, beats 2 & 4) ──
    // Per-beat peak of the snare-band percussive onset flux.
    std::vector<float> beat_snare(total_beats, 0.0f);
    for (int b = 0; b < total_beats; ++b) {
      float t_start = m.first_beat + b * beat_sec;
      float t_end = t_start + beat_sec;
      int f_start = std::max(0, static_cast<int>(t_start * sr / hop));
      int f_end = std::min(num_frames - 1, static_cast<int>(t_end * sr / hop));
      float peak = 0;
      for (int f = f_start; f <= f_end; ++f) peak = std::max(peak, snare_onset_flux[f]);
      beat_snare[b] = peak;
    }

    // Adaptive local threshold, same strategy as the kick.
    float snare_otsu = otsu_threshold(beat_snare);
    float snare_global_max = *std::max_element(beat_snare.begin(), beat_snare.end());
    float snare_floor = std::max(snare_otsu * 0.40f, snare_global_max * 0.08f);

    std::vector<uint8_t> beat_snare_hit(total_beats, 0);
    for (int b = 0; b < total_beats; ++b) {
      int lo = std::max(0, b - win);
      int hi = std::min(total_beats - 1, b + win);
      float local_max = 0;
      for (int j = lo; j <= hi; ++j) local_max = std::max(local_max, beat_snare[j]);
      // Higher fraction (0.45) than kick: snares are sparser, want strong hits only.
      float local_thresh = std::max(local_max * 0.45f, snare_floor);
      beat_snare_hit[b] = (beat_snare[b] >= local_thresh) ? 1 : 0;
    }

    // Populate snare pattern (expand each beat to its 2 eighth slots).
    m.snare_pattern.assign(total_eighths, 0);
    for (int b = 0; b < total_beats; ++b) {
      if (!beat_snare_hit[b]) continue;
      int e0 = b * 2;
      if (e0 < total_eighths) m.snare_pattern[e0] = 1;
      if (e0 + 1 < total_eighths) m.snare_pattern[e0 + 1] = 1;
    }

    // ── 10. Bass & melody presence (sustained, not onsets) ──
    // Average the sustained (median-filtered) band level per beat, then mark a beat
    // as "present" when its level clears an adaptive local threshold. This captures
    // continuously-held basslines and melodic content rather than transients.
    auto detect_presence = [&](const std::vector<float>& level, std::vector<uint8_t>& out_pat,
                               float frac, float floor_frac) {
      std::vector<float> beat_lvl(total_beats, 0.0f);
      for (int b = 0; b < total_beats; ++b) {
        float t_start = m.first_beat + b * beat_sec;
        float t_end = t_start + beat_sec;
        int f_start = std::max(0, static_cast<int>(t_start * sr / hop));
        int f_end = std::min(num_frames - 1, static_cast<int>(t_end * sr / hop));
        float sum = 0; int cnt = 0;
        for (int f = f_start; f <= f_end; ++f) { sum += level[f]; cnt++; }
        beat_lvl[b] = cnt > 0 ? sum / cnt : 0;
      }
      float gmax = *std::max_element(beat_lvl.begin(), beat_lvl.end());
      float floor = gmax * floor_frac;
      out_pat.assign(total_eighths, 0);
      for (int b = 0; b < total_beats; ++b) {
        int lo = std::max(0, b - win);
        int hi = std::min(total_beats - 1, b + win);
        float local_max = 0;
        for (int j = lo; j <= hi; ++j) local_max = std::max(local_max, beat_lvl[j]);
        float thresh = std::max(local_max * frac, floor);
        if (beat_lvl[b] >= thresh) {
          int e0 = b * 2;
          if (e0 < total_eighths) out_pat[e0] = 1;
          if (e0 + 1 < total_eighths) out_pat[e0 + 1] = 1;
        }
      }
    };
    detect_presence(bass_level, m.bass_pattern, 0.50f, 0.15f);
    detect_presence(mel_level, m.melody_pattern, 0.50f, 0.15f);

    // ── 11. Hi-hat detection at EIGHTH-note resolution (hats sit on offbeats) ──
    float eighth_sec2 = beat_sec / 2.0f;
    std::vector<float> eighth_hat(total_eighths, 0.0f);
    for (int e = 0; e < total_eighths; ++e) {
      float t_start = m.first_beat + e * eighth_sec2;
      float t_end = t_start + eighth_sec2;
      int f_start = std::max(0, static_cast<int>(t_start * sr / hop));
      int f_end = std::min(num_frames - 1, static_cast<int>(t_end * sr / hop));
      float peak = 0;
      for (int f = f_start; f <= f_end; ++f) peak = std::max(peak, hat_onset_flux[f]);
      eighth_hat[e] = peak;
    }
    float hat_gmax = eighth_hat.empty() ? 0 : *std::max_element(eighth_hat.begin(), eighth_hat.end());
    float hat_floor = hat_gmax * 0.10f;
    const int hwin = 32;  // local window radius in eighths
    m.hat_pattern.assign(total_eighths, 0);
    for (int e = 0; e < total_eighths; ++e) {
      int lo = std::max(0, e - hwin);
      int hi = std::min(total_eighths - 1, e + hwin);
      float local_max = 0;
      for (int j = lo; j <= hi; ++j) local_max = std::max(local_max, eighth_hat[j]);
      float thresh = std::max(local_max * 0.35f, hat_floor);
      m.hat_pattern[e] = (eighth_hat[e] >= thresh) ? 1 : 0;
    }
  }

  /** @brief Otsu's method: find threshold maximizing between-class variance. */
  static float otsu_threshold(const std::vector<float>& values) {
    if (values.size() < 2) return 0.5f;
    float mn = *std::min_element(values.begin(), values.end());
    float mx = *std::max_element(values.begin(), values.end());
    if (mx - mn < 1e-6f) return mx;

    constexpr int nbins = 256;
    std::vector<int> hist(nbins, 0);
    for (float v : values) {
      int bin = std::min(nbins - 1, static_cast<int>((v - mn) / (mx - mn) * nbins));
      hist[bin]++;
    }

    int total = static_cast<int>(values.size());
    float sum_all = 0;
    for (int i = 0; i < nbins; ++i) sum_all += i * hist[i];

    float best_var = 0;
    int best_t = 0;
    float sum_bg = 0;
    int w_bg = 0;
    for (int t = 0; t < nbins - 1; ++t) {
      w_bg += hist[t];
      if (w_bg == 0) continue;
      int w_fg = total - w_bg;
      if (w_fg == 0) break;
      sum_bg += t * hist[t];
      float mean_bg = sum_bg / w_bg;
      float mean_fg = (sum_all - sum_bg) / w_fg;
      float var = static_cast<float>(w_bg) * w_fg * (mean_bg - mean_fg) * (mean_bg - mean_fg);
      if (var > best_var) { best_var = var; best_t = t; }
    }

    return mn + (best_t + 0.5f) * (mx - mn) / nbins;
  }

  /** @brief Detect cue points using anchor-based iterative phrase detection.
   *  Uses spectral novelty + confirmed anchors for grid alignment. */
  static void detect_cues(TrackMeta& m) {
    if (m.energy.size() < 16) return;
    float bar = m.bar_sec();
    int n = static_cast<int>(m.energy.size());

    // ── Phase 1: Spectral novelty per bar ──
    std::vector<float> novelty(n, 0);
    bool has_bands = !m.low_energy.empty() && (int)m.low_energy.size() >= n
                  && !m.mid_energy.empty() && (int)m.mid_energy.size() >= n
                  && !m.high_energy.empty() && (int)m.high_energy.size() >= n;

    for (int i = 1; i < n; ++i) {
      if (has_bands) {
        float dl = std::max(0.0f, m.low_energy[i] - m.low_energy[i-1]);
        float dm = std::max(0.0f, m.mid_energy[i] - m.mid_energy[i-1]);
        float dh = std::max(0.0f, m.high_energy[i] - m.high_energy[i-1]);
        novelty[i] = dl * 2.0f + dm * 1.0f + dh * 1.5f;
      } else {
        novelty[i] = std::max(0.0f, m.energy[i] - m.energy[i-1]);
      }
    }

    // ── Phase 2: Get beat grid for anchor iteration ──
    auto beats = detect_beat_grid(m.path);

    // ── Phase 3: Anchor-based phrase grid ──
    auto anchors = iterate_anchors(m, beats, novelty);

    // Fallback: if anchors failed, use classic offset search
    std::vector<int> phrase_bars_list;
    if (anchors.size() >= 3) {
      for (float a : anchors) {
        int b = static_cast<int>((a - m.first_beat) / bar + 0.5f);
        if (b >= 0 && b < n) phrase_bars_list.push_back(b);
      }
    } else {
      // Classic: try all 8 offsets
      int phrase_len = 8;
      float best_score = -1;
      int best_offset = 0;
      for (int offset = 0; offset < phrase_len && offset < n; ++offset) {
        float score = 0;
        int count = 0;
        for (int b = offset; b < n; b += phrase_len) { score += novelty[b]; count++; }
        if (count > 0) score /= count;
        if (score > best_score) { best_score = score; best_offset = offset; }
      }
      for (int b = best_offset; b < n; b += phrase_len)
        phrase_bars_list.push_back(b);
    }

    // ── Phase 4: Classify boundaries by energy context ──
    bool have_intro = false, have_outro = false;
    float energy_threshold = 0.15f;

    for (int b : phrase_bars_list) {
      if (b <= 0 || b >= n) continue;
      float e_before = 0, e_after = 0;
      int cnt_b = 0, cnt_a = 0;
      for (int j = std::max(0, b - 8); j < b; ++j) { e_before += m.energy[j]; cnt_b++; }
      for (int j = b; j < std::min(n, b + 8); ++j) { e_after += m.energy[j]; cnt_a++; }
      if (cnt_b > 0) e_before /= cnt_b;
      if (cnt_a > 0) e_after /= cnt_a;

      float delta = e_after - e_before;
      float t = m.first_beat + b * bar;
      if (t < 0 || t > m.duration_sec) continue;

      if (delta > energy_threshold) {
        if (!have_intro && b < n / 3) {
          m.cues.push_back({"intro_end", t});
          have_intro = true;
        } else {
          m.cues.push_back({"drop", t});
        }
      } else if (delta < -energy_threshold) {
        if (b > n * 2 / 3 && !have_outro) {
          m.cues.push_back({"outro_start", t});
          have_outro = true;
        } else {
          m.cues.push_back({"breakdown", t});
        }
      }
    }

    // Fallback intro detection: per-band analysis
    // Many tracks start with full kick but no melody/bass — detect mid_energy rise
    if (!have_intro && has_bands) {
      float band_threshold = 0.12f;
      for (int b : phrase_bars_list) {
        if (b < 8 || b >= n / 3) continue;  // min 8 bars into the track
        float mid_before = 0, mid_after = 0;
        float low_before = 0, low_after = 0;
        int cnt_b = 0, cnt_a = 0;
        for (int j = std::max(0, b - 4); j < b; ++j) {
          mid_before += m.mid_energy[j];
          low_before += m.low_energy[j];
          cnt_b++;
        }
        for (int j = b; j < std::min(n, b + 4); ++j) {
          mid_after += m.mid_energy[j];
          low_after += m.low_energy[j];
          cnt_a++;
        }
        if (cnt_b > 0 && cnt_a > 0) {
          float mid_delta = (mid_after / cnt_a) - (mid_before / cnt_b);
          float low_delta = (low_after / cnt_a) - (low_before / cnt_b);
          if (mid_delta > band_threshold || low_delta > band_threshold) {
            float t = m.first_beat + b * bar;
            m.cues.push_back({"intro_end", t});
            have_intro = true;
            break;
          }
        }
      }
    }

    // Last resort: tracks > 3 min with full-energy intros get 16 bars as intro
    if (!have_intro && m.duration_sec > 180.0f && n > 32) {
      float t = m.first_beat + 16 * bar;
      m.cues.push_back({"intro_end", t});
      have_intro = true;
    }

    if (!have_intro) m.cues.push_back({"intro_end", m.first_beat});
    if (!have_outro) m.cues.push_back({"outro_start", m.first_beat + (n - 8) * bar});

    std::sort(m.cues.begin(), m.cues.end(),
              [](const Cue& a, const Cue& b) { return a.pos < b.pos; });
  }

  /** @brief Find stable, high-beat-density regions suitable for looping */
  static void detect_loops(TrackMeta& m) {
    if (m.energy.size() < 16) return;
    float bar = m.bar_sec();
    int n = static_cast<int>(m.energy.size());
    bool has_bd = m.beat_density.size() >= m.energy.size();

    for (int len : {16, 8}) {
      for (int i = 0; i + len <= n; ++i) {
        // Check beat density: must be high (steady beats, no breakdown)
        float bd_min = 1.0f;
        if (has_bd) {
          for (int j = i; j < i + len && j < static_cast<int>(m.beat_density.size()); ++j)
            bd_min = std::min(bd_min, m.beat_density[j]);
          if (bd_min < 0.5f) continue;  // skip sections with missing beats
        }

        // Check energy: must be reasonably high and stable
        float mean = 0;
        for (int j = i; j < i + len; ++j) mean += m.energy[j];
        mean /= len;
        if (mean < 0.5f) continue;

        float var = 0;
        for (int j = i; j < i + len; ++j)
          var += (m.energy[j] - mean) * (m.energy[j] - mean);
        var /= len;
        if (var > 0.03f) continue;  // not stable enough

        float start = m.snap_to_phrase(m.first_beat + i * bar, 4);
        float end = start + len * bar;
        bool dup = false;
        for (auto& l : m.loops)
          if (std::abs(l.start - start) < 4 * bar) dup = true;
        if (!dup) m.loops.push_back({start, end, len});
        if (m.loops.size() >= 4) return;
      }
    }
  }

  /** @brief Compute mix_in and mix_out from cue points */
  static void compute_mix_points(TrackMeta& m) {
    // mix_in: where the beat becomes stable (intro_end)
    // This is where the NEXT track can start mixing in
    m.mix_in = m.first_beat;
    for (auto& c : m.cues)
      if (c.type == "intro_end") { m.mix_in = c.pos; break; }

    // mix_out: where melody ends (melody_end) or outro_start
    // This is where THIS track becomes safe to mix over
    m.mix_out = m.duration_sec - 32 * m.bar_sec();
    for (auto& c : m.cues) {
      if (c.type == "melody_end") { m.mix_out = c.pos; }
      else if (c.type == "outro_start" && m.mix_out == m.duration_sec - 32 * m.bar_sec()) {
        m.mix_out = c.pos;
      }
    }

    // Clamp
    if (m.mix_out <= m.mix_in + 16 * m.bar_sec())
      m.mix_out = m.duration_sec - 8 * m.bar_sec();
    if (m.mix_in < m.first_beat) m.mix_in = m.first_beat;
  }

  static bool has_junk(const std::string& s) {
    for (auto& j : {"myfreemp3", "my-free-mp3", "mp3vip", "mp3clan", "&amp;", "_"})
      if (s.find(j) != std::string::npos) return true;
    return false;
  }

  static void clean_html(std::string& s) {
    for (;;) {
      auto pos = s.find("&amp;");
      if (pos == std::string::npos) break;
      s.replace(pos, 5, "&");
    }
  }

  static std::string shell_escape(const char* prefix, const std::string& path) {
    std::string escaped;
    for (char c : path) {
      if (c == '\'') escaped += "'\\''";
      else escaped += c;
    }
    return std::string(prefix) + " '" + escaped + "' 2>/dev/null";
  }

  // ── Mood analysis via spectral features ──────────────────────────────────

  /** @brief Simple radix-2 FFT in-place. n must be power of 2. */
  static void fft(std::vector<float>& re, std::vector<float>& im) {
    int n = static_cast<int>(re.size());
    // Bit-reversal permutation
    for (int i = 1, j = 0; i < n; ++i) {
      int bit = n >> 1;
      for (; j & bit; bit >>= 1) j ^= bit;
      j ^= bit;
      if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    // Cooley-Tukey
    for (int len = 2; len <= n; len <<= 1) {
      float ang = -2.0f * 3.14159265f / len;
      float wre = std::cos(ang), wim = std::sin(ang);
      for (int i = 0; i < n; i += len) {
        float cur_re = 1, cur_im = 0;
        for (int j = 0; j < len / 2; ++j) {
          float tre = re[i + j + len / 2] * cur_re - im[i + j + len / 2] * cur_im;
          float tim = re[i + j + len / 2] * cur_im + im[i + j + len / 2] * cur_re;
          re[i + j + len / 2] = re[i + j] - tre;
          im[i + j + len / 2] = im[i + j] - tim;
          re[i + j] += tre;
          im[i + j] += tim;
          float new_re = cur_re * wre - cur_im * wim;
          cur_im = cur_re * wim + cur_im * wre;
          cur_re = new_re;
        }
      }
    }
  }

  /** @brief Compute mood features from decoded audio */
  static void compute_mood(const AudioBuffer& buf, TrackMeta& m) {
    if (buf.samples.empty() || buf.sample_rate <= 0) return;

    // Mono mixdown
    std::vector<float> mono(buf.total_frames);
    for (size_t i = 0; i < buf.total_frames; ++i) {
      float sum = 0;
      for (int c = 0; c < buf.channels; ++c)
        sum += buf.samples[i * buf.channels + c];
      mono[i] = sum / buf.channels;
    }

    int sr = buf.sample_rate;
    int fft_size = 2048;
    int hop = 1024;
    int num_frames = static_cast<int>((mono.size() - fft_size) / hop);
    if (num_frames < 4) return;

    float bin_hz = static_cast<float>(sr) / fft_size;

    // Frequency band bin ranges
    int bin_200 = std::min(static_cast<int>(200.0f / bin_hz), fft_size / 2);
    int bin_800 = std::min(static_cast<int>(800.0f / bin_hz), fft_size / 2);
    int bin_1k = std::min(static_cast<int>(1000.0f / bin_hz), fft_size / 2);
    int bin_4k = std::min(static_cast<int>(4000.0f / bin_hz), fft_size / 2);
    int half = fft_size / 2;

    double sum_centroid = 0, sum_total = 0;
    double sum_warmth = 0, sum_vocal = 0, sum_all = 0;
    int onset_count = 0;
    float prev_flux = 0;
    std::vector<float> prev_mag(half, 0);

    // Sample frames evenly across the track (skip intro/outro)
    int skip_frames = num_frames / 10;  // skip first/last 10%
    int analyze_start = skip_frames;
    int analyze_end = num_frames - skip_frames;
    int step = std::max(1, (analyze_end - analyze_start) / 200);  // ~200 frames max

    int analyzed = 0;
    std::vector<float> re(fft_size), im(fft_size);

    for (int f = analyze_start; f < analyze_end; f += step) {
      size_t offset = static_cast<size_t>(f) * hop;
      if (offset + fft_size > mono.size()) break;

      // Window + FFT
      for (int i = 0; i < fft_size; ++i) {
        float w = 0.5f - 0.5f * std::cos(2.0f * 3.14159265f * i / (fft_size - 1));
        re[i] = mono[offset + i] * w;
        im[i] = 0;
      }
      fft(re, im);

      // Magnitude spectrum
      std::vector<float> mag(half);
      for (int i = 0; i < half; ++i)
        mag[i] = std::sqrt(re[i] * re[i] + im[i] * im[i]);

      // Spectral centroid (brightness)
      double weighted = 0, total = 0;
      for (int i = 1; i < half; ++i) {
        weighted += mag[i] * i;
        total += mag[i];
      }
      if (total > 0) { sum_centroid += weighted / total; sum_total += 1; }

      // Band energies
      double e_warmth = 0, e_vocal = 0, e_all = 0;
      for (int i = bin_200; i < bin_800 && i < half; ++i) e_warmth += mag[i] * mag[i];
      for (int i = bin_1k; i < bin_4k && i < half; ++i) e_vocal += mag[i] * mag[i];
      for (int i = 1; i < half; ++i) e_all += mag[i] * mag[i];
      sum_warmth += e_warmth;
      sum_vocal += e_vocal;
      sum_all += e_all;

      // Spectral flux (for onset/drive detection)
      float flux = 0;
      for (int i = 0; i < half; ++i) {
        float diff = mag[i] - prev_mag[i];
        if (diff > 0) flux += diff;
      }
      // Adaptive threshold: onset = flux significantly above running average
      float threshold = prev_flux * 2.5f + 0.01f;
      if (flux > threshold && analyzed > 2) ++onset_count;
      prev_flux = prev_flux * 0.9f + flux * 0.1f;  // exponential moving average
      prev_mag = mag;
      ++analyzed;
    }

    if (analyzed < 2 || sum_total < 1) return;

    // Normalize features to 0–1
    float avg_centroid = static_cast<float>(sum_centroid / sum_total);
    // Centroid in bins → normalize: typical range 20–400 bins for music at 44.1kHz/2048
    m.brightness = std::clamp(avg_centroid / 300.0f, 0.0f, 1.0f);

    // Warmth: ratio of low-mid energy to total
    m.warmth = (sum_all > 0) ? std::clamp(static_cast<float>(sum_warmth / sum_all) * 4.0f, 0.0f, 1.0f) : 0;

    // Vocal presence: ratio of 1-4kHz to total
    m.vocal_presence = (sum_all > 0) ? std::clamp(static_cast<float>(sum_vocal / sum_all) * 3.0f, 0.0f, 1.0f) : 0;

    // Drive: onset density (onsets per second of analyzed audio)
    float analyzed_sec = static_cast<float>(analyzed) * hop / sr;
    float onsets_per_sec = (analyzed_sec > 0) ? static_cast<float>(onset_count) / analyzed_sec : 0;
    m.drive = std::clamp(onsets_per_sec / 3.0f, 0.0f, 1.0f);  // ~3 onsets/sec = max drive

    // ── Derive valence and intensity from features + key ──

    // Key mode: in EDM minor is the norm, so bias is subtle
    float key_bias = 0;
    auto cam = Camelot::from_key(m.key);
    if (cam.valid()) key_bias = (cam.letter == 'B') ? 0.15f : -0.05f;  // major=uplift, minor=slight dark

    // Valence: brightness pushes up, warmth pushes down, key mode biases
    m.valence = std::clamp(
      (m.brightness - 0.5f) * 1.0f +   // bright = positive
      (0.5f - m.warmth) * 0.6f +        // warm = darker
      key_bias +                          // major/minor
      m.vocal_presence * 0.2f,            // vocals add emotional lift
      -1.0f, 1.0f);

    // Drop impact: biggest energy jump after a low-beat-density section
    // This is the "tension → release" signature of EDM
    float drop_impact = 0;
    if (!m.beat_density.empty() && !m.energy.empty()) {
      size_t n_bd = std::min(m.beat_density.size(), m.energy.size());
      for (size_t i = 4; i < n_bd; ++i) {
        // Look for: low beat density followed by high energy
        float bd_before = 0;
        for (size_t j = (i >= 4 ? i - 4 : 0); j < i; ++j)
          bd_before += m.beat_density[j];
        bd_before /= 4;
        if (bd_before < 0.4f && m.energy[i] > 0.7f) {
          float impact = m.energy[i] - bd_before;
          drop_impact = std::max(drop_impact, impact);
        }
      }
    }

    // Intensity: drive + energy + drop impact
    float avg_energy = 0;
    if (!m.energy.empty()) {
      auto sorted = m.energy;
      std::sort(sorted.begin(), sorted.end());
      avg_energy = sorted[sorted.size() * 3 / 4];  // 75th percentile
    }
    m.intensity = std::clamp(
      (m.drive - 0.5f) * 0.8f +          // onset density
      (avg_energy - 0.5f) * 0.6f +        // overall loudness
      drop_impact * 0.6f +                 // tension→release impact
      (m.brightness - 0.5f) * 0.3f,        // brighter = slightly more intense
      -1.0f, 1.0f);
  }
};

}  // namespace show_master
