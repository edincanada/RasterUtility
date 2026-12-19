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

# RasterUtility

Read the [API reference](docs/API.md) ([offline HTML](docs/API.html)) and [binary distribution guide](docs/DISTRIBUTION.md). The library supports a self-contained static archive, a shared core with consumer-defined adapters, and source integration.

A C++20 image library distributed as either one static archive containing all default backends, or a shared core with adapter interfaces and optional default adapter sources. Encoded output is always WebP, with a lossless default. Built with CMake 4; tested with Catch2.

Design boundaries and the TDD workflow are described in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

```cpp
#include <rasterutility/adapters.hpp>
using namespace rasterutility;

auto source = load_image("photo.png");
CropOptions options{
    .ratio = {16, 9},
    .minimum_area = 640ULL * 360,
    .preference = CropPreference::maximize_width,
    .anchor = {0.5, 0.5}
};
auto cropped = crop_to_aspect(source, options);
auto thumbnail = resize(cropped, {640, 360});
save_webp(thumbnail, "thumbnail.webp", {.compression = 20, .effort = 4});

auto icon = rasterize_svg_file("icon.svg", {256, 256});
save_webp(icon, "icon.webp"); // Lossless, including alpha and hidden RGB values.
```

## Build and test

Requirements: CMake 4.x, a C++20 compiler, Ninja, Git, and Python 3.10+. The default configure fetches immutable adapter and test dependency revisions from GitHub. Dependencies build from source for the selected platform; no desktop binaries are used for mobile builds.

```sh
python scripts/dev.py configure --preset debug
python scripts/dev.py build --preset debug
python scripts/dev.py test --preset debug
```

Use `python3` if that is your Python executable. On Windows the script discovers Visual Studio's C++ tools, bundled CMake/Ninja and LLVM, and initializes the compiler environment. Install Visual Studio's Desktop development with C++ workload. On Linux/macOS use GCC/Clang or Xcode Command Line Tools, with CMake 4 and Ninja on PATH.

`test` includes the golden-image integrations: four **6144×6144** sources (two diagnostic charts and two artistic wallpapers), eight phone resolutions and three tablet sizes, portrait/landscape, all crop preferences and multiple minimum areas. Run the goldens with `python scripts/dev.py integration --preset debug`, just the artworks with `python scripts/dev.py artwork --preset debug`, or fast units with `python scripts/dev.py unit --preset debug`. The [golden test guide](tests/golden/README.md) documents the matrix and strict comparisons; the [wallpaper gallery](tests/golden/index.html) shows the usable crops and [artwork provenance](tests/golden/artwork/README.md) records generated master dimensions and prompts.

The same commands run in CI and in VS Code's **Tasks: Run Task**, including **RasterUtility: Unit tests**. Use `release` in place of `debug` for an optimized build. Plain CMake also works from an initialized compiler shell:

```sh
cmake --preset debug
cmake --build --preset debug --parallel
ctest --preset debug
```

## Crop contract

`plan_crop` computes a rectangle without allocating image storage. `crop` copies a chosen rectangle; `crop_to_aspect` does both. Coordinates start at the top left. Inputs are never modified, and cropping never resizes or pads an image.

- `ratio` is an exact positive integer width:height pair; `16:9` and `32:18` are equivalent.
- `minimum_area` is an inclusive count of source pixels, not a percentage or output resolution. It must be positive.
- The reduced ratio `p:q` permits only dimensions `p*k` by `q*k` for positive integer `k`. A crop can therefore leave a few extra rows/columns unused. If no such crop fits and meets the area, `ErrorCode::infeasible_crop` is thrown.
- `anchor` controls position within unused space: `{0,0}` is top left, `{0.5,0.5}` is centered, and `{1,1}` is bottom right. Values must be finite and in `[0,1]`. Offsets round to the nearest pixel; exact half-pixel ties move toward the right/bottom. Opposing margins of a centered crop differ by at most one pixel.

| Preference | Rule |
| --- | --- |
| `maximize_width` | Largest feasible crop. |
| `maximize_height` | Largest feasible crop. |
| `minimize_width` | Smallest feasible crop satisfying minimum area. |
| `minimize_height` | Smallest feasible crop satisfying minimum area. |
| `balanced` | Largest feasible crop, centered by default to distribute discarded pixels on opposing sides. An explicit anchor overrides centering. |

With an exact fixed ratio, width and height scale together. Maximizing either maximizes both; minimizing either minimizes both. The balanced rule follows the agreed largest-crop-and-centered-position interpretation. Width-wise and height-wise discarded totals cannot in general be made equal at a fixed ratio; position balances opposing margins, rather than changing the size to force equal totals.

For example, a `100x100` source cropped to `16:9` yields `96x54`, centered at `(2,23)`. With a `2:1` ratio, minimum area `19` and a minimizing preference, the result is `8x4`: `6x3` would contain only 18 pixels.

The planner uses reduced integer ratios and an overflow-safe integer binary search, including at the full `uint32_t` geometry range. Actual image storage has the WebP dimension limits below.

## Pixel and codec behavior

`Image` owns contiguous, row-major RGBA8 pixels in sRGB with straight alpha. Construct it from a `Size` and a byte span, or allocate zero-initialized transparent pixels with `Image(size)`. Dimensions remain fixed; `pixels()` provides mutable samples without exposing a resizable buffer. Copies own independent storage; moved-from images can be assigned or destroyed and are rejected by image operations.

- Input decoding: still PNG, JPEG, BMP, TGA and WebP, detected from content. PNG higher bit depths convert to 8-bit. Animated WebP and other image formats are rejected.
- Output encoding: WebP only. `.compression = 0` selects genuine lossless encoding; `1..100` selects lossy quality `100 - compression`. Increasing compression permits more loss, but does not guarantee monotonically smaller files. `.effort = 0..6` independently controls encoder work. Lossy alpha remains lossless.
- `resize` produces exactly the target dimensions, including when that changes aspect ratio. Filters: automatic (Catmull-Rom upsampling, Mitchell downsampling), box, triangle, Catmull-Rom and Mitchell. Colors are filtered in linear light and weighted by alpha to avoid transparent color fringes. Equal-size resizing returns an independent exact copy.
- SVG rendering uses the requested viewport and honors `viewBox`/`preserveAspectRatio`. When the SVG has no viewBox, its intrinsic dimensions supply one. Static paths, shapes, fills, gradients and clipping are supported through LunaSVG. Scripts, animation and SVG filters are outside the renderer's supported features. External file resources and automatic system font loading are disabled for consistent headless/mobile behavior; use outlined text for portable artwork.
- Metadata, EXIF orientation and ICC profiles are not applied or retained; callers supply correctly oriented sRGB content. This library does not perform content-aware face/object selection.
- File APIs use `std::filesystem::path`, including native Unicode paths. `save_webp` replaces/truncates the destination after encoding completes; it does not create parent directories or provide atomic replacement.

Every image dimension must be `1..16383`, matching WebP's maximum. Decoding and SVG rendering default to a 64 MiB input limit and 64 megapixel output limit, checked before pixel allocation. `ResourceLimits` lets a caller lower or raise those budgets within the dimension limit. These budgets bound input bytes and destination pixels; they do not bound SVG rendering time or all intermediate allocations.

Invalid arguments, impossible crops, decoding/encoding/rendering failures, resource limits and file errors use `rasterutility::Error` with a stable `ErrorCode`. Allocation failures from C++ containers may propagate `std::bad_alloc`. All temporary backend allocations are owned by RAII objects. Operations use independent local state; shared images must not be mutated while another thread reads them.

## Coverage

Install Clang/AppleClang and the matching `llvm-cov` and `llvm-profdata`, then run:

```sh
python scripts/dev.py configure --preset coverage
python scripts/dev.py coverage --preset coverage
```

On Windows the script selects `coverage-windows` with clang-cl. Reports are under `build/coverage/coverage/` (or `build/coverage-windows/coverage/`): `html/index.html`, `summary.txt`, `coverage.json` and `coverage.lcov`. The coverage target runs the core unit and fast backend integration executables, regenerates profiles, and enforces at least **90% line** and **80% branch** coverage of library code and its public header. Golden integrations run separately in the desktop test jobs. Third-party code, test code and the stb implementation translation unit are excluded. The CI coverage job uploads the reports even if the gate fails.

Tests exercise exact crop geometry against exhaustive independently enumerated candidates, integer boundaries, alpha/gamma behavior, every input format, lossless RGBA preservation, compression endpoints, SVG fitting, corrupt input, resource limits, file paths and concurrent end-to-end calls. Tests were written and run against initial failing implementations before the operations were implemented; new behavior should follow the same red/green/refactor cycle.

## Platforms

| Platform | Configuration |
| --- | --- |
| Windows | Native `debug`/`release`, MSVC or Clang with MSVC runtime. |
| Linux | Native `debug`/`release`, GCC or Clang. |
| macOS | Native `debug`/`release`, AppleClang. |
| Android | `android-arm64` and `android-x64`; NDK toolchain, API 24+, static libc++. |
| iOS | `ios-arm64` device and `ios-simulator` ARM64; Xcode SDK, deployment target 15+. |

Set `ANDROID_NDK_HOME` to your NDK directory, then:

```sh
python scripts/dev.py configure --preset android-arm64
python scripts/dev.py build --preset android-arm64
python scripts/dev.py install --preset android-arm64
```

On a Mac with full Xcode selected:

```sh
python scripts/dev.py configure --preset ios-arm64
python scripts/dev.py build --preset ios-arm64
python scripts/dev.py install --preset ios-arm64
```

Repeat with `ios-simulator` for an ARM64 simulator library. Both variants are available by appending `-shared` to any platform preset. Static mobile presets compile the library and bundled dependencies; shared mobile presets compile only the core. They do not run tests on a device. Tests run on the three desktop CI hosts. CI additionally cross-compiles both Android ABIs and both iOS variants. A successful cross-build establishes compile/link compatibility, not device runtime verification. See [VALIDATION.md](VALIDATION.md) for what was actually verified in this checkout.

For Android, link the CMake target into your application's native/JNI library; use one consistent libc++ choice throughout the app. For iOS, link into an Objective-C++/C++ application target with the same SDK/architecture. Neither a JNI/Swift API nor an XCFramework is generated by this project.

When consuming an installed mobile package through a cross-compiling toolchain, add its prefix to both `CMAKE_PREFIX_PATH` and `CMAKE_FIND_ROOT_PATH`. The package verification script supplies both. Android and iOS CI jobs link relocated consumers for both variants without executing them. Shared iOS libraries must be embedded and signed by the consuming application.

## Consume the library

In a source build:

```cmake
cmake_minimum_required(VERSION 4.0)
project(MyApp LANGUAGES CXX)
add_subdirectory(path/to/RasterUtility)
add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE RasterUtility::Adapters)
```

For an installed package:

```sh
python scripts/dev.py install --preset debug
python scripts/verify_install.py --prefix build/install/debug
```

Then configure your application with `-DCMAKE_PREFIX_PATH=/path/to/install/prefix` and:

```cmake
find_package(RasterUtilityAdapters 0.1 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE RasterUtility::Adapters)
```

The STATIC install contains one bundled archive, public headers, CMake packages and backend licenses. No imaging dependency packages are needed by the consumer. The shared option contains only the core binary and interfaces; default adapters are optional source code compiled against dependencies selected by the application. Match architecture, compiler ABI, runtime and Debug/Release configuration. See the [distribution guide](docs/DISTRIBUTION.md) for both integration examples.

For disconnected builds, prepopulate dependencies or set CMake's standard `FETCHCONTENT_SOURCE_DIR_WEBP`, `FETCHCONTENT_SOURCE_DIR_LUNASVG`, `FETCHCONTENT_SOURCE_DIR_STB`, `FETCHCONTENT_SOURCE_DIR_STB_RESIZE` and (for tests) `FETCHCONTENT_SOURCE_DIR_CATCH2` to checkouts at the pinned revisions. Keep LunaSVG's PlutoVG submodule populated. Dependency revisions and licenses are recorded in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Distribution options and release artifacts

`release` builds STATIC; `release-shared` builds SHARED. The existing API signatures and default image behavior are preserved. `RasterUtility::RasterUtility` and `RasterUtility::Core` select the chosen variant; `RasterUtility::Adapters` selects the bundled implementations in STATIC builds or locally compiled source adapters in SHARED builds.

`python scripts/dev.py configure --preset core` followed by `python scripts/dev.py build --preset core` builds the shared core offline without third-party downloads. Core operations take an adapter argument, for example `resize(my_resizer, image, {256, 256})`. See the [interface contracts](docs/API.md#adapter-interfaces-and-explicit-injection).

```sh
python scripts/dev.py configure --preset release
python scripts/dev.py build --preset release
python scripts/verify_packages.py --build-dir build/release --build-type Release

python scripts/dev.py configure --preset release-shared
python scripts/dev.py build --preset release-shared
python scripts/verify_packages.py --build-dir build/release-shared --build-type Release
```

CPack produces `*-STATIC.zip`, `*-SHARED.zip` and the optional platform-independent `RasterUtility-0.1.0-AdapterSources.zip`. Verify STATIC and SHARED from separate prefixes. Core unit tests, backend integration tests, and image goldens have separate executable targets. Shared integration tests compile the same default sources delivered to consumers.

CI builds both variants on every supported platform and tests relocated consumers. The release workflow gates publication on the complete CI, validates the complete platform/variant matrix, writes revision metadata and checksums, and publishes to the configured release repository. Configure `RASTERUTILITY_RELEASE_REPOSITORY` and `RASTERUTILITY_RELEASE_TOKEN` as described in the [distribution guide](docs/DISTRIBUTION.md#ci-and-publication-to-the-release-repository). [VALIDATION.md](VALIDATION.md) distinguishes local checks from hosted CI and device execution.

## Branch workflow

Start most features and fixes from the latest `develop` on a `feature/...` or `fix/...` branch. Rebase the topic branch onto the latest `develop` before integration. Integrate by fast-forward and push `develop` to `origin` so its history stays linear.
