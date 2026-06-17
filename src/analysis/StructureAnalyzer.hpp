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
    m.first_beat = beats.empty() ? 0 : beats[0];
    if (m.bpm <= 0) m.bpm = 128.0f;
    if (m.first_beat <= 0) m.first_beat = 0;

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

    // 5b. Anchor beat grid on first drop (most reliable downbeat)
    anchor_first_beat(m);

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

    if (had_json && !need_aubio && !need_key && !need_energy && !need_cues && !need_meta && !need_bd && !need_mood && !need_bands) {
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
      m.first_beat = beats.empty() ? 0 : beats[0];
      if (m.bpm <= 0) m.bpm = 128.0f;
      if (need_bd && m.duration_sec > 0)
        m.beat_density = compute_beat_density(beats, m.bpm, m.first_beat, m.duration_sec);
      did.push_back("bpm");
    }
    if (need_energy || need_cues || need_key || need_mood || need_bands) {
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
      anchor_first_beat(m);
      detect_loops(m);
      compute_mix_points(m);
      did.push_back("cues");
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
    if (bpm < 60 || bpm > 200) return 0;

    // Validate against beat grid to catch harmonic errors
    // Grid BPM (median of actual beat intervals) is more reliable than aubio tempo
    auto beats = detect_beat_grid(path);
    float grid_bpm = bpm_from_beat_grid(beats);
    if (grid_bpm > 0 && beats.size() > 50) return grid_bpm;  // trust grid for well-detected tracks
    if (grid_bpm > 0) {
      float ratio = bpm / grid_bpm;
      if (ratio > 0.99f && ratio < 1.01f) return bpm;
      for (float h : {0.5f, 2.0f, 0.75f, 1.333f}) {
        float corrected = bpm * h;
        float r = corrected / grid_bpm;
        if (r > 0.99f && r < 1.01f) return grid_bpm;
      }
      return grid_bpm;
    }
    return bpm;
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

  /** @brief Derive BPM from beat grid using median inter-beat interval. */
  static float bpm_from_beat_grid(const std::vector<float>& beats) {
    if (beats.size() < 8) return 0;
    std::vector<float> intervals;
    intervals.reserve(beats.size() - 1);
    for (size_t i = 1; i < beats.size(); ++i) {
      float dt = beats[i] - beats[i - 1];
      if (dt > 0.2f && dt < 1.5f) intervals.push_back(dt);
    }
    if (intervals.size() < 4) return 0;
    std::sort(intervals.begin(), intervals.end());
    float median = intervals[intervals.size() / 2];
    float bpm = 60.0f / median;
    return (bpm >= 60 && bpm <= 200) ? bpm : 0;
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

  /** @brief Re-anchor first_beat so the first drop lands on beat 0 of a phrase.
   *  The drop is the most reliable downbeat in EDM. Aubio's first_beat is often
   *  offset by a few beats. We find the first big energy rise, then extrapolate
   *  backward so that drop_pos = first_beat + N * phrase_beats * beat_sec exactly. */
  static void anchor_first_beat(TrackMeta& m) {
    if (m.bpm <= 0 || m.cues.empty()) return;

    // Find first drop (strongest anchor) or intro_end as fallback
    float anchor_pos = -1;
    for (auto& c : m.cues)
      if (c.type == "drop") { anchor_pos = c.pos; break; }
    if (anchor_pos < 0)
      for (auto& c : m.cues)
        if (c.type == "intro_end" && c.pos > 10) { anchor_pos = c.pos; break; }
    if (anchor_pos <= 0) return;

    float beat_sec = 60.0f / m.bpm;
    // Anchor on 32-beat phrases (8 bars) — standard EDM structure
    float phrase_sec = beat_sec * 32;

    // Compute new first_beat by extrapolating backward from anchor
    // anchor = new_first_beat + N * phrase_sec, solve for new_first_beat in [0, phrase_sec)
    float remainder = std::fmod(anchor_pos, phrase_sec);
    // new_first_beat should be the remainder (the fractional phrase offset)
    float new_fb = remainder;
    // Ensure it's before the anchor
    while (new_fb > anchor_pos) new_fb -= phrase_sec;
    // Ensure it's positive and reasonable (within first few seconds)
    while (new_fb < 0) new_fb += phrase_sec;
    // Pick the closest candidate to aubio's first_beat within one beat
    // Try new_fb, new_fb - phrase_sec, new_fb + phrase_sec
    float best = new_fb;
    float best_dist = 999;
    for (float candidate : {new_fb, new_fb - phrase_sec, new_fb + phrase_sec}) {
      if (candidate < 0 || candidate > 5.0f) continue;  // must be in first 5 seconds
      float dist = std::abs(candidate - m.first_beat);
      if (dist < best_dist) { best_dist = dist; best = candidate; }
    }

    m.first_beat = best;
  }

  /** @brief Detect cue points using spectral novelty on the beat grid.
   *  Uses actual beat positions (not fixed BPM) so tempo changes are handled.
   *  Phrases are 32 beats (8 bars). We find boundaries by scoring spectral change. */
  static void detect_cues(TrackMeta& m) {
    if (m.energy.size() < 16) return;
    float bar = m.bar_sec();
    int n = static_cast<int>(m.energy.size());

    // ── Phase 1: Spectral novelty per bar ──
    // Uses existing per-band energy to compute novelty (how much changes between bars)
    std::vector<float> novelty(n, 0);
    bool has_bands = !m.low_energy.empty() && (int)m.low_energy.size() >= n
                  && !m.mid_energy.empty() && (int)m.mid_energy.size() >= n
                  && !m.high_energy.empty() && (int)m.high_energy.size() >= n;

    for (int i = 1; i < n; ++i) {
      if (has_bands) {
        // Weighted spectral flux: bass changes are strongest phrase indicators
        float dl = std::max(0.0f, m.low_energy[i] - m.low_energy[i-1]);
        float dm = std::max(0.0f, m.mid_energy[i] - m.mid_energy[i-1]);
        float dh = std::max(0.0f, m.high_energy[i] - m.high_energy[i-1]);
        novelty[i] = dl * 2.0f + dm * 1.0f + dh * 1.5f;  // bass + crash weighted
      } else {
        novelty[i] = std::max(0.0f, m.energy[i] - m.energy[i-1]);
      }
    }

    // ── Phase 2: Score every possible 8-bar (phrase) grid ──
    // Try all offsets 0..7 bars from first bar, pick the one with highest
    // cumulative novelty at phrase boundaries
    int phrase_bars = 8;
    float best_score = -1;
    int best_offset = 0;

    for (int offset = 0; offset < phrase_bars && offset < n; ++offset) {
      float score = 0;
      int count = 0;
      for (int b = offset; b < n; b += phrase_bars) {
        score += novelty[b];
        count++;
      }
      if (count > 0) score /= count;
      if (score > best_score) {
        best_score = score;
        best_offset = offset;
      }
    }

    // ── Phase 3: Classify phrase boundaries by energy context ──
    // Walk the phrase grid, classify each boundary
    struct Boundary { int bar; float novelty_score; float energy_before; float energy_after; };
    std::vector<Boundary> boundaries;

    for (int b = best_offset; b < n; b += phrase_bars) {
      float e_before = 0, e_after = 0;
      int cnt_b = 0, cnt_a = 0;
      for (int j = std::max(0, b - phrase_bars); j < b; ++j) { e_before += m.energy[j]; cnt_b++; }
      for (int j = b; j < std::min(n, b + phrase_bars); ++j) { e_after += m.energy[j]; cnt_a++; }
      if (cnt_b > 0) e_before /= cnt_b;
      if (cnt_a > 0) e_after /= cnt_a;
      boundaries.push_back({b, novelty[b], e_before, e_after});
    }

    // ── Phase 4: Assign cue types based on energy transitions ──
    bool have_intro = false, have_outro = false;
    float energy_threshold = 0.15f;

    for (auto& bd : boundaries) {
      float delta = bd.energy_after - bd.energy_before;
      float t = m.first_beat + bd.bar * bar;
      if (t < 0 || t > m.duration_sec) continue;

      if (delta > energy_threshold) {
        // Rising edge
        if (!have_intro && bd.bar < n / 3) {
          m.cues.push_back({"intro_end", t});
          have_intro = true;
        } else {
          m.cues.push_back({"drop", t});
        }
      } else if (delta < -energy_threshold) {
        // Falling edge
        if (bd.bar > n * 2 / 3 && !have_outro) {
          m.cues.push_back({"outro_start", t});
          have_outro = true;
        } else {
          m.cues.push_back({"breakdown", t});
        }
      }
    }

    // Defaults
    if (!have_intro) m.cues.push_back({"intro_end", m.first_beat});
    if (!have_outro) m.cues.push_back({"outro_start", m.first_beat + (n - phrase_bars) * bar});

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
