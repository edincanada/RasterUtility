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

# Artistic wallpaper sources

Two additional wallpapers complement the existing diagnostic charts:

- [Alpine dawn](../sources/alpine-dawn.webp): a painterly mountain lake, dawn clouds and reflections, with the mountain group near the center so portrait and landscape crops retain a subject.
- [Flowing landscape](../sources/flowing-landscape.webp): abstract dune/silk contours with calm gradients and broad forms that remain useful in close crops and behind icons.

Both saved sources are **6144×6144**, opaque, lossless WebP files. They were created with the **built-in image_gen tool**. The tool returned **1254×1254 native PNG masters**; RasterUtility's automatic resampler upscaled those masters to the requested dimensions. These are upscaled 6K files, not native 6K generations.

The original masters are retained in `originals/`. Full generation prompts, native dimensions and normalization details are in [generation-prompts.json](generation-prompts.json). Tests never call the image generation service or regenerate these artworks.

## Wallpaper crops

Open [the gallery](../index.html) to browse each full-size crop. Artistic images appear before the charts. Every phone/tablet viewport has a largest centered crop suitable for use as a wallpaper, plus a case that varies the preference and minimum area.

- Eight phone resolutions, each in portrait and landscape.
- Three tablet sizes, each in portrait and landscape: **1536×2048 (4:3)**, **1600×2560 (16:10)** and **1920×2880 (3:2)**.
- **44** centered wallpaper outputs across the two artworks and 22 viewport shapes.
- **44** preference/minimum-area variants, cycling through all five preferences and all three area levels per artwork.
- **60** unique artistic reference WebPs after equivalent crops are deduplicated.

The 88 artistic cases check exact crop geometry, all selected source pixels, final viewport dimensions, and decoded RGBA equality against the stored reference. The existing 656 chart scenarios and their image bytes are preserved.

The artistic suite passed in both Debug and Release on Windows, using the same references with zero pixel tolerance. The full Release suite passed all 24 CTest checks. Details and observed runtimes are in [VALIDATION.md](../../../VALIDATION.md).

## Run or reproduce

```sh
python scripts/dev.py build --preset debug
python scripts/dev.py artwork --preset debug
```

For optimized verification, use the `release` preset. `test` runs units, chart goldens, artistic goldens and integrity checks. `integration` runs both golden groups and integrity checks. Failure images use the same `build/<preset>/golden-failures/` location as the diagnostic suite.

To rebuild a normalized source from its retained master, explicitly build the maintenance tool and run:

```sh
python scripts/dev.py build --preset release --target rasterutility_update_goldens
build/release/rasterutility_update_goldens --prepare-artwork tests/golden/artwork/originals/alpine-dawn.png tests/golden/sources/alpine-dawn.webp
```

Repeat for `flowing-landscape`; append `.exe` to the executable on Windows. Rebaseline affected golden references deliberately after changing a source. To add missing references while preserving existing image files:

```sh
python scripts/generate_goldens.py --renderer build/release/rasterutility_update_goldens --missing-only
python scripts/verify_goldens.py
```
