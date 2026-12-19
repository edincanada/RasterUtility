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

"""Check the committed manifest, image inventory, dimensions and SHA-256 fingerprints."""
import hashlib
import json
import struct

from generate_goldens import GOLDEN, SOURCE, DIAGNOSTIC_FIXTURES, ARTWORK_FIXTURES, rows


def image_dimensions(path):
    header = path.read_bytes()[:32]
    if header[:8] == b"\x89PNG\r\n\x1a\n":
        return struct.unpack_from(">II", header, 16)
    # Our exact, lossless, metadata-free WebP sources have a VP8L header.
    if header[:4] == b"RIFF" and header[8:12] == b"WEBP" and header[12:16] == b"VP8L" and header[20] == 0x2f:
        bits = struct.unpack_from("<I", header, 21)[0]
        return (bits & 0x3fff) + 1, ((bits >> 14) & 0x3fff) + 1
    raise SystemExit(f"Unexpected source image format: {path.name}")


def main() -> None:
    entries = rows()
    expected_rows = ["\t".join(map(str, row)) for row in entries]
    actual_rows = [line for line in (GOLDEN / "cases.tsv").read_text(encoding="utf-8").splitlines() if line and not line.startswith("#")]
    if actual_rows != expected_rows:
        raise SystemExit("Golden manifest differs from the independent crop oracle; review and explicitly regenerate it.")
    required = {"cases.tsv", "artwork/generation-prompts.json"}
    required.update("sources/" + name for name in DIAGNOSTIC_FIXTURES + ARTWORK_FIXTURES)
    required.update("artwork/originals/" + name.replace(".webp", ".png") for name in ARTWORK_FIXTURES)
    required.update("expected/" + row[-2] for row in entries if row[-2] != "-")
    hashes = json.loads((GOLDEN / "sha256.json").read_text(encoding="utf-8"))
    if set(hashes) != required:
        raise SystemExit("Golden hash inventory does not match the manifest.")
    images = {p.relative_to(GOLDEN).as_posix() for p in (GOLDEN / "expected").glob("*.webp")}
    if images != {p for p in required if p.startswith("expected/")}:
        raise SystemExit("Golden image directory contains missing or unexpected references.")
    for name, expected in hashes.items():
        path = GOLDEN / name
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != expected:
            raise SystemExit(f"Golden asset is missing or has changed: {name}")
    for name in DIAGNOSTIC_FIXTURES + ARTWORK_FIXTURES:
        if image_dimensions(GOLDEN / "sources" / name) != SOURCE:
            raise SystemExit(f"Source must be {SOURCE[0]} by {SOURCE[1]} pixels: {name}")
    print(f"Verified 4 full-size sources, {len(images)} golden WebPs and {len(entries)} manifest cases.")


if __name__ == "__main__":
    main()
