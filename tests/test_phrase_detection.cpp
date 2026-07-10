// Test phrase detection accuracy against synthetic fixtures with known structure.
// Run: cpm test (or make test)
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

// Minimal JSON value extraction (no external lib needed)
static float json_float(const std::string& json, const std::string& key) {
  auto pos = json.find("\"" + key + "\"");
  if (pos == std::string::npos) return 0;
  pos = json.find(':', pos);
  if (pos == std::string::npos) return 0;
  return std::strtof(json.c_str() + pos + 1, nullptr);
}

static std::vector<float> json_float_array(const std::string& json, const std::string& key) {
  std::vector<float> result;
  auto pos = json.find("\"" + key + "\"");
  if (pos == std::string::npos) return result;
  pos = json.find('[', pos);
  if (pos == std::string::npos) return result;
  auto end = json.find(']', pos);
  std::string arr = json.substr(pos + 1, end - pos - 1);
  const char* p = arr.c_str();
  while (*p) {
    while (*p && (*p == ' ' || *p == ',' || *p == '\n')) p++;
    if (!*p) break;
    char* next;
    float v = std::strtof(p, &next);
    if (next != p) result.push_back(v);
    p = next;
  }
  return result;
}

static std::string read_file(const std::string& path) {
  std::ifstream f(path);
  if (!f) return "";
  return {std::istreambuf_iterator<char>(f), {}};
}

struct TestResult {
  std::string name;
  float bpm_expected, bpm_detected;
  int phrases_matched, phrases_total;
  bool pass;
};

static TestResult run_test(const std::string& fixture_base, float tolerance_sec = 0.5f) {
  std::string mp3 = fixture_base + ".mp3";
  std::string truth_file = fixture_base + ".truth.json";
  std::string json_file = mp3 + ".json";

  // Read ground truth
  std::string truth_str = read_file(truth_file);
  if (truth_str.empty()) return {fixture_base, 0, 0, 0, 0, false};

  float expected_bpm = json_float(truth_str, "bpm");
  float expected_fb = json_float(truth_str, "first_beat");
  float expected_dur = json_float(truth_str, "duration");
  float phrase_sec = json_float(truth_str, "phrase_sec");
  auto expected_phrases = json_float_array(truth_str, "phrase_boundaries");

  // Remove old JSON and scan
  std::remove(json_file.c_str());
  std::string cmd = "./show-master scan " + fixture_base.substr(0, fixture_base.rfind('/')) + " >/dev/null 2>&1";
  std::system(cmd.c_str());

  // Read detected result
  std::string det_str = read_file(json_file);
  if (det_str.empty()) return {fixture_base, expected_bpm, 0, 0, (int)expected_phrases.size(), false};

  float det_bpm = json_float(det_str, "bpm");
  float det_fb = json_float(det_str, "first_beat");
  float det_dur = json_float(det_str, "duration");

  // Build detected phrase grid positions
  std::vector<float> det_positions;
  if (det_bpm > 0) {
    float det_phrase = (240.0f / det_bpm) * 8;
    for (float t = det_fb; t < det_dur; t += det_phrase)
      det_positions.push_back(t);
  }

  // Match expected phrases against detected grid
  int matched = 0;
  for (float ep : expected_phrases) {
    if (ep < 1.0f) { matched++; continue; }  // skip t=0
    float best = 9999;
    for (float dp : det_positions) {
      float d = std::abs(dp - ep);
      if (d < best) best = d;
    }
    if (best <= tolerance_sec) matched++;
  }

  bool pass = (std::abs(det_bpm - expected_bpm) <= 1.0f) &&
              (matched == (int)expected_phrases.size());

  return {fixture_base, expected_bpm, det_bpm, matched, (int)expected_phrases.size(), pass};
}

int main() {
  std::cout << "=== Phrase Detection Test (C++) ===" << std::endl;

  std::vector<std::string> fixtures = {
    "tests/fixtures/synthetic_128bpm",
    "tests/fixtures/synthetic_122bpm",
    "tests/fixtures/synthetic_135bpm",
  };

  int total_pass = 0;
  for (auto& f : fixtures) {
    auto r = run_test(f);
    std::cout << "  " << (r.pass ? "✓" : "✗") << " " << f
              << "  BPM:" << r.bpm_detected << "/" << r.bpm_expected
              << "  phrases:" << r.phrases_matched << "/" << r.phrases_total
              << std::endl;
    if (r.pass) total_pass++;
  }

  std::cout << "\n" << total_pass << "/" << fixtures.size() << " passed" << std::endl;
  // Don't assert-fail yet — this is our baseline to improve against
  return total_pass == (int)fixtures.size() ? 0 : 1;
}
