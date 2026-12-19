# Copyright 2026 Ed Arvelaez
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""Run Catch2 and produce coverage for RasterUtility's code (excluding dependency code)."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, action="append", required=True)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--llvm-cov", required=True)
    parser.add_argument("--llvm-profdata", required=True)
    parser.add_argument("--minimum-lines", type=float, default=90.0)
    parser.add_argument("--minimum-branches", type=float, default=80.0)
    args = parser.parse_args()
    output = args.output.resolve()
    raw = output / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    for profile in raw.glob("*.profraw"):
        profile.unlink()
    env = dict(os.environ, LLVM_PROFILE_FILE=str(raw / "%m-%p.profraw"))
    for binary in args.binary:
        subprocess.run([str(binary.resolve()), "--order", "rand", "--rng-seed", "125893", "--reporter", "compact"], env=env, check=True)
    profiles = sorted(raw.glob("*.profraw"))
    if not profiles:
        raise SystemExit("No LLVM coverage profiles were produced.")
    profile_data = output / "coverage.profdata"
    subprocess.run([args.llvm_profdata, "merge", "-sparse", *map(str, profiles), "-o", str(profile_data)], check=True)
    sources = sorted((args.source / "src").glob("*.cpp"))
    sources += sorted((args.source / "src").glob("*.hpp"))
    sources += sorted(p for p in (args.source / "adapters/default").glob("*.cpp") if p.name != "stb.cpp")
    sources += sorted((args.source / "include").rglob("*.hpp"))
    objects = [arg for binary in args.binary[1:] for arg in ("-object", str(binary.resolve()))]
    common = [str(args.binary[0].resolve()), *objects, "-instr-profile=" + str(profile_data), *map(str, sources)]
    export = subprocess.check_output([args.llvm_cov, "export", *common], text=True)
    (output / "coverage.json").write_text(export, encoding="utf-8")
    report = subprocess.check_output([args.llvm_cov, "report", *common], text=True)
    (output / "summary.txt").write_text(report, encoding="utf-8")
    print(report)
    with (output / "coverage.lcov").open("w", encoding="utf-8") as stream:
        subprocess.run([args.llvm_cov, "export", "-format=lcov", *common], stdout=stream, check=True)
    subprocess.run([args.llvm_cov, "show", "-format=html", "-output-dir=" + str(output / "html"),
                    "-show-branches=count", *common], check=True)
    totals = json.loads(export)["data"][0]["totals"]
    for metric, minimum in [("lines", args.minimum_lines), ("branches", args.minimum_branches)]:
        percent = totals[metric]["percent"]
        if percent < minimum:
            raise SystemExit(f"{metric} coverage {percent:.2f}% is below the {minimum:.2f}% requirement.")


if __name__ == "__main__":
    main()
