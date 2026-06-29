// TrackMetaJson — read/write TrackMeta as JSON sidecar files
#pragma once
#include "model/TrackMeta.hpp"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

namespace show_master {

class TrackMetaJson {
 public:
  /** @brief Write TrackMeta to path.json sidecar */
  static bool write(const TrackMeta& m) {
    std::string json_path = m.path + ".json";
    std::ofstream f(json_path);
    if (!f) return false;

    f << std::fixed << std::setprecision(6);
    f << "{\n";
    f << "  \"title\": " << quote(m.title) << ",\n";
    f << "  \"artist\": " << quote(m.artist) << ",\n";
    f << "  \"remix\": " << quote(m.remix) << ",\n";
    f << "  \"genre\": " << quote(m.genre) << ",\n";
    f << "  \"duration\": " << m.duration_sec << ",\n";
    f << "  \"sample_rate\": " << m.sample_rate << ",\n";
    f << "  \"channels\": " << m.channels << ",\n";
    f << "  \"bpm\": " << std::setprecision(3) << m.bpm << ",\n";
    f << "  \"key\": " << quote(m.key) << ",\n";
    f << std::setprecision(6);
    f << "  \"first_beat\": " << m.first_beat << ",\n";
    f << "  \"mix_in\": " << m.mix_in << ",\n";
    f << "  \"mix_out\": " << m.mix_out << ",\n";

    f << "  \"cues\": [";
    for (size_t i = 0; i < m.cues.size(); ++i) {
      if (i) f << ", ";
      f << "{\"type\": " << quote(m.cues[i].type) << ", \"pos\": "
        << std::setprecision(6) << m.cues[i].pos << "}";
    }
    f << "],\n";

    f << "  \"loops\": [";
    for (size_t i = 0; i < m.loops.size(); ++i) {
      if (i) f << ", ";
      f << "{\"start\": " << std::setprecision(6) << m.loops[i].start
        << ", \"end\": " << m.loops[i].end
        << ", \"bars\": " << m.loops[i].bars << "}";
    }
    f << "],\n";

    f << "  \"energy\": [";
    for (size_t i = 0; i < m.energy.size(); ++i) {
      if (i) f << ", ";
      f << std::setprecision(2) << m.energy[i];
    }
    f << "],\n";

    f << "  \"beat_density\": [";
    for (size_t i = 0; i < m.beat_density.size(); ++i) {
      if (i) f << ", ";
      f << std::setprecision(2) << m.beat_density[i];
    }
    f << "],\n";

    f << "  \"low_energy\": [";
    for (size_t i = 0; i < m.low_energy.size(); ++i) {
      if (i) f << ", ";
      f << std::setprecision(2) << m.low_energy[i];
    }
    f << "],\n";

    f << "  \"mid_energy\": [";
    for (size_t i = 0; i < m.mid_energy.size(); ++i) {
      if (i) f << ", ";
      f << std::setprecision(2) << m.mid_energy[i];
    }
    f << "],\n";

    f << "  \"high_energy\": [";
    for (size_t i = 0; i < m.high_energy.size(); ++i) {
      if (i) f << ", ";
      f << std::setprecision(2) << m.high_energy[i];
    }
    f << "],\n";

    f << "  \"kick_pattern\": [";
    for (size_t i = 0; i < m.kick_pattern.size(); ++i) {
      if (i) f << ", ";
      f << (int)m.kick_pattern[i];
    }
    f << "],\n";

    f << "  \"snare_pattern\": [";
    for (size_t i = 0; i < m.snare_pattern.size(); ++i) {
      if (i) f << ", ";
      f << (int)m.snare_pattern[i];
    }
    f << "],\n";

    f << "  \"bass_pattern\": [";
    for (size_t i = 0; i < m.bass_pattern.size(); ++i) {
      if (i) f << ", ";
      f << (int)m.bass_pattern[i];
    }
    f << "],\n";

    f << "  \"melody_pattern\": [";
    for (size_t i = 0; i < m.melody_pattern.size(); ++i) {
      if (i) f << ", ";
      f << (int)m.melody_pattern[i];
    }
    f << "],\n";

    f << "  \"hat_pattern\": [";
    for (size_t i = 0; i < m.hat_pattern.size(); ++i) {
      if (i) f << ", ";
      f << (int)m.hat_pattern[i];
    }
    f << "],\n";

    f << std::setprecision(4);
    f << "  \"valence\": " << m.valence << ",\n";
    f << "  \"intensity\": " << m.intensity << ",\n";
    f << "  \"brightness\": " << m.brightness << ",\n";
    f << "  \"warmth\": " << m.warmth << ",\n";
    f << "  \"vocal_presence\": " << m.vocal_presence << ",\n";
    f << "  \"drive\": " << m.drive << "\n";

    f << "}\n";
    return true;
  }

  /** @brief Read TrackMeta from path.json sidecar */
  static bool read(const std::string& mp3_path, TrackMeta& m) {
    std::string json_path = mp3_path + ".json";
    std::ifstream f(json_path);
    if (!f) return false;

    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    m.path = mp3_path;

    m.title = get_string(content, "title");
    m.artist = get_string(content, "artist");
    m.remix = get_string(content, "remix");
    m.genre = get_string(content, "genre");
    m.duration_sec = get_float(content, "duration");
    m.sample_rate = static_cast<int>(get_float(content, "sample_rate"));
    m.channels = static_cast<int>(get_float(content, "channels"));
    m.bpm = get_float(content, "bpm");
    m.key = get_string(content, "key");
    m.first_beat = get_float(content, "first_beat");
    m.mix_in = get_float(content, "mix_in");
    m.mix_out = get_float(content, "mix_out");

    // Parse cues array
    auto cues_str = get_array(content, "cues");
    size_t pos = 0;
    while ((pos = cues_str.find("{", pos)) != std::string::npos) {
      auto end = cues_str.find("}", pos);
      if (end == std::string::npos) break;
      auto obj = cues_str.substr(pos, end - pos + 1);
      Cue c;
      c.type = get_string(obj, "type");
      c.pos = get_float(obj, "pos");
      m.cues.push_back(c);
      pos = end + 1;
    }

    // Parse loops array
    auto loops_str = get_array(content, "loops");
    pos = 0;
    while ((pos = loops_str.find("{", pos)) != std::string::npos) {
      auto end = loops_str.find("}", pos);
      if (end == std::string::npos) break;
      auto obj = loops_str.substr(pos, end - pos + 1);
      Loop l;
      l.start = get_float(obj, "start");
      l.end = get_float(obj, "end");
      l.bars = static_cast<int>(get_float(obj, "bars"));
      m.loops.push_back(l);
      pos = end + 1;
    }

    // Parse energy array
    auto energy_str = get_array(content, "energy");
    pos = 0;
    while (pos < energy_str.size()) {
      while (pos < energy_str.size() && !std::isdigit(energy_str[pos]) && energy_str[pos] != '-')
        ++pos;
      if (pos >= energy_str.size()) break;
      char* end_ptr;
      float val = std::strtof(energy_str.c_str() + pos, &end_ptr);
      m.energy.push_back(val);
      pos = end_ptr - energy_str.c_str();
    }

    // Parse beat_density array
    auto bd_str = get_array(content, "beat_density");
    pos = 0;
    while (pos < bd_str.size()) {
      while (pos < bd_str.size() && !std::isdigit(bd_str[pos]) && bd_str[pos] != '-')
        ++pos;
      if (pos >= bd_str.size()) break;
      char* end_ptr;
      float val = std::strtof(bd_str.c_str() + pos, &end_ptr);
      m.beat_density.push_back(val);
      pos = end_ptr - bd_str.c_str();
    }

    // Mood fields
    m.valence = get_float(content, "valence");
    m.intensity = get_float(content, "intensity");
    m.brightness = get_float(content, "brightness");
    m.warmth = get_float(content, "warmth");
    m.vocal_presence = get_float(content, "vocal_presence");
    m.drive = get_float(content, "drive");

    // Parse band energy arrays
    auto parse_float_array = [](const std::string& arr_str) {
      std::vector<float> result;
      size_t p = 0;
      while (p < arr_str.size()) {
        while (p < arr_str.size() && !std::isdigit(arr_str[p]) && arr_str[p] != '-') ++p;
        if (p >= arr_str.size()) break;
        char* end_ptr;
        float val = std::strtof(arr_str.c_str() + p, &end_ptr);
        result.push_back(val);
        p = end_ptr - arr_str.c_str();
      }
      return result;
    };
    m.low_energy = parse_float_array(get_array(content, "low_energy"));
    m.mid_energy = parse_float_array(get_array(content, "mid_energy"));
    m.high_energy = parse_float_array(get_array(content, "high_energy"));

    // Load kick_pattern as uint8_t array
    auto kp_floats = parse_float_array(get_array(content, "kick_pattern"));
    m.kick_pattern.resize(kp_floats.size());
    for (size_t i = 0; i < kp_floats.size(); ++i) m.kick_pattern[i] = (uint8_t)kp_floats[i];

    // Load snare_pattern as uint8_t array
    auto sp_floats = parse_float_array(get_array(content, "snare_pattern"));
    m.snare_pattern.resize(sp_floats.size());
    for (size_t i = 0; i < sp_floats.size(); ++i) m.snare_pattern[i] = (uint8_t)sp_floats[i];

    auto bp_floats = parse_float_array(get_array(content, "bass_pattern"));
    m.bass_pattern.resize(bp_floats.size());
    for (size_t i = 0; i < bp_floats.size(); ++i) m.bass_pattern[i] = (uint8_t)bp_floats[i];

    auto mp_floats = parse_float_array(get_array(content, "melody_pattern"));
    m.melody_pattern.resize(mp_floats.size());
    for (size_t i = 0; i < mp_floats.size(); ++i) m.melody_pattern[i] = (uint8_t)mp_floats[i];

    auto hp_floats = parse_float_array(get_array(content, "hat_pattern"));
    m.hat_pattern.resize(hp_floats.size());
    for (size_t i = 0; i < hp_floats.size(); ++i) m.hat_pattern[i] = (uint8_t)hp_floats[i];

    return true;
  }

  /** @brief Check if sidecar JSON exists for a given mp3 */
  static bool exists(const std::string& mp3_path) {
    std::ifstream f(mp3_path + ".json");
    return f.good();
  }

 private:
  static std::string quote(const std::string& s) {
    std::string r = "\"";
    for (char c : s) {
      if (c == '"') r += "\\\"";
      else if (c == '\\') r += "\\\\";
      else r += c;
    }
    return r + "\"";
  }

  static float get_float(const std::string& json, const char* key) {
    auto k = std::string("\"") + key + "\"";
    auto pos = json.find(k);
    if (pos == std::string::npos) return 0;
    pos = json.find(':', pos);
    if (pos == std::string::npos) return 0;
    return std::strtof(json.c_str() + pos + 1, nullptr);
  }

  static std::string get_string(const std::string& json, const char* key) {
    auto k = std::string("\"") + key + "\"";
    auto pos = json.find(k);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos);
    if (pos == std::string::npos) return "";
    auto q1 = json.find('"', pos + 1);
    if (q1 == std::string::npos) return "";
    auto q2 = json.find('"', q1 + 1);
    if (q2 == std::string::npos) return "";
    return json.substr(q1 + 1, q2 - q1 - 1);
  }

  static std::string get_array(const std::string& json, const char* key) {
    auto k = std::string("\"") + key + "\"";
    auto pos = json.find(k);
    if (pos == std::string::npos) return "";
    auto b1 = json.find('[', pos);
    if (b1 == std::string::npos) return "";
    int depth = 1;
    size_t b2 = b1 + 1;
    while (b2 < json.size() && depth > 0) {
      if (json[b2] == '[') ++depth;
      if (json[b2] == ']') --depth;
      ++b2;
    }
    return json.substr(b1 + 1, b2 - b1 - 2);
  }
};

}  // namespace show_master
