"""Compile the native sampler and compare it with independent deployed-JS fixtures."""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", help="path to g++ (defaults to CXX, PATH, or the bootstrapped native toolchain)")
    args = parser.parse_args()
    compiler = args.cxx or os.environ.get("CXX") or shutil.which("g++")
    if not compiler:
        candidate = ROOT.parent / "toolchain/w64devkit/bin/g++.exe"
        if candidate.is_file():
            compiler = str(candidate)
    if not compiler:
        parser.error("g++ is required; pass --cxx or run native/light/bootstrap.ps1")
    compiler = shutil.which(compiler) or compiler
    if not Path(compiler).is_file():
        parser.error("compiler not found: " + compiler)
    compiler = str(Path(compiler).resolve())
    env = os.environ.copy()
    env["PATH"] = str(Path(compiler).parent) + os.pathsep + env.get("PATH", "")
    fixture = json.loads((HERE / "menu-replay-reference.json").read_text(encoding="utf-8"))
    source = ROOT / "native/classic-ui/replay/leaderboard-replay-v1.json"
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    assert digest == fixture["provenance"]["assetSha256"], "Replay fixture was captured from a different dataset"
    expected = [(frame["time"], rider) for frame in fixture["frames"] for rider in frame["riders"]]
    expected += [(sample["time"], sample["result"]) for corner in fixture["corners"] for sample in corner["samples"]]
    request = "".join(f"{time!r} {rider['index']}\n" for time, rider in expected)
    with tempfile.TemporaryDirectory(prefix="retrocycles-menu-replay-") as temporary:
        executable = Path(temporary) / ("menu_replay.exe" if os.name == "nt" else "menu_replay")
        subprocess.run([compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", "-pedantic",
                        str(HERE / "menu_replay.cpp"), "-o", str(executable)], env=env, cwd=ROOT, check=True)
        result = subprocess.run([str(executable)], input=request, capture_output=True, text=True,
                                env=env, cwd=ROOT, timeout=60)
        if result.returncode:
            print(result.stdout, end="")
            print(result.stderr, end="")
            result.check_returncode()
    actual = [line.split() for line in result.stdout.splitlines() if line.startswith("S ")]
    assert len(actual) == len(expected), f"Expected {len(expected)} samples, received {len(actual)}"
    worst = 0.0
    for fields, (time, rider) in zip(actual, expected):
        label = f"time={time}, rider={rider['index']}"
        assert int(fields[2]) == rider["index"] and float(fields[1]) == time, label + ": fixture order"
        assert bool(int(fields[3])) == rider["visible"], label + ": visibility"
        if not rider["visible"]:
            assert len(fields) == 4, label + ": absent rider emitted geometry"
            continue
        assert bool(int(fields[4])) == rider["alive"], label + ": alive state"
        assert int(fields[8]) == rider["segmentCount"], label + ": segment count"
        pairs = [(fields[5], rider["headTime"]), (fields[6], rider["head"][0]),
                 (fields[7], rider["head"][1]), (fields[9], rider["trailLength"]),
                 (fields[10], rider["tail"][0]), (fields[11], rider["tail"][1])]
        for found, target in pairs:
            error = abs(float(found) - target)
            assert math.isfinite(error) and error <= 1e-7, f"{label}: {found} != {target} (error {error})"
            worst = max(worst, error)
    for line in result.stdout.splitlines():
        if not line.startswith("S "):
            print(line)
    print(f"PASS {len(expected)} independent website samples, absolute tolerance 1e-7, largest numeric error {worst:.3g}")
    print("Timing is informational and has no machine-dependent pass threshold.")


if __name__ == "__main__":
    main()
