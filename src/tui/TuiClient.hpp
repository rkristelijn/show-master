// TuiClient — ANSI terminal TUI for show-master event stream
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/ioctl.h>
#include <vector>

namespace show_master {

// Minimal JSON helpers
static std::string jstr(const std::string& j, const char* key) {
  std::string k = std::string("\"") + key + "\":\"";
  auto p = j.find(k);
  if (p == std::string::npos) return "";
  p += k.size();
  auto q = j.find('"', p);
  return q == std::string::npos ? "" : j.substr(p, q - p);
}
static float jnum(const std::string& j, const char* key) {
  std::string k = std::string("\"") + key + "\":";
  auto p = j.find(k);
  if (p == std::string::npos) return 0;
  return std::strtof(j.c_str() + p + k.size(), nullptr);
}
static int jint(const std::string& j, const char* key) { return (int)jnum(j, key); }
static std::string jobj_at(const std::string& arr, int idx) {
  int depth = 0, count = 0; size_t start = 0;
  for (size_t i = 0; i < arr.size(); ++i) {
    if (arr[i] == '{') { if (depth == 0) start = i; depth++; }
    if (arr[i] == '}') { depth--; if (depth == 0) { if (count == idx) return arr.substr(start, i - start + 1); count++; } }
  }
  return "";
}
static std::string jval(const std::string& j, const char* key) {
  std::string k = std::string("\"") + key + "\":";
  auto p = j.find(k);
  if (p == std::string::npos) return "";
  p += k.size();
  while (p < j.size() && j[p] == ' ') p++;
  if (j[p] == '{' || j[p] == '[') {
    char open = j[p], close = (open == '{') ? '}' : ']';
    int depth = 1; size_t s = p; p++;
    while (p < j.size() && depth > 0) { if (j[p] == open) depth++; if (j[p] == close) depth--; p++; }
    return j.substr(s, p - s);
  }
  auto e = j.find_first_of(",}", p);
  return j.substr(p, e - p);
}

struct DeckState {
  std::string artist, title, key, state;
  float bpm = 0, position = 0, duration = 0, mix_in = 0, mix_out = 0;
  float gain = 1, eq_lo = 1, eq_mid = 1, eq_hi = 1;
};
struct TransitionState {
  std::string name;
  int bars = 0, phrase = 0, total_phrases = 0;
  float progress = 0;
  bool active = false;
};
struct Cue { std::string type; float pos = 0; };
struct MixPlanStep {
  std::string artist, title, key, transition;
  float bpm = 0, play_bpm = 0;
  int transition_bars = 0;
};
struct TuiState {
  DeckState deck_a, deck_b;
  TransitionState transition;
  std::string mode, section;
  int step = 0, total_steps = 0, beat = 0, kick = 0;
  float bpm_start = 0, bpm_peak = 0, bpm_end = 0;
  std::vector<MixPlanStep> plan;
  std::vector<Cue> cues;
};

enum class ViewMode { Deck, Phrase };

class TuiRenderer {
 public:
  ViewMode view_mode = ViewMode::Deck;

  void toggle_view() {
    view_mode = (view_mode == ViewMode::Deck) ? ViewMode::Phrase : ViewMode::Deck;
  }

  void parse_event(const std::string& line) {
    auto type = jstr(line, "type");
    if (type == "mix_plan") parse_plan(line);
    else if (type == "state") parse_state(line);
  }

  void render() {
    if (view_mode == ViewMode::Phrase) { render_phrase_view(); return; }
    int w = term_width();
    int hw = (w - 3) / 2;
    printf("\033[H\033[J");

    // Header + beat
    printf("\033[1;36m Show-Master \033[0m %.0f>%.0f>%.0f BPM  %d/%d  \033[%sm%s\033[0m\n",
           st_.bpm_start, st_.bpm_peak, st_.bpm_end,
           st_.step + 1, st_.total_steps,
           st_.mode == "mixing" ? "33" : "32", st_.mode.c_str());

    // Beat counter
    printf(" ");
    for (int i = 0; i < 32; ++i) {
      bool kick = (i % 4 == 0);
      bool cur = (i == st_.beat);
      if (cur && st_.kick) printf("\033[1;97;41m%c\033[0m", kick ? 'X' : 'o');
      else if (cur) printf("\033[1;33m%c\033[0m", kick ? 'X' : 'o');
      else printf("\033[2m%c\033[0m", kick ? '|' : '.');
    }
    printf(" \033[2m%d\033[0m\n", st_.beat + 1);
    hline(w);

    // Decks side by side
    auto la = deck_lines(st_.deck_a, hw);
    auto lb = deck_lines(st_.deck_b, hw);
    int rows = std::max(la.size(), lb.size());
    for (int r = 0; r < rows; ++r) {
      auto& left = r < (int)la.size() ? la[r] : empty_;
      auto& right = r < (int)lb.size() ? lb[r] : empty_;
      printf("%s", left.c_str());
      pad_to(hw, vlen(left));
      printf("\033[2m|\033[0m");
      printf("%s\n", right.c_str());
    }
    hline(w);

    // Transition
    if (st_.transition.active) {
      printf(" \033[1;33m>> %s\033[0m %db  phrase %d/%d\n",
             st_.transition.name.c_str(), st_.transition.bars,
             st_.transition.phrase, st_.transition.total_phrases);
      int bw = w - 2;
      int filled = (int)(st_.transition.progress * bw);
      printf(" ");
      for (int i = 0; i < bw; ++i)
        printf(i < filled ? "\033[43m \033[0m" : "\033[2m-\033[0m");
      printf("\n");
    } else {
      printf(" \033[2m--\033[0m\n");
    }
    hline(w);

    // Queue
    printf(" \033[1mQueue\033[0m\n");
    for (int i = 0; i < (int)st_.plan.size(); ++i) {
      auto& s = st_.plan[i];
      if (i < st_.step)
        printf(" \033[2;9m %d. %s - %s\033[0m\n", i+1, s.artist.c_str(), s.title.c_str());
      else if (i == st_.step)
        printf(" \033[1;32m>%d. %s - %s  %.0f BPM  %s\033[0m", i+1, s.artist.c_str(), s.title.c_str(), s.play_bpm, s.key.c_str());
      else
        printf("  %d. %s - %s  %.0f BPM  %s", i+1, s.artist.c_str(), s.title.c_str(), s.play_bpm, s.key.c_str());
      if (i >= st_.step && !s.transition.empty() && i < (int)st_.plan.size()-1)
        printf("  \033[33m-> %s %db\033[0m", s.transition.c_str(), s.transition_bars);
      printf("\n");
    }
    fflush(stdout);
  }

  void render_phrase_view() {
    int w = term_width();
    printf("\033[H\033[J");

    // Header
    printf("\033[1;36m Show-Master \033[0;2m[v]=deck view\033[0m  %d/%d  \033[%sm%s\033[0m\n",
           st_.step + 1, st_.total_steps,
           st_.mode == "mixing" ? "33" : "32", st_.mode.c_str());
    hline(w);

    render_phrase_deck(st_.deck_a, "A");
    hline(w);
    render_phrase_deck(st_.deck_b, "B");
    hline(w);

    // Transition
    if (st_.transition.active) {
      printf(" \033[1;33m>> %s\033[0m  phr %d/%d\n",
             st_.transition.name.c_str(), st_.transition.phrase, st_.transition.total_phrases);
    }

    // Compact queue
    printf(" \033[1mNext:\033[0m ");
    if (st_.step + 1 < (int)st_.plan.size()) {
      auto& n = st_.plan[st_.step + 1];
      printf("%s - %s  %.0f BPM  %s", n.artist.c_str(), n.title.c_str(), n.play_bpm, n.key.c_str());
    }
    printf("\n");
    fflush(stdout);
  }

 private:
  TuiState st_;

  void render_phrase_deck(const DeckState& d, const char* label) {
    if (d.artist.empty()) { printf(" \033[2m[%s] standby\033[0m\n", label); return; }

    float bar_dur = d.bpm > 0 ? 240.0f / d.bpm : 2.0f;
    float phrase_dur = bar_dur * 8;
    int total_phrases = d.mix_out > 0 ? (int)((d.mix_out - d.mix_in) / phrase_dur) : (int)(d.duration / phrase_dur);
    int cur_phrase = d.position > 0 ? (int)((d.position - d.mix_in) / phrase_dur) : 0;
    if (cur_phrase < 0) cur_phrase = 0;
    int remaining = total_phrases - cur_phrase;

    // Current section + phrases to next section
    std::string cur_sec = section_at(d.position, st_.cues);
    std::string next_sec;
    int phrases_to_next = 0;
    for (auto& c : st_.cues) {
      if (c.pos > d.position) {
        next_sec = c.type;
        phrases_to_next = (int)((c.pos - d.position) / phrase_dur);
        break;
      }
    }

    // Row 0: track + counts
    const char* scol = section_color(cur_sec);
    printf(" \033[1m[%s]\033[0m %s - %s  %s  %.0f BPM\n", label,
           d.artist.c_str(), d.title.c_str(), d.key.c_str(), d.bpm);

    // Row 1: phrase position + lookahead
    printf("     \033[%sm%s\033[0m  phr \033[1m%d\033[0m/%d  ←%d left",
           scol, cur_sec.c_str(), cur_phrase + 1, total_phrases, remaining);
    if (!next_sec.empty() && phrases_to_next > 0)
      printf("  ←%d to %s", phrases_to_next, next_sec.c_str());
    printf("\n");

    // Beat position in current phrase
    int beat = st_.beat;  // 0-31

    // Layer symbols based on section
    struct Layer { const char* name; char on; char off; bool active; };
    bool has_kick = (cur_sec == "drop" || cur_sec == "buildup" || cur_sec == "outro");
    bool has_perc = (cur_sec == "drop" || cur_sec == "buildup");
    bool has_bass = (cur_sec == "drop" || cur_sec == "outro");
    bool has_melo = (cur_sec != "outro");
    bool has_vox  = (cur_sec == "buildup" || cur_sec == "breakdown");

    Layer layers[] = {
      {"KICK", 'X', ' ', has_kick},
      {"PERC", 'o', ' ', has_perc},
      {"BASS", '=', ' ', has_bass},
      {"MELO", '~', ' ', has_melo},
      {" VOX", '*', ' ', has_vox},
    };

    for (auto& ly : layers) {
      printf("     \033[2m%s\033[0m ", ly.name);
      for (int i = 0; i < 32; ++i) {
        bool is_cur = (i == beat);
        bool is_downbeat = (i % 4 == 0);
        char sym;
        if (ly.active) {
          if (std::string(ly.name) == "KICK" || std::string(ly.name) == " VOX")
            sym = is_downbeat ? ly.on : ly.off;
          else if (std::string(ly.name) == "PERC")
            sym = (!is_downbeat && (i % 2 == 0)) ? ly.on : ly.off;
          else
            sym = ly.on;
        } else {
          sym = ly.off;
        }

        if (is_cur)
          printf("\033[1;7m%c\033[0m", sym == ' ' ? '.' : sym);
        else if (sym == ' ')
          printf("\033[2m.\033[0m");
        else
          printf("\033[%sm%c\033[0m", scol, sym);

        if (i % 4 == 3 && i < 31) printf("\033[2m|\033[0m");
      }
      printf("\n");
    }
  }
  std::string empty_;

  static int term_width() { struct winsize ws; return ioctl(0, TIOCGWINSZ, &ws) == 0 ? ws.ws_col : 80; }
  static void hline(int w) { printf("\033[2m"); for (int i = 0; i < w; ++i) putchar('-'); printf("\033[0m\n"); }
  static void pad_to(int t, int c) { for (int i = c; i < t; ++i) putchar(' '); }
  static int vlen(const std::string& s) {
    int n = 0; bool esc = false;
    for (char c : s) { if (c == '\033') esc = true; else if (esc && c == 'm') esc = false; else if (!esc) n++; }
    return n;
  }
  static std::string ftime(float sec) {
    char buf[16]; std::snprintf(buf, sizeof(buf), "%d:%04.1f", (int)sec/60, sec - (int)(sec/60)*60); return buf;
  }

  // Vertical fader: 8 chars high, value 0-1
  static void vfader(std::vector<std::string>& lines, int row_offset, const char* label, float val, const char* col) {
    int filled = (int)(std::clamp(val, 0.0f, 1.0f) * 8);
    // Row 0 = top (value 8), row 7 = bottom (value 1), row 8 = label
    for (int r = 0; r < 8; ++r) {
      int level = 8 - r;  // top=8, bottom=1
      std::string& line = lines[row_offset + r];
      if (level <= filled)
        line += std::string("\033[") + col + "m" + "#\033[0m";
      else
        line += "\033[2m.\033[0m";
    }
    lines[row_offset + 8] += std::string("\033[2m") + label + "\033[0m";
  }

  // Section color from cue type
  // intro=cyan(36), breakdown=blue(34), drop=red(31), outro=magenta(35), default=white(37)
  static const char* cue_color(const std::string& type) {
    if (type == "intro_end") return "36";
    if (type == "drop") return "31";
    if (type == "breakdown") return "34";
    if (type == "outro_start") return "35";
    return "37";
  }

  // Get section type at a given position using cues
  static std::string section_at(float pos, const std::vector<Cue>& cues) {
    std::string sec = "intro";
    for (auto& c : cues) {
      if (pos >= c.pos) {
        if (c.type == "intro_end") sec = "buildup";
        else if (c.type == "drop") sec = "drop";
        else if (c.type == "breakdown") sec = "breakdown";
        else if (c.type == "outro_start") sec = "outro";
      }
    }
    return sec;
  }

  static const char* section_color(const std::string& sec) {
    if (sec == "intro") return "36";       // cyan
    if (sec == "buildup") return "33";     // yellow
    if (sec == "drop") return "31";        // red
    if (sec == "breakdown") return "34";   // blue
    if (sec == "outro") return "35";       // magenta
    return "37";
  }

  std::vector<std::string> deck_lines(const DeckState& d, int hw) {
    // Layout per deck:
    // Row 0: [A] Artist - Title
    // Row 1: BPM Key  phrase X/Y  (time)
    // Row 2-9: faders (Lo Md Hi Gn) + phrase progress bar
    // Row 10: fader labels
    std::vector<std::string> lines(6);
    char buf[256];

    if (d.artist.empty()) {
      std::snprintf(buf, sizeof(buf), " \033[2m(standby)\033[0m");
      lines[0] = buf;
      return lines;
    }

    bool active = d.state == "playing";

    // Row 0: track name
    std::snprintf(buf, sizeof(buf), " \033[1;%sm%s - %s\033[0m",
                  active ? "32" : "2", d.artist.c_str(), d.title.c_str());
    lines[0] = buf;

    // Phrase calculation
    float bar_dur = d.bpm > 0 ? 240.0f / d.bpm : 2.0f;  // 4 beats
    float phrase_dur = bar_dur * 8;  // 8 bars = 1 phrase
    int total_phrases = d.duration > 0 ? (int)(d.duration / phrase_dur) : 0;
    int cur_phrase = d.position > 0 ? (int)(d.position / phrase_dur) : 0;

    // Row 1: BPM, key, phrase counter, time
    std::snprintf(buf, sizeof(buf), " %.0f BPM %s  phr %d/%d  %s",
                  d.bpm, d.key.c_str(), cur_phrase + 1, total_phrases, ftime(d.position).c_str());
    lines[1] = buf;

    // Row 2: EQ faders inline + gain
    lines[2] = " ";
    lines[2] += fader_h("Lo", d.eq_lo, "31");
    lines[2] += fader_h("Md", d.eq_mid, "33");
    lines[2] += fader_h("Hi", d.eq_hi, "36");
    lines[2] += fader_h("Gn", d.gain, "32");

    // Row 3-4: phrase progress bar (colored by section)
    int bw = std::min(hw - 2, 40);
    if (bw < 4) bw = 4;
    std::string bar1 = " ";
    std::string bar2 = " ";

    // Each char = 1 phrase, colored by section from cues
    int display_phrases = std::min(total_phrases, bw);
    for (int i = 0; i < display_phrases; ++i) {
      float phrase_pos = i * phrase_dur;
      std::string sec = section_at(phrase_pos, st_.cues);
      const char* col = section_color(sec);
      bool played = (i < cur_phrase);
      bool current = (i == cur_phrase);

      if (current)
        bar1 += std::string("\033[1;") + col + ";7m \033[0m";  // inverted = current
      else if (played)
        bar1 += std::string("\033[") + col + "m#\033[0m";
      else
        bar1 += std::string("\033[2;") + col + "m-\033[0m";
    }
    lines[3] = bar1;

    // Row 4: section legend
    lines[4] = " \033[2m";
    lines[4] += "\033[36mINT\033[0;2m ";
    lines[4] += "\033[33mBLD\033[0;2m ";
    lines[4] += "\033[31mDRP\033[0;2m ";
    lines[4] += "\033[34mBRK\033[0;2m ";
    lines[4] += "\033[35mOUT\033[0m";

    lines[5] = "";
    return lines;
  }

  // Horizontal fader: label + 6-char bar
  static std::string fader_h(const char* label, float val, const char* color) {
    int filled = (int)(std::clamp(val, 0.0f, 1.0f) * 6);
    std::string r = std::string("\033[2m") + label + "\033[0m";
    for (int i = 0; i < 6; ++i) {
      if (i < filled)
        r += std::string("\033[") + color + "m|\033[0m";
      else
        r += "\033[2m.\033[0m";
    }
    r += " ";
    return r;
  }

  void parse_plan(const std::string& j) {
    st_.bpm_start = jnum(j, "bpm_start");
    st_.bpm_peak = jnum(j, "bpm_peak");
    st_.bpm_end = jnum(j, "bpm_end");
    st_.total_steps = jint(j, "total_tracks");
    st_.plan.clear();
    auto steps = jval(j, "steps");
    for (int i = 0; i < st_.total_steps; ++i) {
      auto obj = jobj_at(steps, i);
      if (obj.empty()) break;
      st_.plan.push_back({jstr(obj, "artist"), jstr(obj, "title"), jstr(obj, "key"),
                          jstr(obj, "transition"), jnum(obj, "bpm"), jnum(obj, "play_bpm"),
                          jint(obj, "transition_bars")});
    }
  }

  void parse_state(const std::string& j) {
    st_.step = jint(j, "step");
    st_.total_steps = jint(j, "total_steps");
    st_.mode = jstr(j, "mode");
    st_.beat = jint(j, "beat");
    st_.kick = jint(j, "kick");
    st_.section = jstr(j, "section");

    float bs = jnum(j, "bpm_start");
    if (bs > 0) { st_.bpm_start = bs; st_.bpm_peak = jnum(j, "bpm_peak"); st_.bpm_end = jnum(j, "bpm_end"); }

    auto da = jval(j, "deck_a");
    st_.deck_a = {jstr(da, "artist"), jstr(da, "title"), jstr(da, "key"), jstr(da, "state"),
                  jnum(da, "bpm"), jnum(da, "position"), jnum(da, "duration"),
                  jnum(da, "mix_in"), jnum(da, "mix_out"),
                  jnum(da, "gain"), jnum(da, "eq_lo"), jnum(da, "eq_mid"), jnum(da, "eq_hi")};

    auto db = jval(j, "deck_b");
    st_.deck_b = {jstr(db, "artist"), jstr(db, "title"), jstr(db, "key"), jstr(db, "state"),
                  jnum(db, "bpm"), jnum(db, "position"), jnum(db, "duration"),
                  jnum(db, "mix_in"), jnum(db, "mix_out"),
                  jnum(db, "gain"), jnum(db, "eq_lo"), jnum(db, "eq_mid"), jnum(db, "eq_hi")};

    auto tr = jval(j, "transition");
    if (tr != "null" && !tr.empty() && tr.find("name") != std::string::npos) {
      st_.transition = {jstr(tr, "name"), jint(tr, "bars"), jint(tr, "phrase"),
                        jint(tr, "total_phrases"), jnum(tr, "progress"), true};
    } else {
      st_.transition.active = false;
    }

    st_.cues.clear();
    auto ca = jval(j, "cues");
    if (!ca.empty()) for (int i = 0; ; ++i) {
      auto o = jobj_at(ca, i);
      if (o.empty()) break;
      st_.cues.push_back({jstr(o, "type"), jnum(o, "pos")});
    }
  }
};

}  // namespace show_master
