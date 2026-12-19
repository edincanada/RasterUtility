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

"""Explicitly regenerate crop manifests and snapshots; never called by normal tests."""
from __future__ import annotations

import argparse
from fractions import Fraction
import hashlib
import html
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
GOLDEN = ROOT / "tests/golden"
SOURCE = (6144, 6144)
DIAGNOSTIC_FIXTURES = ("grid.png", "alpha.png")
ARTWORK_FIXTURES = ("alpine-dawn.webp", "flowing-landscape.webp")

HTML_LICENSE_HEADER = """<!--
Copyright 2026 Ed Arvelaez

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
-->

"""
PHONES = [(720, 1600), (1080, 1920), (1080, 2340), (1080, 2400),
          (1170, 2532), (1179, 2556), (1290, 2796), (1440, 3200)]
TABLETS = [(1536, 2048), (1600, 2560), (1920, 2880)]
PREFERENCES = ["maximize_width", "maximize_height", "minimize_width", "minimize_height", "balanced"]


def candidates(target: tuple[int, int]) -> list[tuple[int, int]]:
    # Independent exhaustive oracle: enumerate widths, with no gcd or scale search.
    tw, th = target
    return [(w, w * th // tw) for w in range(1, SOURCE[0] + 1)
            if w * th % tw == 0 and 0 < w * th // tw <= SOURCE[1]]


def rectangle(target: tuple[int, int], area: int, preference: str, anchor: tuple[Fraction, Fraction]) -> tuple[int, int, int, int] | None:
    choices = [(w, h) for w, h in candidates(target) if w * h >= area]
    if not choices:
        return None
    w, h = choices[0] if preference.startswith("minimize") else choices[-1]
    offsets = [Fraction(margin) * position for margin, position in zip((SOURCE[0] - w, SOURCE[1] - h), anchor)]
    x, y = ((2 * value.numerator + value.denominator) // (2 * value.denominator) for value in offsets)
    return x, y, w, h


def rows() -> list[tuple]:
    result = []
    center = (Fraction(1, 2), Fraction(1, 2))
    for fixture in DIAGNOSTIC_FIXTURES:
        for portrait in PHONES:
            for target in (portrait, portrait[::-1]):
                pixels = target[0] * target[1]
                for label, minimum in [("quarter", (pixels + 3) // 4), ("native", pixels), ("large", pixels * 3 // 2 + 1)]:
                    for preference in PREFERENCES:
                        result.append(make_row(fixture, target, label, minimum, preference, center))
                maximum = candidates(target)[-1]
                for preference in PREFERENCES:
                    result.append(make_row(fixture, target, "impossible", maximum[0] * maximum[1] + 1, preference, center))
        for target in ((1080, 2400), (2400, 1080)):
            for ax, ay in ((0, 0), (1, 0), (0, 1), (1, 1)):
                result.append(make_row(fixture, target, f"corner{ax}{ay}", target[0] * target[1], "balanced", (Fraction(ax), Fraction(ay))))
    # Sample each artwork at every phone/tablet size in both orientations.
    # Rotate preferences and area levels, covering all fifteen pairs per artwork.
    targets = [target for portrait in PHONES + TABLETS for target in (portrait, portrait[::-1])]
    for fixture in ARTWORK_FIXTURES:
        for index, target in enumerate(targets):
            pixels = target[0] * target[1]
            # Always provide a usable, widest centered wallpaper for this viewport.
            result.append(make_row(fixture, target, "wallpaper", 1, "balanced", center))
            levels = [("quarter", (pixels + 3) // 4), ("native", pixels), ("large", pixels * 3 // 2 + 1)]
            label, minimum = levels[(index // len(PREFERENCES)) % len(levels)]
            result.append(make_row(fixture, target, label, minimum, PREFERENCES[index % len(PREFERENCES)], center))
    return result


def make_row(fixture: str, target: tuple[int, int], label: str, area: int, preference: str, anchor: tuple[Fraction, Fraction]) -> tuple:
    expected = rectangle(target, area, preference, anchor)
    name = Path(fixture).stem
    identity = f"{name}_{target[0]}x{target[1]}_{label}_{preference}"
    reference = "-" if expected is None else f"{name}_{target[0]}x{target[1]}_crop{'_'.join(map(str, expected))}.webp"
    return (identity, fixture, *target, area, preference, *(str(float(a)) for a in anchor),
            *(expected or (0, 0, 0, 0)), reference, "infeasible" if expected is None else "ok")


def write_manifest(entries: list[tuple]) -> None:
    GOLDEN.mkdir(parents=True, exist_ok=True)
    header = "# id fixture target_width target_height minimum_area preference anchor_x anchor_y crop_x crop_y crop_width crop_height golden result\n"
    (GOLDEN / "cases.tsv").write_text(header + "".join("\t".join(map(str, row)) + "\n" for row in entries), encoding="utf-8", newline="\n")


def write_gallery(entries: list[tuple]) -> None:
    cards = []
    seen = set()
    # Artwork appears first so the gallery is also useful for choosing wallpapers.
    for row in sorted(entries, key=lambda row: row[1] not in ARTWORK_FIXTURES):
        reference = row[-2]
        if reference == "-" or reference in seen:
            continue
        seen.add(reference)
        caption = f"{row[1]} → {row[2]}×{row[3]} · crop {row[10]}×{row[11]} at ({row[8]},{row[9]})"
        cards.append(f'<figure><a href="expected/{reference}"><img loading="lazy" src="expected/{reference}" alt="{html.escape(caption)}"></a><figcaption>{html.escape(caption)}</figcaption></figure>')
    source_links = " · ".join(f'<a href="sources/{name}">{html.escape(Path(name).stem.replace("-", " ").title())}</a>'
                              for name in ARTWORK_FIXTURES + DIAGNOSTIC_FIXTURES)
    page = '<!doctype html><html lang="en"><meta charset="utf-8"><title>RasterUtility wallpapers and golden images</title><style>body{font:15px system-ui;margin:24px;background:#f3f4f6;color:#18212f}main{display:flex;flex-wrap:wrap;gap:16px}figure{margin:0;padding:12px;background:white;width:210px}img{width:210px;height:240px;object-fit:contain;background:repeating-conic-gradient(#ddd 0% 25%,white 0% 50%) 0/16px 16px}figcaption{margin-top:8px;overflow-wrap:anywhere}</style><h1>Wallpapers and golden crops</h1><p>All four sources are exactly 6144×6144. Artistic wallpapers appear first, followed by the diagnostic charts. Each card opens the full-resolution phone or tablet output. The manifest lists the exact crop options.</p><p>' + source_links + '</p><main>' + "\n".join(cards) + "</main></html>\n"
    (GOLDEN / "index.html").write_text(HTML_LICENSE_HEADER + page, encoding="utf-8", newline="\n")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--renderer", type=Path, help="Explicit snapshot-maintenance executable; omit to prepare only the manifest/gallery.")
    parser.add_argument("--missing-only", action="store_true", help="Add missing snapshots while preserving existing fixtures and references.")
    args = parser.parse_args()
    entries = rows()
    write_manifest(entries)
    write_gallery(entries)
    unique = len({row[-2] for row in entries if row[-2] != "-"})
    print(f"Prepared {len(entries)} cases and {unique} unique references.", flush=True)
    if args.renderer:
        command = [str(args.renderer.resolve()), str(GOLDEN)]
        if args.missing_only:
            command.append("--missing-only")
        subprocess.run(command, check=True)
        paths = [GOLDEN / "cases.tsv", *(GOLDEN / "sources" / name for name in DIAGNOSTIC_FIXTURES + ARTWORK_FIXTURES),
                 GOLDEN / "artwork/generation-prompts.json", *sorted((GOLDEN / "artwork/originals").glob("*.png")),
                 *(GOLDEN / "expected" / name for name in sorted({r[-2] for r in entries if r[-2] != "-"}))]
        hashes = {p.relative_to(GOLDEN).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
        (GOLDEN / "sha256.json").write_text(json.dumps(hashes, indent=2) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
