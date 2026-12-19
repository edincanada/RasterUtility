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

"""Require the complete platform/variant matrix before assembling release assets."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import zipfile


PLATFORMS = {
    ("Windows", "x64"), ("Linux", "x64"), ("Darwin", "arm64"),
    ("Android", "arm64"), ("Android", "x64"),
    ("iOS-device", "arm64"), ("iOS-simulator", "arm64"),
}


def architecture(value):
    return {"AMD64": "x64", "x86_64": "x64", "aarch64": "arm64"}.get(value, value)


def validate(packages, tag, commit):
    version = tag.removeprefix("v")
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("Release tag must be v<major>.<minor>.<patch>")
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise ValueError("Release requires the full source commit")
    found, assets = {}, {}
    for path in sorted(packages):
        with zipfile.ZipFile(path) as archive:
            manifests = [n for n in archive.namelist() if n.endswith(("/RasterUtility/distribution.json", "/RasterUtility/adapter-sources.json"))]
            if len(manifests) != 1:
                raise ValueError(f"Missing or ambiguous distribution metadata: {path}")
            metadata = json.loads(archive.read(manifests[0]))
            # ZIP timestamps vary between platform jobs; compare logical source contents.
            contents = hashlib.sha256()
            for name in sorted(n for n in archive.namelist() if not n.endswith("/")):
                contents.update(name.encode() + b"\0" + archive.read(name) + b"\0")
            content_digest = contents.hexdigest()
        if metadata["version"] != version or metadata["source_commit"] != commit:
            raise ValueError(f"Version or source commit mismatch: {path}")
        kind = metadata["distribution"]
        if kind == "AdapterSources":
            key = ("AdapterSources",)
            if (metadata["system"], metadata["architecture"], metadata["configuration"]) != ("Any", "Any", "Source"):
                raise ValueError(f"Invalid source package metadata: {path}")
        else:
            key = (metadata["system"], architecture(metadata["architecture"]), kind)
            if metadata["configuration"] != "Release":
                raise ValueError(f"Release contains non-Release binaries: {path}")
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if key in found:
            # Identical source packages can be uploaded by several platform jobs.
            if kind != "AdapterSources" or found[key][2] != content_digest:
                raise ValueError(f"Duplicate or inconsistent distribution: {path}")
            continue
        if path.name in assets:
            raise ValueError(f"Conflicting asset name: {path.name}")
        found[key] = (path, digest, content_digest)
        assets[path.name] = (path, digest, metadata)
    expected = {(system, arch, kind) for system, arch in PLATFORMS for kind in ("STATIC", "SHARED")}
    expected.add(("AdapterSources",))
    if set(found) != expected:
        raise ValueError(f"Incomplete release matrix. Missing: {sorted(expected - set(found))}; unexpected: {sorted(set(found) - expected)}")
    return assets


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--source-commit", required=True)
    args = parser.parse_args()
    assets = validate(args.input.rglob("*.zip"), args.tag, args.source_commit)
    if args.output.exists() and any(args.output.iterdir()):
        raise SystemExit("Release output must be an empty directory")
    args.output.mkdir(parents=True, exist_ok=True)
    manifest = {"tag": args.tag, "source_commit": args.source_commit, "assets": []}
    for name, (path, digest, metadata) in sorted(assets.items()):
        shutil.copyfile(path, args.output / name)
        manifest["assets"].append({"name": name, "sha256": digest, **metadata})
    manifest_path = args.output / "release-manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8", newline="\n")
    checksums = [(name, digest) for name, (_, digest, _) in assets.items()]
    checksums.append((manifest_path.name, hashlib.sha256(manifest_path.read_bytes()).hexdigest()))
    (args.output / "SHA256SUMS").write_text("".join(f"{digest}  {name}\n" for name, digest in sorted(checksums)), encoding="utf-8", newline="\n")
    print(f"Complete release validated: {len(assets)} packages at {args.output}")


if __name__ == "__main__":
    main()
