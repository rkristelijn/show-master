// Show-Master — Autonomous DJ System
// Usage: show-master scan [dir]         — analyze all mp3s, write .json sidecars
//        show-master rescan [file]      — force full re-analysis, backup old .json
//        show-master list [dir]         — show library table
//        show-master dupes [dir]        — find duplicates
//        show-master play [dir] [--bpm N] — mix with plan
//        show-master [dir] [--bpm N]    — auto scan + play
#include <fcntl.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <chrono>
#include <cmath>
#include <csignal>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "analysis/StructureAnalyzer.hpp"
#include "engine/CueEditor.hpp"
#include "engine/MiniAudioEngine.hpp"
#include "mix/MixPlanner.hpp"
#include "model/TrackMetaJson.hpp"
#include "scanner/DirectoryScanner.hpp"
#include "server/EventServer.hpp"

static volatile bool running = true;
static void signal_handler(int) { running = false; }

static std::string fmt_time(float sec) {
  int m = static_cast<int>(sec) / 60;
  float s = sec - m * 60;
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%d:%06.3f", m, s);
  return buf;
}

static std::vector<show_master::TrackMeta> load_library(const std::string& dir) {
  auto raw = show_master::DirectoryScanner::find_files(dir);
  std::vector<show_master::TrackMeta> tracks;
  for (auto& t : raw) {
    show_master::TrackMeta m;
    if (show_master::TrackMetaJson::read(t.path, m)) tracks.push_back(m);
  }
  return tracks;
}

// ── rescan ─────────────────────────────────────────────────────────────────────

static int cmd_rescan(const std::string& path) {
  // Find the mp3 file matching the query (substring match)
  auto parent = path.substr(0, path.rfind('/'));
  if (parent.empty()) parent = ".";
  auto tracks = show_master::DirectoryScanner::find_files(parent);

  std::string mp3_path;
  for (auto& t : tracks) {
    if (t.path == path || t.path.find(path) != std::string::npos) {
      mp3_path = t.path;
      break;
    }
  }
  if (mp3_path.empty()) {
    // Try substring match on filename
    for (auto& t : tracks) {
      auto slash = t.path.rfind('/');
      auto name = (slash != std::string::npos) ? t.path.substr(slash + 1) : t.path;
      if (name.find(path) != std::string::npos || path.find(name) != std::string::npos) {
        mp3_path = t.path;
        break;
      }
    }
  }
  if (mp3_path.empty()) {
    std::cerr << "Track not found: " << path << "\n";
    return 1;
  }

  std::string json_path = mp3_path + ".json";
  std::string bak_path = json_path + ".bak";

  // Backup existing JSON
  if (std::rename(json_path.c_str(), bak_path.c_str()) == 0)
    std::cout << "Backed up → " << bak_path << "\n";

  // Full re-analysis
  std::cout << "Analyzing: " << mp3_path << "\n";
  auto t0 = std::chrono::steady_clock::now();
  auto meta = show_master::StructureAnalyzer::analyze(mp3_path);
  show_master::TrackMetaJson::write(meta);
  auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();

  std::cout << "✓ " << meta.bpm << " BPM " << meta.key
            << " | cues: " << meta.cues.size()
            << " | " << ms << "ms\n";
  return 0;
}

// ── scan ──────────────────────────────────────────────────────────────────────

static int cmd_scan(const std::string& dir) {
  std::cout << "--- Show-Master Scan ---" << std::endl;
  auto tracks = show_master::DirectoryScanner::find_files(dir);
  if (tracks.empty()) {
    std::cerr << "No mp3 files found in " << dir << "\n";
    return 1;
  }
  std::cout << "Found " << tracks.size() << " tracks in " << dir << "\n" << std::endl;

  auto t_total = std::chrono::steady_clock::now();
  for (size_t i = 0; i < tracks.size(); ++i) {
    std::cout << "  [" << i + 1 << "/" << tracks.size() << "] " << tracks[i].title << " " << std::flush;
    auto t0 = std::chrono::steady_clock::now();
    std::string work;
    auto meta = show_master::StructureAnalyzer::analyze_incremental(tracks[i].path, work);
    if (work != "up to date") show_master::TrackMetaJson::write(meta);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    std::cout << std::fixed << std::setprecision(1) << meta.bpm << " BPM " << meta.key << " V:" << std::setprecision(2) << meta.valence
              << " I:" << meta.intensity << " | " << work << " (" << ms << "ms)" << std::endl;
  }
  auto total = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_total).count();
  std::cout << "\n✓ " << tracks.size() << " tracks in " << total / 1000.0 << "s" << std::endl;
  return 0;
}

// ── list ──────────────────────────────────────────────────────────────────────

static int cmd_list(const std::string& dir) {
  auto tracks = load_library(dir);
  if (tracks.empty()) {
    std::cerr << "No analysis found. Run: show-master scan\n";
    return 1;
  }

  int wa = 25, wt = 35, wr = 22, wg = 16;
  auto pad = [](const std::string& s, int w) { return s.size() >= size_t(w) ? s.substr(0, w) : s + std::string(w - s.size(), ' '); };

  std::cout << pad("#", 3) << "  " << pad("Artist", wa) << "  " << pad("Title", wt) << "  " << pad("Mix", wr) << "  " << pad("Genre", wg)
            << "  "
            << "  BPM  Key  Dur      Mix-in    Mix-out" << std::endl;
  std::cout << std::string(wa + wt + wr + wg + 70, '-') << std::endl;

  for (size_t i = 0; i < tracks.size(); ++i) {
    auto& m = tracks[i];
    char bpm[8];
    std::snprintf(bpm, sizeof(bpm), "%5.1f", m.bpm);
    std::cout << pad(std::to_string(i + 1), 3) << "  " << pad(m.artist, wa) << "  " << pad(m.title, wt) << "  " << pad(m.remix, wr) << "  "
              << pad(m.genre, wg) << "  " << bpm << "  " << pad(m.key, 3) << "  " << fmt_time(m.duration_sec) << "  " << fmt_time(m.mix_in)
              << "  " << fmt_time(m.mix_out) << std::endl;
  }
  std::cout << "\n" << tracks.size() << " tracks" << std::endl;
  return 0;
}

// ── dupes ─────────────────────────────────────────────────────────────────────

static int cmd_dupes(const std::string& dir) {
  auto tracks = load_library(dir);
  if (tracks.empty()) {
    std::cerr << "No analysis found. Run: show-master scan\n";
    return 1;
  }

  auto norm = [](const std::string& s) {
    std::string r;
    for (char c : s) {
      if (c >= 'A' && c <= 'Z')
        r += c + 32;
      else if (c != ' ' && c != '-' && c != '_' && c != '\'')
        r += c;
    }
    return r;
  };

  std::map<std::string, std::vector<size_t>> groups;
  for (size_t i = 0; i < tracks.size(); ++i) groups[norm(tracks[i].artist) + "|" + norm(tracks[i].title)].push_back(i);

  int dupes = 0;
  for (auto& [key, idx] : groups) {
    if (idx.size() < 2) continue;
    std::set<std::string> mixes;
    for (auto i : idx) mixes.insert(norm(tracks[i].remix));
    if (mixes.size() == idx.size()) continue;

    ++dupes;
    std::cout << "  " << tracks[idx[0]].artist << " - " << tracks[idx[0]].title << "\n";
    for (auto i : idx) {
      auto slash = tracks[i].path.rfind('/');
      std::cout << "    " << (tracks[i].remix.empty() ? "(no mix)" : tracks[i].remix) << "  "
                << (slash != std::string::npos ? tracks[i].path.substr(slash + 1) : tracks[i].path) << "\n";
    }
    std::cout << std::endl;
  }
  std::cout << (dupes ? std::to_string(dupes) + " duplicate(s)" : "No duplicates") << " in " << tracks.size() << " tracks." << std::endl;
  return 0;
}

// ── non-blocking stdin ────────────────────────────────────────────────────────

struct RawTerminal {
  termios orig{};
  bool active = false;
  void enable() {
    tcgetattr(STDIN_FILENO, &orig);
    termios raw = orig;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    active = true;
  }
  void disable() {
    if (active) {
      tcsetattr(STDIN_FILENO, TCSANOW, &orig);
      active = false;
    }
  }
  ~RawTerminal() { disable(); }
  // Returns 0 if no input, printable char, or special codes for arrows
  static constexpr char KEY_RIGHT = 1;
  static constexpr char KEY_LEFT = 2;
  static constexpr char KEY_UP = 3;
  static constexpr char KEY_DOWN = 4;
  char poll() {
    char c = 0;
    if (read(STDIN_FILENO, &c, 1) != 1) return 0;
    if (c == '\x1b') {
      char seq[2];
      if (read(STDIN_FILENO, &seq[0], 1) != 1) return c;
      if (read(STDIN_FILENO, &seq[1], 1) != 1) return c;
      if (seq[0] == '[') {
        if (seq[1] == 'C') return KEY_RIGHT;
        if (seq[1] == 'D') return KEY_LEFT;
        if (seq[1] == 'A') return KEY_UP;
        if (seq[1] == 'B') return KEY_DOWN;
      }
      return c;
    }
    return c;
  }
};

// ── play single ───────────────────────────────────────────────────────────────

static int cmd_play_single(const std::string& path) {
  // Load track metadata
  show_master::TrackMeta m;
  if (!show_master::TrackMetaJson::read(path, m)) {
    std::cerr << "No analysis found. Run: show-master rescan \"" << path << "\"\n";
    return 1;
  }

  show_master::MiniAudioEngine engine;
  if (!engine.init()) return 1;
  signal(SIGINT, signal_handler);

  RawTerminal term;
  term.enable();
  printf("\033[2J\033[H");  // clear screen

  float beat_sec = 60.0f / m.bpm;
  float bar_sec = beat_sec * 4.0f;
  float phrase_sec = bar_sec * 8.0f;

  engine.load_deck_a(m.path, 1.0f, m.first_beat);
  engine.set_crossfade(0.0f);

  printf("\033[?25l");  // hide cursor
  std::cout << "Playing: " << m.artist << " - " << m.title << "  " << m.bpm << " BPM " << m.key << "\n";
  std::cout << "Controls: [↑/↓]phrase  [q]uit  Ctrl+C=quit\n\n";

  int vis_lines_ = 0;
  std::string last_frame_;

  while (running && engine.is_playing()) {
    char key = term.poll();
    if (key == 'q' || key == 'Q') break;
    if (key == RawTerminal::KEY_DOWN) {
      auto* d = engine.raw_deck_a();
      if (d) d->seek_to(d->position_sec() + phrase_sec);
    } else if (key == RawTerminal::KEY_UP) {
      auto* d = engine.raw_deck_a();
      if (d) {
        float t = d->position_sec() - phrase_sec;
        if (t >= m.first_beat) d->seek_to(t);
      }
    }

    // Beat visualizer (double-buffered to prevent flicker)
    auto* deck = engine.raw_deck_a();
    if (deck && deck->is_playing()) {
      float pos = deck->position_sec();
      float end = m.mix_out > 0 ? m.mix_out : m.duration_sec;
      int total_phr = std::max(1, (int)((end - m.first_beat) / phrase_sec));
      int cur_phr = std::clamp((int)((pos - m.first_beat) / phrase_sec), 0, total_phr - 1);
      float phrase_start = m.first_beat + cur_phr * phrase_sec;
      float sixteenth_sec = beat_sec / 4.0f;
      int playhead_cell = std::clamp((int)((pos - phrase_start) / sixteenth_sec), 0, 127);

      // Per-eighth hit lookup. phrase = 64 eighths; eighth-in-phrase = beat*2 + half.
      auto e_hit = [](const std::vector<uint8_t>& pat, int ph, int e) -> bool {
        int ei = ph * 64 + e;
        return ei >= 0 && ei < (int)pat.size() && pat[ei];
      };
      auto beat_hit = [&](const std::vector<uint8_t>& pat, int ph, int beat) {
        return e_hit(pat, ph, beat * 2) || e_hit(pat, ph, beat * 2 + 1);
      };

      auto section_at = [&](float t) -> char {
        std::string sec;
        for (auto& c : m.cues)
          if (t >= c.pos) sec = c.type;
        if (sec == "drop") return 'D';
        if (sec == "breakdown") return 'B';
        if (sec == "outro_start") return 'O';
        return ' ';
      };

      // Build frame body into buffer (content only, no positioning codes)
      std::string frame;
      frame.reserve(total_phr * 640);

      char hdr[360];
      std::snprintf(hdr, sizeof(hdr),
                    "\033[K \033[32m▶\033[0m %s  phr %d/%d  %s %.1f BPM\n"
                    "\033[K    \033[97m●\033[0mkick \033[1;36m◆\033[0msnare \033[90mʼ\033[0mhat "
                    "\033[33m▬\033[0mbass \033[32m~\033[0mlead   (4 cells = 1 beat)\n",
                    m.title.c_str(), cur_phr + 1, total_phr, m.key.c_str(), m.bpm);
      frame += hdr;
      int total_lines = 2;

      // Respect terminal height so the view never scrolls (which would lose the
      // fixed animation). Each phrase = 2 lines. Show a window of phrases around the
      // current one — biased to reveal what's COMING so a DJ can anticipate.
      winsize ws{};
      int term_rows = 40;
      if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 0) term_rows = ws.ws_row;
      int avail = std::max(2, term_rows - 3);  // minus the 2 header lines + 1 safety
      int phrases_visible = std::max(1, avail / 2);
      int back = std::min(2, phrases_visible / 3);
      int win_start = std::clamp(cur_phr - back, 0, std::max(0, total_phr - phrases_visible));
      int win_end = std::min(total_phr, win_start + phrases_visible);

      // Render one lane for phrase p, 4 cells per beat = 128 cells.
      // lane 0 = drums (kick/snare on the beat, hats on the offbeat sub-cell),
      // lane 1 = tonal (bass/melody drawn as a sustained bar).
      auto render_lane = [&](int p, int lane, const char* label, bool drop_start, bool past) {
        char lbl[24];
        std::snprintf(lbl, sizeof(lbl), "\033[K %2d%s ", p, label);
        frame += lbl;

        for (int c = 0; c < 128; ++c) {
          int beat = c / 4, sub = c % 4;
          if (p == cur_phr && c == playhead_cell) {
            bool on_beat = (sub == 0);
            frame += on_beat ? "\033[1;97m█\033[0m" : "\033[1;93m█\033[0m";
            continue;
          }

          if (lane == 0) {
            if (sub == 0) {  // downbeat: kick / snare / drop
              if (beat == 0 && drop_start) {
                frame += past ? "\033[2mD\033[0m" : "\033[1;31mD\033[0m";
              } else if (beat_hit(m.snare_pattern, p, beat)) {
                frame += past ? "\033[2m◆\033[0m" : "\033[1;36m◆\033[0m";
              } else if (beat_hit(m.kick_pattern, p, beat)) {
                frame += past ? "\033[2m●\033[0m" : "\033[97m●\033[0m";
              } else {
                frame += "\033[2m·\033[0m";
              }
            } else if (sub == 2 && e_hit(m.hat_pattern, p, beat * 2 + 1)) {  // offbeat hat
              frame += past ? "\033[2mʼ\033[0m" : "\033[90mʼ\033[0m";
            } else {
              frame += "\033[2m·\033[0m";
            }
          } else {  // tonal lane: sustained bar across the beat
            bool bs = beat_hit(m.bass_pattern, p, beat);
            bool ml = beat_hit(m.melody_pattern, p, beat);
            if (bs && ml) {
              frame += past ? "\033[2m≈\033[0m" : "\033[1;32m≈\033[0m";
            } else if (bs) {
              frame += past ? "\033[2m▬\033[0m" : "\033[33m▬\033[0m";
            } else if (ml) {
              frame += past ? "\033[2m~\033[0m" : "\033[32m~\033[0m";
            } else {
              frame += "\033[2m·\033[0m";
            }
          }
        }
        frame += "\n";
        total_lines++;
      };

      for (int p = win_start; p < win_end; ++p) {
        float phrase_time = m.first_beat + p * 8 * bar_sec;
        char sec = section_at(phrase_time);
        float prev_time = m.first_beat + (p - 1) * 8 * bar_sec;
        bool drop_start = (sec == 'D') && (p == 0 || section_at(prev_time) != 'D');
        bool past = (p < cur_phr);

        render_lane(p, 0, "d", drop_start, past);  // drums
        render_lane(p, 1, " ", false, past);        // tonal (bass/melody)
      }

      for (int i = total_lines; i < vis_lines_; ++i) frame += "\033[K\n";
      vis_lines_ = total_lines;
      frame += "\033[?2026l";  // end synchronized output

      // Only repaint when the visible content actually changed. The playhead
      // moves once per beat (~470ms), so most 10ms ticks are identical — skipping
      // them eliminates flicker and CPU churn.
      if (frame != last_frame_) {
        last_frame_ = frame;
        std::string out = "\033[?2026h\033[3H" + frame;
        fwrite(out.c_str(), 1, out.size(), stdout);
        fflush(stdout);
      }
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }

  term.disable();
  engine.shutdown();
  printf("\033[?25h");  // show cursor
  printf("\n--- Done ---\n");
  return 0;
}

// ── play ──────────────────────────────────────────────────────────────────────

static std::string json_str(const std::string& k, const std::string& v) {
  std::string r = "\"" + k + "\":\"";
  for (char c : v) {
    if (c == '"')
      r += "\\\"";
    else
      r += c;
  }
  return r + "\"";
}
static std::string json_num(const std::string& k, float v) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.3f", v);
  return "\"" + k + "\":" + buf;
}
static std::string json_int(const std::string& k, int v) { return "\"" + k + "\":" + std::to_string(v); }

static int cmd_play(const std::string& dir, float target_bpm, bool demo = false, float skip_ratio = 0) {
  auto tracks = load_library(dir);
  if (tracks.empty()) {
    std::cerr << "No analyzed tracks. Run: show-master scan\n";
    return 1;
  }

  float mix_bpm = target_bpm > 0 ? target_bpm : 128;
  auto plan = show_master::MixPlanner::plan(tracks, mix_bpm);
  if (plan.steps.size() < 2) {
    std::cerr << "Need at least 2 tracks.\n";
    return 1;
  }
  show_master::MixPlanner::print(plan, tracks);

  show_master::MiniAudioEngine engine;
  if (!engine.init()) return 1;
  signal(SIGINT, signal_handler);

  show_master::EventServer ev;
  ev.start();

  // Build mix plan JSON (stored for re-emission to late clients)
  std::string mix_plan_json;
  {
    std::string steps = "[";
    for (size_t i = 0; i < plan.steps.size(); ++i) {
      auto& s = plan.steps[i];
      auto& t = tracks[s.track_idx];
      if (i) steps += ",";
      steps += "{" + json_str("artist", t.artist) + "," + json_str("title", t.title) + "," + json_str("key", t.key) + "," +
               json_num("bpm", t.bpm) + "," + json_num("play_bpm", s.play_bpm) + "," + json_num("cue_in", s.cue_in) + "," +
               json_num("cue_out", s.cue_out) + "," + json_str("transition", i < plan.steps.size() - 1 ? s.transition.name : "") + "," +
               json_int("transition_bars", i < plan.steps.size() - 1 ? s.transition.bars : 0) + "}";
    }
    steps += "]";
    mix_plan_json = "{\"type\":\"mix_plan\"," + json_num("bpm_start", plan.bpm_start) + "," + json_num("bpm_peak", plan.bpm_peak) + "," +
                    json_num("bpm_end", plan.bpm_end) + "," + json_int("total_tracks", (int)plan.steps.size()) + ",\"steps\":" + steps +
                    "}";
    ev.emit(mix_plan_json);
  }

  RawTerminal term;
  term.enable();
  std::cout << "Controls: [s]kip  [↑/↓]phrase  [←/→]nudge  [d]eeper  [h]arder  [m]elodic  [?]status  Ctrl+C=quit\n" << std::endl;

  size_t step_idx = 0;
  auto& first_track = tracks[plan.steps[0].track_idx];
  auto& first_step = plan.steps[0];

  std::cout << "▶ " << first_track.artist << " - " << first_track.title << std::endl;
  engine.load_deck_a(first_track.path, first_step.playback_rate, first_track.first_beat);
  engine.set_crossfade(0.0f);

  // Phrase timing: all transitions snap to phrase boundaries
  float beat_sec = 60.0f / first_step.play_bpm;
  float bar_sec = beat_sec * 4;
  float phrase_sec = bar_sec * 8;  // 8 bars at play BPM

  // Play duration = time from start to where transition should begin
  // Transition starts transition.bars before mix_out
  float trans_bars = first_step.transition.bars > 0 ? first_step.transition.bars : 32;
  float trans_lead = trans_bars * bar_sec;
  float track_play_sec = (first_track.mix_out - first_track.first_beat) / first_step.playback_rate;
  float play_dur = track_play_sec - trans_lead;
  play_dur = std::max(phrase_sec, std::floor(play_dur / phrase_sec) * phrase_sec);
  if (demo) play_dur = std::min(play_dur, 30.0f);

  // If --skip: seek near mix_out so transition comes quickly
  if (skip_ratio > 0) {
    float skip_to = first_track.mix_out - trans_lead - phrase_sec * 2;
    if (skip_to > first_track.first_beat) {
      auto* deck = engine.raw_deck_a();
      if (deck) deck->seek_to(skip_to);
    }
    play_dur = phrase_sec * 2;
  }

  auto play_start = std::chrono::steady_clock::now();
  auto mix_start = play_start;
  auto last_plan_emit = play_start;
  float mix_dur = 0;
  int mix_total_phrases = 0;
  bool on_a = true;
  enum { PLAYING, MIXING } state = PLAYING;
  auto last_nudge = play_start;
  float nudge_ms = 5.0f;
  int vis_lines_ = 0;

  while (running && engine.is_playing()) {
    auto now = std::chrono::steady_clock::now();
    float elapsed = std::chrono::duration<float>(now - play_start).count();

    // Check transition trigger based on actual deck position (not just wall clock)
    bool should_transition = false;
    if (state == PLAYING && step_idx + 1 < plan.steps.size()) {
      auto* active = on_a ? engine.raw_deck_a() : engine.raw_deck_b();
      if (active) {
        auto& cur_track = tracks[plan.steps[step_idx].track_idx];
        float pos = active->position_sec();
        float trans_bars_f = plan.steps[step_idx].transition.bars > 0 ? plan.steps[step_idx].transition.bars : 32;
        float src_bar_sec = 60.0f / cur_track.bpm * 4.0f;
        float trigger_pos = cur_track.mix_out - trans_bars_f * src_bar_sec;
        // Snap trigger to phrase boundary
        float src_phrase_sec = src_bar_sec * 8.0f;
        trigger_pos = cur_track.first_beat + std::floor((trigger_pos - cur_track.first_beat) / src_phrase_sec) * src_phrase_sec;
        if (pos >= trigger_pos) should_transition = true;
      }
      // Fallback: wall clock (for skip mode etc.)
      if (elapsed >= play_dur) should_transition = true;
    }

    if (should_transition) {
      // === START TRANSITION on phrase boundary ===
      auto& cur = plan.steps[step_idx];
      auto& nxt = plan.steps[step_idx + 1];
      auto& next_track = tracks[nxt.track_idx];

      // Transition duration in phrases (each phrase = 8 bars)
      beat_sec = 60.0f / cur.play_bpm;
      bar_sec = beat_sec * 4;
      phrase_sec = bar_sec * 8;
      mix_total_phrases = std::max(1, cur.transition.bars / 8);
      mix_dur = mix_total_phrases * phrase_sec;

      std::cout << "↔ " << cur.transition.name << " (" << mix_total_phrases << " phrases, " << std::fixed << std::setprecision(1) << mix_dur
                << "s)" << std::endl;
      std::cout << "▶ " << next_track.artist << " - " << next_track.title << std::endl;

      // Load incoming track, phase-locked to outgoing deck's beat grid
      auto* out_deck = on_a ? engine.raw_deck_a() : engine.raw_deck_b();
      float cue_pos = next_track.mix_in;

      if (out_deck) {
        // Snap cue_pos to nearest bar boundary (downbeat) of incoming track
        float in_beat_sec = 60.0f / next_track.bpm;
        float in_bar_sec = in_beat_sec * 4.0f;
        float beats_from_first = (next_track.mix_in - next_track.first_beat) / in_beat_sec;
        // Round to nearest multiple of 4 (bar boundary)
        float bar_aligned_beats = std::round(beats_from_first / 4.0f) * 4.0f;
        cue_pos = next_track.first_beat + bar_aligned_beats * in_beat_sec;
        if (cue_pos < next_track.first_beat) cue_pos += in_bar_sec;
      }

      if (on_a)
        engine.load_deck_b(next_track.path, nxt.playback_rate, cue_pos);
      else
        engine.load_deck_a(next_track.path, nxt.playback_rate, cue_pos);

      auto* incoming = on_a ? engine.raw_deck_b() : engine.raw_deck_a();
      if (incoming) {
        incoming->set_eq_low(0.0f);
        incoming->set_eq_mid(0.0f);
        incoming->set_eq_high(0.0f);
        incoming->set_gain(0.8f);
      }

      // Both decks audible — crossfade to center, EQ does the actual mix
      state = MIXING;
      mix_start = now;
    }

    if (state == MIXING) {
      float mix_elapsed = std::chrono::duration<float>(now - mix_start).count();
      float p = std::clamp(mix_elapsed / mix_dur, 0.0f, 1.0f);

      // Crossfade: smooth transition from outgoing to incoming
      float target_cf = on_a ? p : (1.0f - p);
      engine.set_crossfade(target_cf);

      // Smooth EQ automation — use transition curves
      auto* outgoing = on_a ? engine.raw_deck_a() : engine.raw_deck_b();
      auto* incoming_d = on_a ? engine.raw_deck_b() : engine.raw_deck_a();

      if (outgoing && incoming_d) {
        auto& cur_trans = plan.steps[step_idx].transition;
        auto a_eq = cur_trans.a_at(p);
        auto b_eq = cur_trans.b_at(p);

        // Very smooth lerp: 5% per frame (~10ms intervals → smooth over ~200ms)
        auto lerp = [](float cur, float target) { return cur + (target - cur) * 0.05f; };
        outgoing->set_eq_low(lerp(outgoing->eq_low(), a_eq.low));
        outgoing->set_eq_mid(lerp(outgoing->eq_mid(), a_eq.mid));
        outgoing->set_eq_high(lerp(outgoing->eq_high(), a_eq.high));
        outgoing->set_gain(lerp(outgoing->gain(), a_eq.gain));
        incoming_d->set_eq_low(lerp(incoming_d->eq_low(), b_eq.low));
        incoming_d->set_eq_mid(lerp(incoming_d->eq_mid(), b_eq.mid));
        incoming_d->set_eq_high(lerp(incoming_d->eq_high(), b_eq.high));
        incoming_d->set_gain(lerp(incoming_d->gain(), b_eq.gain));
      }
      int current_phrase = static_cast<int>(mix_elapsed / phrase_sec);
      current_phrase = std::min(current_phrase, mix_total_phrases);

      if (current_phrase >= mix_total_phrases) {
        std::cout << "✓ Mix complete\n" << std::endl;
        auto* old_deck = on_a ? engine.raw_deck_a() : engine.raw_deck_b();
        if (old_deck) old_deck->stop();

        on_a = !on_a;
        engine.set_crossfade(on_a ? 0.0f : 1.0f);

        auto* new_deck = on_a ? engine.raw_deck_a() : engine.raw_deck_b();
        if (new_deck) {
          new_deck->set_eq_low(1);
          new_deck->set_eq_mid(1);
          new_deck->set_eq_high(1);
          new_deck->set_gain(1);
        }

        ++step_idx;
        if (step_idx < plan.steps.size()) {
          auto& c = plan.steps[step_idx];
          auto& ct = tracks[c.track_idx];
          beat_sec = 60.0f / c.play_bpm;
          bar_sec = beat_sec * 4;
          phrase_sec = bar_sec * 8;
          float next_trans_bars = c.transition.bars > 0 ? c.transition.bars : 32;
          float next_trans_lead = next_trans_bars * bar_sec;
          float remaining = (ct.mix_out - ct.mix_in) / c.playback_rate;
          play_dur = remaining - next_trans_lead;
          play_dur = std::max(phrase_sec, std::floor(play_dur / phrase_sec) * phrase_sec);
          if (demo) play_dur = std::min(play_dur, 30.0f);
          play_start = now;
        }
        state = PLAYING;
        // Reset visualizer for new track
        printf("\033[2J\033[H");  // clear screen, cursor home
        vis_lines_ = 0;
      }
    }
    // === LIVE CONTROLS ===
    char key = term.poll();
    if (key) {
      if (key == 's' || key == 'S') {
        // Skip: jump to next transition immediately
        if (state == PLAYING && step_idx + 1 < plan.steps.size()) {
          std::cout << "⏭ Skip" << std::endl;
          play_dur = 0;  // triggers transition on next loop
        }
      } else if (key == 'd' || key == 'D') {
        // Deeper: replan remaining tracks with lower valence target
        std::cout << "🔽 Deeper — replanning..." << std::endl;
        // Shift remaining tracks toward lower valence by re-sorting pool
        // Simple approach: swap next track with the deepest unused track
        if (step_idx + 2 < plan.steps.size()) {
          float lowest_v = 999;
          size_t swap_idx = 0;
          for (size_t i = step_idx + 2; i < plan.steps.size(); ++i) {
            float v = tracks[plan.steps[i].track_idx].valence;
            if (v < lowest_v) {
              lowest_v = v;
              swap_idx = i;
            }
          }
          if (swap_idx > step_idx + 1) std::swap(plan.steps[step_idx + 2], plan.steps[swap_idx]);
        }
      } else if (key == 'h' || key == 'H') {
        // Harder: bump BPM target up
        std::cout << "🔼 Harder — BPM +" << std::endl;
        plan.bpm_peak += 2;
        plan.bpm_end += 1;
        // Update play_bpm for remaining steps
        for (size_t i = step_idx + 1; i < plan.steps.size(); ++i) {
          float sp = plan.steps.size() > 1 ? static_cast<float>(i) / (plan.steps.size() - 1) : 0.5f;
          plan.steps[i].play_bpm = plan.bpm_at(sp);
          plan.steps[i].playback_rate = plan.steps[i].play_bpm / tracks[plan.steps[i].track_idx].bpm;
        }
      } else if (key == 'm' || key == 'M') {
        // Melodic: swap next track with most vocal one
        std::cout << "🎵 Melodic" << std::endl;
        if (step_idx + 2 < plan.steps.size()) {
          float best_voc = -1;
          size_t swap_idx = 0;
          for (size_t i = step_idx + 2; i < plan.steps.size(); ++i) {
            float v = tracks[plan.steps[i].track_idx].vocal_presence;
            if (v > best_voc) {
              best_voc = v;
              swap_idx = i;
            }
          }
          if (swap_idx > step_idx + 1) std::swap(plan.steps[step_idx + 2], plan.steps[swap_idx]);
        }
      } else if (key == '?') {
        // Status
        auto& ct2 = tracks[plan.steps[step_idx].track_idx];
        std::cout << "📊 Track " << step_idx + 1 << "/" << plan.steps.size() << "  " << ct2.artist << " - " << ct2.title
                  << "  BPM:" << plan.steps[step_idx].play_bpm << "  State:" << (state == PLAYING ? "playing" : "mixing") << std::endl;
        if (step_idx + 1 < plan.steps.size()) {
          auto& nt = tracks[plan.steps[step_idx + 1].track_idx];
          std::cout << "   Next: " << nt.artist << " - " << nt.title << std::endl;
        }
      } else if (key == RawTerminal::KEY_LEFT || key == RawTerminal::KEY_RIGHT) {
        // Nudge incoming track for beat sync correction
        auto* incoming = on_a ? engine.raw_deck_b() : engine.raw_deck_a();
        if (incoming && incoming->is_playing()) {
          auto nudge_now = std::chrono::steady_clock::now();
          float since_last = std::chrono::duration<float>(nudge_now - last_nudge).count();
          if (since_last < 0.3f)
            nudge_ms = std::min(nudge_ms * 2.0f, 40.0f);
          else
            nudge_ms = 5.0f;
          last_nudge = nudge_now;

          float offset = (key == RawTerminal::KEY_RIGHT ? 1.0f : -1.0f) * nudge_ms / 1000.0f;
          float new_pos = incoming->position_sec() + offset;
          if (new_pos >= 0) incoming->seek_to(new_pos);
          printf("\r  \033[33m nudge %+.0fms (step %.0fms)\033[0m   ", offset * 1000.0f, nudge_ms);
          fflush(stdout);
        }
      } else if (key == RawTerminal::KEY_DOWN) {
        // Next phrase, keep beat-within-phrase position
        auto* active = on_a ? engine.raw_deck_a() : engine.raw_deck_b();
        if (active) {
          auto& ct2 = tracks[plan.steps[step_idx].track_idx];
          float src_phrase = 60.0f / ct2.bpm * 4.0f * 8.0f;
          float pos = active->position_sec();
          float offset_in_phrase = std::fmod(pos - ct2.first_beat, src_phrase);
          if (offset_in_phrase < 0) offset_in_phrase += src_phrase;
          float target = pos - offset_in_phrase + src_phrase + offset_in_phrase;
          active->seek_to(target);
        }
      } else if (key == RawTerminal::KEY_UP) {
        // Previous phrase, keep beat-within-phrase position
        auto* active = on_a ? engine.raw_deck_a() : engine.raw_deck_b();
        if (active) {
          auto& ct2 = tracks[plan.steps[step_idx].track_idx];
          float src_phrase = 60.0f / ct2.bpm * 4.0f * 8.0f;
          float pos = active->position_sec();
          float offset_in_phrase = std::fmod(pos - ct2.first_beat, src_phrase);
          if (offset_in_phrase < 0) offset_in_phrase += src_phrase;
          float target = pos - offset_in_phrase - src_phrase + offset_in_phrase;
          if (target >= ct2.first_beat) active->seek_to(target);
        }
      }
    }

    // === INLINE BEAT VISUALIZER ===
    {
      auto* active_deck = on_a ? engine.raw_deck_a() : engine.raw_deck_b();
      auto* incoming_deck = on_a ? engine.raw_deck_b() : engine.raw_deck_a();
      auto& ct = tracks[plan.steps[step_idx].track_idx];

      struct PhraseResult {
        std::vector<std::string> lines;
        int cur_phr = 0;
      };

      auto deck_phrases = [&](show_master::Deck* deck, float bpm, float first_beat, float mix_in, float mix_out, const char* prefix,
                              const std::vector<uint8_t>& kick_pattern, const std::vector<show_master::Cue>& cues) -> PhraseResult {
        PhraseResult r;
        if (!deck || !deck->is_playing()) return r;

        float pos = deck->position_sec();
        float bs = 60.0f / bpm;
        float bar_s = bs * 4.0f;
        float phrase_s = bar_s * 8.0f;

        float start = first_beat;
        float end = mix_out > 0 ? mix_out : deck->duration_sec();
        int total_phr = std::max(1, (int)((end - start) / phrase_s));
        r.cur_phr = std::clamp((int)((pos - start) / phrase_s), 0, total_phr - 1);

        // Beat position in current phrase
        float beats_from_start = (pos - start) / bs;
        int beat_in_phrase = ((int)std::floor(beats_from_start) % 32 + 32) % 32;
        float frac = beats_from_start - std::floor(beats_from_start);

        // Helper: get section at a time position
        auto section_at = [&](float t) -> char {
          // Returns: 'D'=drop, 'B'=breakdown, 'O'=outro, ' '=other
          std::string sec = "";
          for (auto& c : cues) {
            if (t >= c.pos) sec = c.type;
          }
          if (sec == "drop") return 'D';
          if (sec == "breakdown") return 'B';
          if (sec == "outro_start") return 'O';
          return ' ';
        };

        for (int p = 0; p < total_phr; ++p) {
          char lbl[16];
          std::snprintf(lbl, sizeof(lbl), " %s%2d ", prefix, p);
          std::string line = lbl;

          int bar_offset = p * 8;

          // Per-position kick rendering. A kick fills its slot + the next
          // (kick body + tail), so continuous 4-on-floor looks solid but
          // a real stop shows as a gap — preserving info for the DJ.
          int eighth_offset = p * 32;
          auto kick_at = [&](int i) -> bool {
            int ki = eighth_offset + i;
            if (ki < 0 || ki >= (int)kick_pattern.size()) return false;
            if (kick_pattern[ki]) return true;
            // fill the gap right after a kick (the decay)
            if (ki > 0 && kick_pattern[ki - 1]) return true;
            return false;
          };
          float phrase_time = first_beat + p * 8 * bar_s;
          char sec = section_at(phrase_time);
          float prev_time = first_beat + (p - 1) * 8 * bar_s;
          bool drop_start = (sec == 'D') && (p == 0 || section_at(prev_time) != 'D');

          if (p < r.cur_phr) {
            line += "\033[2m";
            for (int i = 0; i < 32; ++i) {
              if (i > 0 && i % 8 == 0) line += "|";
              line += (i == 0 && drop_start) ? "D" : (kick_at(i) ? "•" : "·");
            }
            line += "\033[0m";
          } else if (p == r.cur_phr) {
            for (int i = 0; i < 32; ++i) {
              if (i > 0 && i % 8 == 0) line += "|";
              if (i == beat_in_phrase) {
                bool on_beat = (frac < 0.08f || frac > 0.92f);
                line += on_beat ? "\033[1;97m●\033[0m" : "\033[33m◦\033[0m";
              } else if (i == 0 && drop_start) {
                line += "\033[1;31mD\033[0m";
              } else {
                line += kick_at(i) ? "•" : "·";
              }
            }
          } else {
            for (int i = 0; i < 32; ++i) {
              if (i > 0 && i % 8 == 0) line += "|";
              line += (i == 0 && drop_start) ? "D" : (kick_at(i) ? "•" : "·");
            }
          }
          r.lines.push_back(line);
        }
        return r;
      };

      auto active_r = deck_phrases(active_deck, ct.bpm, ct.first_beat, ct.mix_in, ct.mix_out, "A", ct.kick_pattern, ct.cues);

      PhraseResult incoming_r;
      if (state == MIXING && step_idx + 1 < plan.steps.size()) {
        auto& nt = tracks[plan.steps[step_idx + 1].track_idx];
        incoming_r = deck_phrases(incoming_deck, nt.bpm, nt.first_beat, nt.mix_in, nt.mix_out, "B", nt.kick_pattern, nt.cues);
      }

      // Count total display lines needed
      int total_lines = 1 + (int)active_r.lines.size();                                // header + phrases
      if (!incoming_r.lines.empty()) total_lines += 1 + (int)incoming_r.lines.size();  // header + phrases

      // Absolute positioning: always start from top
      printf("\033[H");

      // Header
      printf("\033[K \033[32m▶\033[0m %s  phr %d/%d  ←%d\n", ct.title.c_str(), active_r.cur_phr + 1, (int)active_r.lines.size(),
             (int)active_r.lines.size() - active_r.cur_phr - 1);

      for (auto& l : active_r.lines) printf("\033[K%s\n", l.c_str());

      if (!incoming_r.lines.empty()) {
        auto& nt = tracks[plan.steps[step_idx + 1].track_idx];
        printf("\033[K \033[33m▶\033[0m %s  phr %d/%d\n", nt.title.c_str(), incoming_r.cur_phr + 1, (int)incoming_r.lines.size());
        for (auto& l : incoming_r.lines) printf("\033[K%s\n", l.c_str());
      }

      // Clear any leftover lines from previous render
      for (int i = total_lines; i < vis_lines_; ++i) printf("\033[K\n");
      vis_lines_ = total_lines;

      fflush(stdout);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(10));

    // Emit events to TUI clients
    ev.poll_accept();
    if (ev.has_clients()) {
      // Re-emit mix plan every 2s for late-connecting clients
      if (std::chrono::duration<float>(now - last_plan_emit).count() > 2.0f) {
        ev.emit(mix_plan_json);
        last_plan_emit = now;
      }
      auto& ct = tracks[plan.steps[step_idx].track_idx];
      auto& cs = plan.steps[step_idx];
      auto* da = engine.raw_deck_a();
      auto* db = engine.raw_deck_b();

      // Compute beat position (0-31) from deck's actual audio position
      auto* active_deck = on_a ? da : db;
      float src_pos = active_deck ? active_deck->position_sec() : 0;
      float src_bpm = ct.bpm;
      float src_beat_sec = 60.0f / src_bpm;
      float beats_from_first = (src_pos - ct.first_beat) / src_beat_sec;
      int beat_in_phrase = ((int)std::floor(beats_from_first) % 32 + 32) % 32;
      int beat_in_bar = ((int)std::floor(beats_from_first) % 4 + 4) % 4;
      bool on_kick = (beat_in_bar == 0);  // kick on downbeat

      // Find current section from cues
      float pos_sec = active_deck ? active_deck->position_sec() : 0;
      std::string section = "playing";
      for (auto& cue : ct.cues) {
        if (pos_sec >= cue.pos) section = cue.type;
      }

      // Cues as JSON array for progress bar coloring
      std::string cues_json = "[";
      for (size_t ci = 0; ci < ct.cues.size(); ++ci) {
        if (ci) cues_json += ",";
        cues_json += "{" + json_str("type", ct.cues[ci].type) + "," + json_num("pos", ct.cues[ci].pos) + "}";
      }
      cues_json += "]";

      std::string deck_a = "{" + json_str("artist", on_a ? ct.artist : "") + "," + json_str("title", on_a ? ct.title : "") + "," +
                           json_num("bpm", cs.play_bpm) + "," + json_str("key", ct.key) + "," +
                           json_num("position", da ? da->position_sec() : 0) + "," + json_num("duration", da ? da->duration_sec() : 0) +
                           "," + json_num("mix_in", ct.mix_in) + "," + json_num("mix_out", ct.mix_out) + "," +
                           json_num("gain", da ? da->gain() : 0) + "," + json_num("eq_lo", da ? da->eq_low() : 0) + "," +
                           json_num("eq_mid", da ? da->eq_mid() : 0) + "," + json_num("eq_hi", da ? da->eq_high() : 0) + "," +
                           json_str("state", (da && da->is_playing()) ? "playing" : "standby") + "}";

      // For deck B, get the incoming track info if mixing
      std::string b_artist, b_title, b_key;
      float b_mix_in = 0, b_mix_out = 0, b_bpm = 0;
      if (state == MIXING && step_idx + 1 < plan.steps.size()) {
        auto& nt = tracks[plan.steps[step_idx + 1].track_idx];
        if (on_a) {
          b_artist = nt.artist;
          b_title = nt.title;
          b_key = nt.key;
          b_mix_in = nt.mix_in;
          b_mix_out = nt.mix_out;
          b_bpm = plan.steps[step_idx + 1].play_bpm;
        }
      }
      if (!on_a) {
        b_artist = ct.artist;
        b_title = ct.title;
        b_key = ct.key;
        b_mix_in = ct.mix_in;
        b_mix_out = ct.mix_out;
        b_bpm = cs.play_bpm;
      }

      std::string deck_b = "{" + json_str("artist", on_a ? b_artist : ct.artist) + "," + json_str("title", on_a ? b_title : ct.title) +
                           "," + json_num("bpm", on_a ? b_bpm : cs.play_bpm) + "," + json_str("key", on_a ? b_key : ct.key) + "," +
                           json_num("position", db ? db->position_sec() : 0) + "," + json_num("duration", db ? db->duration_sec() : 0) +
                           "," + json_num("mix_in", on_a ? b_mix_in : ct.mix_in) + "," +
                           json_num("mix_out", on_a ? b_mix_out : ct.mix_out) + "," + json_num("gain", db ? db->gain() : 0) + "," +
                           json_num("eq_lo", db ? db->eq_low() : 0) + "," + json_num("eq_mid", db ? db->eq_mid() : 0) + "," +
                           json_num("eq_hi", db ? db->eq_high() : 0) + "," +
                           json_str("state", (db && db->is_playing()) ? "playing" : "standby") + "}";

      std::string trans = "null";
      if (state == MIXING) {
        float mix_elapsed = std::chrono::duration<float>(now - mix_start).count();
        int cur_phrase = std::min((int)(mix_elapsed / phrase_sec), mix_total_phrases);
        float progress = (float)cur_phrase / mix_total_phrases;
        auto& cs2 = plan.steps[step_idx];
        trans = "{" + json_str("name", cs2.transition.name) + "," + json_int("bars", cs2.transition.bars) + "," +
                json_int("phrase", cur_phrase) + "," + json_int("total_phrases", mix_total_phrases) + "," + json_num("progress", progress) +
                "}";
      }

      ev.emit("{\"type\":\"state\"," + json_int("step", (int)step_idx) + "," + json_int("total_steps", (int)plan.steps.size()) + "," +
              json_str("mode", state == PLAYING ? "playing" : "mixing") + "," + json_num("bpm_start", plan.bpm_start) + "," +
              json_num("bpm_peak", plan.bpm_peak) + "," + json_num("bpm_end", plan.bpm_end) + "," + json_int("beat", beat_in_phrase) + "," +
              json_int("kick", on_kick ? 1 : 0) + "," + json_str("section", section) + "," + json_num("crossfade", engine.crossfade()) +
              "," + "\"cues\":" + cues_json + "," + "\"deck_a\":" + deck_a + ",\"deck_b\":" + deck_b + "," + "\"transition\":" + trans +
              "}");
    }
  }

  term.disable();
  ev.stop();
  engine.shutdown();
  std::cout << "\n--- Show-Master Shutdown ---" << std::endl;
  return 0;
}

// ── main ──────────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {
  std::string dir = "./music";
  std::string cmd;
  float bpm = 0;
  bool demo = false;
  float skip_ratio = 0;

  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "scan"))
      cmd = "scan";
    else if (!std::strcmp(argv[i], "rescan"))
      cmd = "rescan";
    else if (!std::strcmp(argv[i], "play-single") || !std::strcmp(argv[i], "solo"))
      cmd = "play-single";
    else if (!std::strcmp(argv[i], "play"))
      cmd = "play";
    else if (!std::strcmp(argv[i], "list"))
      cmd = "list";
    else if (!std::strcmp(argv[i], "dupes"))
      cmd = "dupes";
    else if (!std::strcmp(argv[i], "cue"))
      cmd = "cue";
    else if (!std::strcmp(argv[i], "--demo"))
      demo = true;
    else if (!std::strcmp(argv[i], "--skip"))
      skip_ratio = 0.75f;
    else if ((!std::strcmp(argv[i], "--bpm") || !std::strcmp(argv[i], "-b")) && i + 1 < argc)
      bpm = std::stof(argv[++i]);
    else if (argv[i][0] != '-')
      dir = argv[i];
  }

  if (dir[0] == '~') {
    if (auto* h = getenv("HOME")) dir = std::string(h) + dir.substr(1);
  }

  if (cmd == "scan") return cmd_scan(dir);
  if (cmd == "rescan") return cmd_rescan(dir);
  if (cmd == "play-single") return cmd_play_single(dir);
  if (cmd == "list") return cmd_list(dir);
  if (cmd == "dupes") return cmd_dupes(dir);
  if (cmd == "cue") return show_master::CueEditor::run(dir);
  if (cmd == "play") return cmd_play(dir, bpm, demo, skip_ratio);

  // Default: auto scan if needed, then play
  auto files = show_master::DirectoryScanner::find_files(dir);
  bool need_scan = false;
  for (auto& f : files)
    if (!show_master::TrackMetaJson::exists(f.path)) {
      need_scan = true;
      break;
    }
  if (need_scan) {
    cmd_scan(dir);
    std::cout << std::endl;
  }
  return cmd_play(dir, bpm, demo, skip_ratio);
}
