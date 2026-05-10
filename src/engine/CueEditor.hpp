// CueEditor — CDJ-style cue point editor with waveform display
#pragma once

#include "engine/Deck.hpp"
#include "model/TrackMeta.hpp"
#include "model/TrackMetaJson.hpp"

#include "miniaudio.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <sys/ioctl.h>
#include <termios.h>
#include <thread>
#include <unistd.h>

namespace show_master {

class CueEditor {
 public:
  static int run(const std::string& mp3_path) {
    TrackMeta meta;
    if (!TrackMetaJson::read(mp3_path, meta)) meta.path = mp3_path;

    // Clear old numbered cues from previous sessions (start fresh)
    meta.cues.erase(
        std::remove_if(meta.cues.begin(), meta.cues.end(),
                       [](const Cue& c) { return c.type.size() > 3 && c.type.rfind("cue", 0) == 0; }),
        meta.cues.end());

    Deck deck;
    deck.load(mp3_path);
    if (!deck.is_loaded()) { std::cerr << "Failed to load: " << mp3_path << "\n"; return 1; }
    meta.duration_sec = deck.duration_sec();
    meta.sample_rate = deck.sample_rate();
    meta.channels = deck.channels();

    // Audio device
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = deck.channels();
    cfg.sampleRate = deck.sample_rate();
    cfg.periodSizeInFrames = 512;
    cfg.pUserData = &deck;
    cfg.dataCallback = [](ma_device* dev, void* out, const void*, ma_uint32 frames) {
      static_cast<Deck*>(dev->pUserData)->render(static_cast<float*>(out), frames);
    };

    ma_device device;
    if (ma_device_init(nullptr, &cfg, &device) != MA_SUCCESS) {
      std::cerr << "Failed to init audio\n"; return 1;
    }
    ma_device_start(&device);

    // Raw terminal
    termios orig;
    tcgetattr(STDIN_FILENO, &orig);
    termios raw_t = orig;
    raw_t.c_lflag &= ~(ICANON | ECHO);
    raw_t.c_cc[VMIN] = 0;
    raw_t.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw_t);

    // State — start PLAYING
    bool paused = false;
    float pos = meta.first_beat > 0 ? meta.first_beat : 0;
    float nudge = 0.1f;
    constexpr float LOOP_LEN = 0.25f;

    deck.seek_to(pos);
    deck.play();

    std::printf("\033[2J\033[H");
    draw(meta, pos, paused, nudge);

    bool running = true;
    auto last_draw = std::chrono::steady_clock::now();
    while (running) {
      // Read ALL pending keys before drawing
      bool got_key = false;
      char c = 0;
      while (::read(STDIN_FILENO, &c, 1) == 1) {
        got_key = true;
        if (c == 27) {  // escape sequence
          char seq[2] = {};
          ::read(STDIN_FILENO, &seq[0], 1);
          ::read(STDIN_FILENO, &seq[1], 1);
          if (seq[0] == '[') {
            if (seq[1] == 'C') {  // →
              pos = std::min(pos + nudge, deck.duration_sec() - LOOP_LEN);
              if (paused) apply_loop(deck, pos, LOOP_LEN);
              else deck.seek_to(pos);
            } else if (seq[1] == 'D') {  // ←
              pos = std::max(0.0f, pos - nudge);
              if (paused) apply_loop(deck, pos, LOOP_LEN);
              else deck.seek_to(pos);
            } else if (seq[1] == 'A') {  // ↑
              nudge = std::min(nudge * 2.0f, 10.0f);
            } else if (seq[1] == 'B') {  // ↓
              nudge = std::max(nudge / 2.0f, 0.01f);
            }
          }
        }
        else if (c == ' ') {
          paused = !paused;
          if (paused) {
            pos = deck.position_sec();
            apply_loop(deck, pos, LOOP_LEN);
          } else {
            deck.clear_loop();
            deck.seek_to(pos);
            deck.play();
          }
        }
        // ── SET cue points (lowercase) ──
        else if (c == 'c') { add_numbered(meta, "cue", pos); }
        else if (c == 'p') { add_numbered(meta, "phrase", pos); }
        else if (c == 'd') { set_unique(meta, "drop", pos); }
        else if (c == 'i') { set_unique(meta, "intro_end", pos); }
        else if (c == 'o') { set_unique(meta, "outro_start", pos); }
        else if (c == 'l') { set_loop_in(meta, pos); }
        else if (c == 'e') { set_loop_out(meta, pos); }
        else if (c == 't') { meta.first_beat = pos; }
        // ── DELETE (uppercase) ──
        else if (c == 'C') { del_nearest(meta, "cue", pos); }
        else if (c == 'P') { del_nearest(meta, "phrase", pos); }
        else if (c == 'D') { del_type(meta, "drop"); }
        else if (c == 'I') { del_type(meta, "intro_end"); }
        else if (c == 'O') { del_type(meta, "outro_start"); }
        else if (c == 'L') { if (!meta.loops.empty()) meta.loops.pop_back(); }
        else if (c == 'T') { meta.first_beat = 0; }
        // ── JUMP to cue by number 1-9 ──
        else if (c >= '1' && c <= '9') {
          std::string name = "cue" + std::string(1, c);
          for (auto& cu : meta.cues) {
            if (cu.type == name) {
              pos = cu.pos;
              if (paused) apply_loop(deck, pos, LOOP_LEN);
              else deck.seek_to(pos);
              break;
            }
          }
        }
        // ── OTHER ──
        else if (c == 's') { TrackMetaJson::write(meta); }
        else if (c == 'g') {
          pos = meta.first_beat > 0 ? meta.first_beat : 0;
          if (paused) apply_loop(deck, pos, LOOP_LEN);
          else deck.seek_to(pos);
        }
        else if (c == 'q' || c == 3) { running = false; break; }
      }

      if (!running) break;
      if (!paused) pos = deck.position_sec();
      if (!deck.is_playing()) deck.play();

      // Only redraw every 200ms or on keypress
      auto now = std::chrono::steady_clock::now();
      if (got_key || std::chrono::duration_cast<std::chrono::milliseconds>(now - last_draw).count() >= 200) {
        draw(meta, pos, paused, nudge);
        last_draw = now;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    deck.stop();
    ma_device_uninit(&device);
    tcsetattr(STDIN_FILENO, TCSANOW, &orig);
    std::printf("\033[2J\033[H");
    return 0;
  }

 private:
  static int term_width() {
    struct winsize w;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0 && w.ws_col > 0) return w.ws_col;
    return 80;
  }

  static void apply_loop(Deck& deck, float pos, float len) {
    int sr = deck.sample_rate();
    size_t s = static_cast<size_t>(pos * sr);
    size_t e = std::min(static_cast<size_t>((pos + len) * sr), deck.total_frames());
    deck.set_loop(s, e);
    deck.seek_to(pos);
  }

  // ── Cue helpers ──

  static void set_unique(TrackMeta& meta, const std::string& type, float pos) {
    for (auto& c : meta.cues)
      if (c.type == type) { c.pos = pos; return; }
    meta.cues.push_back({type, pos});
    sort_cues(meta);
  }

  static void add_numbered(TrackMeta& meta, const std::string& prefix, float pos) {
    // Find next available number
    int n = 1;
    while (true) {
      std::string name = prefix + std::to_string(n);
      bool exists = false;
      for (auto& c : meta.cues)
        if (c.type == name) { exists = true; break; }
      if (!exists) break;
      ++n;
    }
    meta.cues.push_back({prefix + std::to_string(n), pos});
    sort_cues(meta);
  }

  static void del_type(TrackMeta& meta, const std::string& type) {
    meta.cues.erase(
        std::remove_if(meta.cues.begin(), meta.cues.end(),
                       [&](const Cue& c) { return c.type == type; }),
        meta.cues.end());
  }

  static void del_nearest(TrackMeta& meta, const std::string& prefix, float pos) {
    auto it = meta.cues.end();
    float best = 999999;
    for (auto i = meta.cues.begin(); i != meta.cues.end(); ++i) {
      if (i->type.rfind(prefix, 0) == 0) {
        float d = std::abs(i->pos - pos);
        if (d < best) { best = d; it = i; }
      }
    }
    if (it != meta.cues.end()) meta.cues.erase(it);
  }

  static void set_loop_in(TrackMeta& meta, float pos) {
    if (meta.loops.empty() || meta.loops.back().end > 0)
      meta.loops.push_back({pos, 0, 0});
    else
      meta.loops.back().start = pos;
  }

  static void set_loop_out(TrackMeta& meta, float pos) {
    if (meta.loops.empty() || meta.loops.back().start <= 0)
      meta.loops.push_back({0, pos, 0});
    else {
      auto& l = meta.loops.back();
      l.end = pos;
      if (meta.bpm > 0) {
        float bar_sec = 240.0f / meta.bpm;
        l.bars = std::max(1, static_cast<int>(std::round((l.end - l.start) / bar_sec)));
      }
    }
  }

  static void sort_cues(TrackMeta& meta) {
    std::sort(meta.cues.begin(), meta.cues.end(),
              [](const Cue& a, const Cue& b) { return a.pos < b.pos; });
  }

  // ── Display ──

  static void draw(const TrackMeta& meta, float pos, bool paused, float nudge) {
    int W = term_width() - 2;
    if (W < 20) W = 20;
    float dur = meta.duration_sec > 0 ? meta.duration_sec : 1;
    int cursor = std::clamp(static_cast<int>((pos / dur) * W), 0, W - 1);

    std::printf("\033[1;1H");  // top-left

    // ── Row 1: title + BPM + state + counter ──
    auto slash = meta.path.rfind('/');
    auto name = slash != std::string::npos ? meta.path.substr(slash + 1) : meta.path;
    if (name.size() > 40) name = name.substr(0, 40);
    std::string counter = beat_counter(meta, pos);
    std::printf("\033[K \033[1m%s\033[0m  %.1f BPM  %s  %s  %s  step:%.2fs\n",
                name.c_str(), meta.bpm,
                paused ? "\033[33m⏸\033[0m" : "\033[32m▶\033[0m",
                fmt(pos).c_str(), counter.c_str(), nudge);

    // ── Row 2: help ──
    std::printf("\033[K \033[2mc=cue p=phrase d=drop i=intro o=outro l/e=loop t=grid | UPPER=del | 1-9=jump | s=save q=quit\033[0m\n");

    // ── Row 3: structure markers (intro_end, drop, outro_start, first_beat) ──
    std::string row_struct(W, ' ');
    if (meta.first_beat > 0) {
      int p = std::clamp(static_cast<int>((meta.first_beat / dur) * W), 0, W - 1);
      row_struct[p] = 'T';
    }
    for (auto& c : meta.cues) {
      int p = std::clamp(static_cast<int>((c.pos / dur) * W), 0, W - 1);
      if (c.type == "intro_end") row_struct[p] = 'I';
      else if (c.type == "drop") row_struct[p] = 'D';
      else if (c.type == "outro_start") row_struct[p] = 'O';
      else if (c.type == "breakdown") row_struct[p] = 'B';
    }
    std::printf("\033[K \033[35m%s\033[0m\n", row_struct.c_str());

    // ── Row 4: cue markers (cue1, cue2, ...) ──
    std::string row_cues(W, ' ');
    for (auto& c : meta.cues) {
      if (c.type.rfind("cue", 0) == 0 && c.type.size() <= 5) {
        int p = std::clamp(static_cast<int>((c.pos / dur) * W), 0, W - 1);
        row_cues[p] = c.type.back();  // show the number
      }
    }
    std::printf("\033[K \033[36m%s\033[0m\n", row_cues.c_str());

    // ── Row 5: phrase markers ──
    std::string row_phrase(W, ' ');
    for (auto& c : meta.cues) {
      if (c.type.rfind("phrase", 0) == 0) {
        int p = std::clamp(static_cast<int>((c.pos / dur) * W), 0, W - 1);
        row_phrase[p] = '|';
      }
    }
    for (auto& l : meta.loops) {
      if (l.start > 0) {
        int p = std::clamp(static_cast<int>((l.start / dur) * W), 0, W - 1);
        row_phrase[p] = '[';
      }
      if (l.end > 0) {
        int p = std::clamp(static_cast<int>((l.end / dur) * W), 0, W - 1);
        row_phrase[p] = ']';
      }
    }
    std::printf("\033[K \033[33m%s\033[0m\n", row_phrase.c_str());

    // ── Rows 6-10: waveform (5 rows) ──
    constexpr int ROWS = 5;
    std::vector<float> col_energy(W, 0.3f);
    if (!meta.energy.empty()) {
      for (int x = 0; x < W; ++x) {
        float t = (static_cast<float>(x) / W) * meta.energy.size();
        int idx = std::clamp(static_cast<int>(t), 0, static_cast<int>(meta.energy.size()) - 1);
        col_energy[x] = meta.energy[idx];
      }
    }

    for (int row = ROWS - 1; row >= 0; --row) {
      std::printf("\033[K ");
      float row_lo = static_cast<float>(row) / ROWS;
      float row_hi = static_cast<float>(row + 1) / ROWS;
      for (int x = 0; x < W; ++x) {
        float e = col_energy[x];
        bool is_cursor = (x == cursor);
        if (is_cursor) std::printf("\033[7m");
        if (e >= row_hi) std::printf("█");
        else if (e > row_lo) {
          static const char* bl[] = {" ","▁","▂","▃","▄","▅","▆","▇","█"};
          int bi = std::clamp(static_cast<int>(((e - row_lo) / (row_hi - row_lo)) * 8), 0, 8);
          std::printf("%s", bl[bi]);
        } else std::printf(" ");
        if (is_cursor) std::printf("\033[0m");
      }
      std::printf("\n");
    }

    // ── Row 11: time ruler ──
    std::printf("\033[K %s", fmt(0).c_str());
    int mid = W / 2 - 3;
    int end = W - 7;
    std::printf("%*s%s%*s%s\n", mid - 6, "", fmt(dur / 2).c_str(), end - mid - 5, "", fmt(dur).c_str());

    // ── Row 12: cue list ──
    std::printf("\033[K \033[2m");
    for (auto& c : meta.cues) {
      if (c.type.rfind("cue", 0) == 0 || c.type == "drop" || c.type == "intro_end" || c.type == "outro_start")
        std::printf("%s=%s ", c.type.c_str(), fmt(c.pos).c_str());
    }
    std::printf("\033[0m\n");

    std::fflush(stdout);
  }

  static std::string beat_counter(const TrackMeta& meta, float pos) {
    if (meta.bpm <= 0 || meta.first_beat < 0) return "";
    float bs = meta.beat_sec();
    float beats_from_first = (pos - meta.first_beat) / bs;
    int beat = (static_cast<int>(std::floor(beats_from_first)) % 32 + 32) % 32;

    std::string out;
    for (int g = 0; g < 4; ++g) {
      if (g > 0) out += ' ';
      for (int b = 0; b < 8; ++b) {
        int idx = g * 8 + b;
        char tmp[32];
        if (idx == beat)
          std::snprintf(tmp, sizeof(tmp), "\033[1;37;42m%d\033[0m", b + 1);
        else
          std::snprintf(tmp, sizeof(tmp), "\033[2m%d\033[0m", b + 1);
        out += tmp;
      }
    }
    return out;
  }

  static std::string fmt(float sec) {
    int m = static_cast<int>(sec) / 60;
    float s = sec - m * 60;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d:%05.2f", m, s);
    return buf;
  }
};

}  // namespace show_master
