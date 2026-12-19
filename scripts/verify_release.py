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

"""Verify hosted release inventory and, before publication, downloaded asset hashes."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repository", required=True)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--assets-dir", type=Path, required=True)
    parser.add_argument("--draft", action="store_true")
    parser.add_argument("--metadata-only", action="store_true")
    args = parser.parse_args()
    release = json.loads(subprocess.check_output([
        "gh", "release", "view", args.tag, "--repo", args.repository, "--json", "url,assets,isDraft"], text=True))
    expected = {p.name: p for p in args.assets_dir.iterdir() if p.is_file()}
    actual = {asset["name"]: asset for asset in release["assets"]}
    if release["isDraft"] != args.draft or set(actual) != set(expected):
        raise SystemExit("Hosted release state or asset inventory differs from validated assets")
    for name, path in expected.items():
        if actual[name]["size"] != path.stat().st_size:
            raise SystemExit(f"Hosted asset size mismatch: {name}")
    if not args.metadata_only:
        with tempfile.TemporaryDirectory(prefix="rasterutility-release-") as directory:
            subprocess.run(["gh", "release", "download", args.tag, "--repo", args.repository, "--dir", directory], check=True)
            for name, path in expected.items():
                downloaded = Path(directory) / name
                if not downloaded.is_file() or hashlib.sha256(downloaded.read_bytes()).digest() != hashlib.sha256(path.read_bytes()).digest():
                    raise SystemExit(f"Hosted asset checksum mismatch: {name}")
    print(f"Verified {len(expected)} hosted assets: {release['url']}")


if __name__ == "__main__":
    main()
