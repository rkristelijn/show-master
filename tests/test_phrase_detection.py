#!/usr/bin/env python3
"""Test phrase detection accuracy against synthetic tracks with known structure.

Run: python3 tests/test_phrase_detection.py
Generate fixtures: python3 tests/generate_fixtures.py
"""
import json
import subprocess
import sys
import os

TOLERANCE_MS = 500  # max drift to count as a match
FIXTURES_DIR = "tests/fixtures"

def find_tests():
    """Find all .truth.json files in fixtures dir."""
    tests = []
    for f in sorted(os.listdir(FIXTURES_DIR)):
        if f.endswith(".truth.json"):
            mp3 = os.path.join(FIXTURES_DIR, f.replace(".truth.json", ".mp3"))
            truth = os.path.join(FIXTURES_DIR, f)
            if os.path.exists(mp3):
                tests.append((mp3, truth))
    return tests

def run_test(mp3_path, truth_path):
    """Run detection on a track and compare against ground truth."""
    with open(truth_path) as f:
        truth = json.load(f)

    json_path = mp3_path + ".json"
    if os.path.exists(json_path):
        os.remove(json_path)

    # Scan
    result = subprocess.run(["./show-master", "scan", os.path.dirname(mp3_path)],
                           capture_output=True, text=True)
    if not os.path.exists(json_path):
        return {"status": "FAIL", "errors": ["scan produced no JSON"]}

    with open(json_path) as f:
        detected = json.load(f)

    errors = []

    # Check BPM
    expected_bpm = truth["bpm"]
    detected_bpm = detected["bpm"]
    bpm_err = abs(detected_bpm - expected_bpm)
    if bpm_err > 1.0:
        errors.append(f"BPM: detected {detected_bpm:.2f}, expected {expected_bpm:.2f} (off by {bpm_err:.2f})")

    # Check phrase boundaries
    # Build list of all detected time markers: cues + phrase grid
    detected_times = [c["pos"] for c in detected.get("cues", [])]
    fb = detected.get("first_beat", 0)
    if detected_bpm > 0:
        bar = 240.0 / detected_bpm
        phrase = bar * 8
        t = fb
        while t < detected.get("duration", truth.get("duration", 300)):
            detected_times.append(t)
            t += phrase

    # Match expected phrase boundaries
    expected_phrases = truth["phrase_boundaries"]
    matched = 0
    missed = []
    for ep in expected_phrases:
        if ep < 1.0:
            matched += 1  # skip time=0, trivial
            continue
        dists = [abs(d - ep) for d in detected_times]
        best = min(dists) if dists else 9999
        if best * 1000 <= TOLERANCE_MS:
            matched += 1
        else:
            missed.append(f"{ep:.1f}s (nearest: {best*1000:.0f}ms)")

    # Check structure cues
    structure_matched = 0
    structure_total = 0
    for exp_cue in truth.get("structure", []):
        structure_total += 1
        found = False
        for det_cue in detected.get("cues", []):
            if det_cue["type"] == exp_cue["type"] and abs(det_cue["pos"] - exp_cue["pos"]) * 1000 <= TOLERANCE_MS:
                found = True
                break
        if found:
            structure_matched += 1
        else:
            errors.append(f"Missing {exp_cue['type']} at {exp_cue['pos']:.1f}s")

    total = len(expected_phrases)
    accuracy = matched / total * 100 if total > 0 else 0

    if missed:
        errors.append(f"Missed {len(missed)}/{total} phrase boundaries: {missed}")

    return {
        "status": "PASS" if not errors else "FAIL",
        "bpm_detected": detected_bpm,
        "bpm_expected": expected_bpm,
        "phrase_accuracy": f"{matched}/{total} ({accuracy:.0f}%)",
        "structure_accuracy": f"{structure_matched}/{structure_total}" if structure_total else "n/a",
        "errors": errors,
    }

if __name__ == "__main__":
    print("=== Phrase Detection Test ===\n")

    tests = find_tests()
    if not tests:
        print("No fixtures found. Run: python3 tests/generate_fixtures.py")
        sys.exit(1)

    all_pass = True
    for mp3_path, truth_path in tests:
        name = os.path.basename(mp3_path)
        print(f"Track: {name}")
        result = run_test(mp3_path, truth_path)
        print(f"  BPM: {result.get('bpm_detected', '?'):.2f} (expected {result.get('bpm_expected', '?')})")
        print(f"  Phrases: {result['phrase_accuracy']}")
        print(f"  Structure cues: {result['structure_accuracy']}")
        if result["errors"]:
            for e in result["errors"]:
                print(f"  ✗ {e}")
        else:
            print(f"  ✓ All checks pass (tolerance: {TOLERANCE_MS}ms)")
        print(f"  Result: {result['status']}\n")
        if result["status"] != "PASS":
            all_pass = False

    sys.exit(0 if all_pass else 1)
