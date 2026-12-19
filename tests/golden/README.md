<!--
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

# Large-image golden integration tests

All four source images are **6144 × 6144 pixels** (37,748,736 pixels each):

- `sources/grid.png`: opaque coordinate gradient, offset grid lines, diagonal and distinct corner markers.
- `sources/alpha.png`: the same spatial detail with 0/64/128/192/255 alpha bands, including nonzero RGB beneath fully transparent pixels.
- `sources/alpine-dawn.webp`: an artistic mountain-and-lake wallpaper.
- `sources/flowing-landscape.webp`: an abstract dune/silk wallpaper.

The original two charts and their 144 references are preserved. The artistic sources were generated with built-in image generation and upscaled from retained 1254×1254 masters to 6144×6144 using this library. See [artwork provenance and prompts](artwork/README.md). Open [index.html](index.html) for all 204 unique references, with wallpapers shown first.

## Matrix

Each resolution is tested in portrait and with its dimensions swapped for landscape:

| Portrait pixels | Representative coverage |
| --- | --- |
| 720 × 1600 | HD+ 20:9 Android |
| 1080 × 1920 | Full HD 16:9 |
| 1080 × 2340 | FHD+ 19.5:9, including Galaxy S24 |
| 1080 × 2400 | FHD+ 20:9 Android |
| 1170 × 2532 | iPhone 12/13 |
| 1179 × 2556 | iPhone 14 Pro/15 |
| 1290 × 2796 | iPhone 14 Pro Max/15 Pro Max |
| 1440 × 3200 | QHD+ 20:9, including Galaxy S20 |

These are representative common native-pixel sizes, not a claim about a current worldwide market-share ranking or CSS viewport sizes. Manufacturer references: [Apple comparison](https://www.apple.com/iphone/compare/?modelList=iphone-13%2Ciphone-15-pro-max%2Ciphone-15), [iPhone 15 specifications](https://support.apple.com/en-gb/111831), [iPhone 15 Pro Max specifications](https://support.apple.com/en-us/111828), [Galaxy S24 specifications](https://www.samsung.com/in/business/smartphones/galaxy-s/galaxy-s24-sm-s921bzyqins/), [Galaxy S20 specifications](https://www.samsungmobilepress.com/media-assets/galaxy_s20?tab=specs).

For **each diagnostic chart × resolution × orientation × preference**, three minimum source-pixel areas are exercised: `ceil(phone_pixels / 4)`, `phone_pixels`, and `floor(phone_pixels * 1.5) + 1`. The extra pixel checks inclusive area thresholds and integer ratio rounding. The minimum modes cover resizing a smaller crop up to the target as well as resizing a larger crop down. Maximum modes retain the largest valid source rectangle.

All five preferences are included. They remain separate cases even where the exact-ratio contract makes their pixels identical. Shared references deduplicate identical output, not cases.

- **480** complete matrix cases.
- **16** additional top-left/top-right/bottom-left/bottom-right anchor cases.
- **160** impossible-area cases, one pixel above the largest feasible crop, covering every preference, resolution, orientation and source.
- **656** diagnostic cases, **496** successful image comparisons, **144** distinct diagnostic WebPs.

Each artistic source additionally has a centered, largest crop and a preference/minimum-area variant for every phone viewport above and for tablet sizes **1536×2048**, **1600×2560** and **1920×2880**, each in both orientations. The variants cover all fifteen preference/area-level pairs per artwork. This adds **88 artistic cases** and **60 unique artistic references**, including a usable centered wallpaper at every size.

Overall: **744 scenarios**, **584 successful image comparisons**, **160 expected rejections**, and **204 unique reference WebPs**. Geometry and pixel comparisons are identical for the diagnostic and artistic groups.

## What is checked

1. An independent Python oracle exhaustively enumerates source widths and integral matching heights. It selects a feasible rectangle without calling the C++ planner or reproducing its gcd/scale binary search.
2. The Catch2 integration test compares the planner's complete rectangle with the saved oracle result.
3. Every row of `crop_to_aspect` is compared byte-for-byte with that exact region of the source image.
4. The crop is resized to the actual phone width and height using the automatic filter, encoded as lossless WebP, decoded, and compared with the stored golden's RGBA pixels, with **zero tolerance**.
5. Impossible constraints must produce `ErrorCode::infeasible_crop`.

The snapshot maintenance tool uses oracle rectangles and its own row copier to bootstrap references, then uses the pinned production resampler and encoder. Thus geometry and pixel selection have an independent oracle; the resized references are regression snapshots, not a second independent resampling implementation. Comparison uses decoded pixels rather than encoder bitstream identity. Floating-point contraction is disabled for the stb adapter to support deterministic resampling across compiler targets.

Normal runs only read the source/reference files. A separate integrity check validates the oracle manifest, exact asset inventory, SHA-256 fingerprints and source dimensions. Missing or changed references fail instead of being recreated. Metadata uses LF line endings, enforced by the generator and `.gitattributes`, so fingerprints survive cross-platform checkouts. One source is retained at a time, and CTest runs the large-image case serially to bound memory use.

## Run

```sh
python scripts/dev.py build --preset debug
python scripts/dev.py integration --preset debug
```

`python scripts/dev.py test --preset debug` runs units and both golden groups. `unit` runs only the fast unit suite; `artwork` runs the artistic group and asset integrity checks. VS Code exposes **RasterUtility: Golden image integration tests** and **RasterUtility: Artistic wallpaper tests**. Desktop CI runs the full suite on Windows, Linux and macOS. Coverage collection continues to use the fast unit suite; its totals exclude test code and fixture maintenance tools.

The original diagnostic group took about **8 minutes 33 seconds** in the verified Windows Debug run. Use the fast `unit` command during short edit/test cycles, or an optimized `release` build for the complete large-image suite. Diagnostic and artistic groups each run serially with their own 15-minute timeout.

On a mismatch, up to twelve case directories under `build/<preset>/golden-failures/` contain `actual.webp`, `expected.webp`, `difference.webp` (8× amplified, with alpha differences shown in red), and `comparison.txt`. CI uploads these on failure. The Catch2 message includes the exact case and minimum area. Goldens do not change.

## Deliberate baseline maintenance

```sh
python scripts/dev.py build --preset debug --target rasterutility_update_goldens
python scripts/generate_goldens.py --renderer build/debug/rasterutility_update_goldens
python scripts/verify_goldens.py
```

On Windows append `.exe` to the renderer path. This explicit command rewrites diagnostic sources, manifest, references, gallery and fingerprints, retaining imported artwork sources. Add `--missing-only` to preserve all existing sources/references and create only missing snapshots. Review the gallery and file changes before accepting an update; remove obsolete references if changing the matrix. Neither CI nor test targets invoke the maintenance tool. Equivalent snapshots generated by a different encoder may have different file fingerprints despite equal decoded pixels; ordinary test runs never regenerate fingerprints.
