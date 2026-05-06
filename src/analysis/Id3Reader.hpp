// Id3Reader — reads ID3v1 and ID3v2 tags from MP3 files
// FilenameParser — extracts Artist - Title (Mix) from filename
#pragma once
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

namespace show_master {

struct Id3Tags {
  std::string artist;
  std::string title;
  std::string genre;
  std::string album;
};

class Id3Reader {
 public:
  static Id3Tags read(const std::string& path) {
    Id3Tags tags;
    // Try ID3v2 first (at start of file), then ID3v1 (last 128 bytes)
    read_id3v2(path, tags);
    if (tags.artist.empty() && tags.title.empty())
      read_id3v1(path, tags);
    return tags;
  }

 private:
  static void read_id3v1(const std::string& path, Id3Tags& tags) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return;
    fseek(f, -128, SEEK_END);
    char buf[128];
    if (fread(buf, 1, 128, f) != 128 || memcmp(buf, "TAG", 3) != 0) {
      fclose(f); return;
    }
    tags.title = trim(std::string(buf + 3, 30));
    tags.artist = trim(std::string(buf + 33, 30));
    tags.album = trim(std::string(buf + 63, 30));
    int genre_id = static_cast<unsigned char>(buf[127]);
    tags.genre = id3v1_genre(genre_id);
    fclose(f);
  }

  static void read_id3v2(const std::string& path, Id3Tags& tags) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return;
    unsigned char hdr[10];
    if (fread(hdr, 1, 10, f) != 10 || memcmp(hdr, "ID3", 3) != 0) {
      fclose(f); return;
    }
    int version = hdr[3];  // 3 = ID3v2.3, 4 = ID3v2.4
    size_t tag_size = syncsafe(hdr + 6);
    size_t pos = 10;

    while (pos + 10 < 10 + tag_size) {
      unsigned char frame[10];
      fseek(f, pos, SEEK_SET);
      if (fread(frame, 1, 10, f) != 10) break;
      if (frame[0] == 0) break;  // padding

      std::string id(reinterpret_cast<char*>(frame), 4);
      size_t frame_size = (version >= 4)
          ? syncsafe(frame + 4)
          : (frame[4] << 24 | frame[5] << 16 | frame[6] << 8 | frame[7]);
      if (frame_size == 0 || frame_size > 1000000) break;

      if (id == "TPE1" || id == "TIT2" || id == "TALB" || id == "TCON") {
        std::vector<char> data(frame_size);
        fread(data.data(), 1, frame_size, f);
        // Skip encoding byte
        std::string val;
        if (frame_size > 1) {
          int enc = static_cast<unsigned char>(data[0]);
          if (enc == 0 || enc == 3)  // ISO-8859-1 or UTF-8
            val = trim(std::string(data.data() + 1, frame_size - 1));
          else if (enc == 1 && frame_size > 3)  // UTF-16 with BOM
            val = utf16_to_ascii(data.data() + 1, frame_size - 1);
        }
        if (id == "TPE1") tags.artist = val;
        else if (id == "TIT2") tags.title = val;
        else if (id == "TALB") tags.album = val;
        else if (id == "TCON") tags.genre = parse_genre(val);
      }
      pos += 10 + frame_size;
    }
    fclose(f);
  }

  static size_t syncsafe(const unsigned char* b) {
    return (b[0] << 21) | (b[1] << 14) | (b[2] << 7) | b[3];
  }

  static std::string trim(std::string s) {
    // Remove null bytes and non-printable chars
    std::string clean;
    for (char c : s) {
      if (c >= 32 && c != 127) clean += c;
    }
    while (!clean.empty() && clean.back() == ' ') clean.pop_back();
    size_t start = clean.find_first_not_of(' ');
    return start == std::string::npos ? "" : clean.substr(start);
  }

  static std::string utf16_to_ascii(const char* data, size_t len) {
    if (len < 2) return "";
    bool le = (static_cast<unsigned char>(data[0]) == 0xFF);
    std::string r;
    for (size_t i = 2; i + 1 < len; i += 2) {
      char c = le ? data[i] : data[i + 1];
      if (c >= 32 && c < 127) r += c;
    }
    return trim(r);
  }

  static std::string parse_genre(const std::string& s) {
    // Handle "(123)" or "(123)Name" format
    if (!s.empty() && s[0] == '(') {
      auto end = s.find(')');
      if (end != std::string::npos) {
        int id = std::atoi(s.c_str() + 1);
        auto name = id3v1_genre(id);
        if (!name.empty()) return name;
        if (end + 1 < s.size()) return s.substr(end + 1);
      }
    }
    return s;
  }

  static std::string id3v1_genre(int id) {
    static const char* genres[] = {
      "Blues","Classic Rock","Country","Dance","Disco","Funk","Grunge","Hip-Hop",
      "Jazz","Metal","New Age","Oldies","Other","Pop","R&B","Rap","Reggae","Rock",
      "Techno","Industrial","Alternative","Ska","Death Metal","Pranks","Soundtrack",
      "Euro-Techno","Ambient","Trip-Hop","Vocal","Jazz+Funk","Fusion","Trance",
      "Classical","Instrumental","Acid","House","Game","Sound Clip","Gospel","Noise",
      "Alt. Rock","Bass","Soul","Punk","Space","Meditative","Instrumental Pop",
      "Instrumental Rock","Ethnic","Gothic","Darkwave","Techno-Industrial",
      "Electronic","Pop-Folk","Eurodance","Dream","Southern Rock","Comedy","Cult",
      "Gangsta Rap","Top 40","Christian Rap","Pop/Funk","Jungle","Native American",
      "Cabaret","New Wave","Psychedelic","Rave","Showtunes","Trailer","Lo-Fi",
      "Tribal","Acid Punk","Acid Jazz","Polka","Retro","Musical","Rock & Roll",
      "Hard Rock","Folk","Folk-Rock","National Folk","Swing","Fast-Fusion","Bebop",
      "Latin","Revival","Celtic","Bluegrass","Avantgarde","Gothic Rock",
      "Progressive Rock","Psychedelic Rock","Symphonic Rock","Slow Rock","Big Band",
      "Chorus","Easy Listening","Acoustic","Humour","Speech","Chanson","Opera",
      "Chamber Music","Sonata","Symphony","Booty Bass","Primus","Porn Groove",
      "Satire","Slow Jam","Club","Tango","Samba","Folklore","Ballad","Power Ballad",
      "Rhythmic Soul","Freestyle","Duet","Punk Rock","Drum Solo","A Cappella",
      "Euro-House","Dance Hall","Goa","Drum & Bass","Club-House","Hardcore",
      "Terror","Indie","BritPop","Afro-Punk","Polsk Punk","Beat","Christian Gangsta Rap",
      "Heavy Metal","Black Metal","Crossover","Contemporary Christian","Christian Rock",
      "Merengue","Salsa","Thrash Metal","Anime","JPop","Synthpop"
    };
    if (id >= 0 && id < static_cast<int>(sizeof(genres) / sizeof(genres[0])))
      return genres[id];
    return "";
  }
};

class FilenameParser {
 public:
  struct Result {
    std::string artist;
    std::string title;
    std::string mix;
  };

  struct Rule {
    enum Type { REMOVE, REPLACE } type;
    std::string pattern;
    std::string replacement;
  };

  /** @brief Load cleanup rules from a file */
  static std::vector<Rule> load_rules(const std::string& path = "cleanup.txt") {
    std::vector<Rule> rules;
    std::ifstream f(path);
    if (!f) return rules;
    std::string line;
    while (std::getline(f, line)) {
      if (line.empty() || line[0] == '#') continue;
      if (line.substr(0, 8) == "remove: ") {
        rules.push_back({Rule::REMOVE, line.substr(8), ""});
      } else if (line.substr(0, 9) == "replace: ") {
        // Format: replace: old → new  (→ is UTF-8: e2 86 92)
        auto arrow = line.find("\xe2\x86\x92", 9);
        if (arrow == std::string::npos) arrow = line.find("->", 9);
        if (arrow != std::string::npos) {
          int arrow_len = (line[arrow] == '\xe2') ? 3 : 2;  // → vs ->
          std::string old_str = line.substr(9, arrow - 9);
          std::string new_str = line.substr(arrow + arrow_len);
          // Trim leading/trailing space from old, leading space from new
          while (!old_str.empty() && old_str.back() == ' ') old_str.pop_back();
          if (!new_str.empty() && new_str[0] == ' ') new_str.erase(0, 1);
          // Handle special tokens
          if (new_str == "(space)") new_str = " ";
          rules.push_back({Rule::REPLACE, old_str, new_str});
        }
      }
    }
    return rules;
  }

  /** @brief Apply cleanup rules to a string */
  static void apply_rules(std::string& s, const std::vector<Rule>& rules) {
    for (auto& r : rules) {
      if (r.type == Rule::REMOVE) {
        for (;;) {
          auto pos = s.find(r.pattern);
          if (pos == std::string::npos) break;
          s.erase(pos, r.pattern.size());
        }
      } else {
        for (;;) {
          auto pos = s.find(r.pattern);
          if (pos == std::string::npos) break;
          s.replace(pos, r.pattern.size(), r.replacement);
        }
      }
    }
    // Collapse multiple spaces, trim
    std::string out;
    bool prev_space = false;
    for (char c : s) {
      if (c == ' ') { if (!prev_space) out += c; prev_space = true; }
      else { out += c; prev_space = false; }
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '-' || out.back() == '.')) out.pop_back();
    while (!out.empty() && (out.front() == ' ' || out.front() == '-')) out.erase(0, 1);
    s = out;
  }

  /** @brief Parse "Artist - Title (Mix).mp3" pattern */
  static Result parse(const std::string& path, const std::vector<Rule>& rules = {}) {
    Result r;
    auto slash = path.rfind('/');
    std::string name = (slash != std::string::npos) ? path.substr(slash + 1) : path;
    auto dot = name.rfind(".mp3");
    if (dot != std::string::npos) name.resize(dot);

    // Apply cleanup rules
    apply_rules(name, rules);

    // Extract mix/remix from parentheses or brackets
    extract_mix(name, r.mix);

    // Split on " - " for artist/title
    auto sep = name.find(" - ");
    if (sep != std::string::npos) {
      r.artist = trim(name.substr(0, sep));
      r.title = trim(name.substr(sep + 3));
    } else {
      sep = name.find('-');
      if (sep != std::string::npos && sep > 0) {
        r.artist = trim(name.substr(0, sep));
        r.title = trim(name.substr(sep + 1));
      } else {
        r.title = trim(name);
      }
    }

    return r;
  }

 private:
  static void extract_mix(std::string& name, std::string& mix) {
    // Try (Mix) pattern
    auto p1 = name.rfind('(');
    auto p2 = name.rfind(')');
    if (p1 != std::string::npos && p2 != std::string::npos && p2 > p1) {
      mix = trim(name.substr(p1 + 1, p2 - p1 - 1));
      name.erase(p1, p2 - p1 + 1);
    }
    // Also try [Mix] pattern
    p1 = name.rfind('[');
    p2 = name.rfind(']');
    if (p1 != std::string::npos && p2 != std::string::npos && p2 > p1) {
      if (mix.empty()) mix = trim(name.substr(p1 + 1, p2 - p1 - 1));
      name.erase(p1, p2 - p1 + 1);
    }
  }

  static std::string trim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t start = s.find_first_not_of(" \t");
    return start == std::string::npos ? "" : s.substr(start);
  }
};

}  // namespace show_master
