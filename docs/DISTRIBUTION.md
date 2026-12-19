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

# Binary and source distribution

RasterUtility offers two distributions with the same C++20 API and image behavior:

| Distribution | Contents | Consumer responsibility |
| --- | --- | --- |
| STATIC | One `rasterutility.lib` or `librasterutility.a` containing the core, default adapters, stb, WebP, SharpYUV, LunaSVG and PlutoVG implementation objects. Public headers, CMake packages and backend licenses are included. | Link the archive using a compatible C++ toolchain and system runtime. No imaging dependency packages are required. |
| SHARED | `rasterutility.dll` plus its import library, `librasterutility.so`, or `librasterutility.dylib`; core headers and CMake package. Contains image storage, cropping, validation, bounded file operations and the four adapter interfaces. | Implement the interfaces used by the application and pass them explicitly. Deploy the shared library. |
| AdapterSources (optional with SHARED) | Default adapter `.cpp` files, a private validation header, `adapters.hpp`, and a CMake build helper. No third-party sources, headers or compiled libraries. | Supply and manage WebP, LunaSVG/PlutoVG and stb dependencies, then compile these adapter sources in the consumer build. |

“No dependencies” for the shared core means no third-party imaging libraries. Both distributions still use the target platform's C/C++ runtime and operating system. The STATIC target carries system thread/math/dynamic-loader link flags where needed. The bundled archive does not isolate or rename upstream symbols; linking other copies of the same backends can increase size or cause symbol/version conflicts. Use the SHARED interfaces when the application must control or share its backends.

`RasterUtility::RasterUtility` and `RasterUtility::Core` remain available. In STATIC builds, both select the complete bundled archive. `RasterUtility::Adapters` and `find_package(RasterUtilityAdapters)` also remain available; in STATIC packages the adapter target refers to that same archive. All existing interface and convenience overloads keep their signatures. In SHARED builds convenience overloads are compiled from the optional adapter sources, alongside the consumer's dependencies.

## Build and package

```sh
# Complete bundled static distribution, tests and examples.
python scripts/dev.py configure --preset release
python scripts/dev.py build --preset release
python scripts/verify_packages.py --build-dir build/release --build-type Release

# Shared core, plus locally compiled default adapters for integration tests.
python scripts/dev.py configure --preset release-shared
python scripts/dev.py build --preset release-shared
python scripts/verify_packages.py --build-dir build/release-shared --build-type Release

# Offline shared core only: no backend or test dependency downloads.
python scripts/dev.py configure --preset core
python scripts/dev.py build --preset core
python scripts/dev.py package --preset core
```

Set `-DRASTERUTILITY_DISTRIBUTION=STATIC` or `SHARED` when using CMake directly. `BUILD_SHARED_LIBS` does not override this explicit choice or change private backend build types. The legacy `RASTERUTILITY_BUILD_ADAPTERS` option controls local adapter compilation in SHARED builds; STATIC always includes default adapters. Disable both `RASTERUTILITY_BUILD_TESTS` and `RASTERUTILITY_BUILD_INTEGRATION_TESTS`, plus examples and adapters, for a dependency-free SHARED configure. Core unit tests alone require Catch2.

CPack creates `RasterUtility-0.1.0-<system>-<architecture>-Release-STATIC.zip` or `...-SHARED.zip`. The shared build also produces `RasterUtility-0.1.0-AdapterSources.zip`, which is independent of platform and architecture. iOS binary names distinguish device and simulator. Packages contain revision/version metadata; set `RASTERUTILITY_SOURCE_COMMIT` for local release builds (CI supplies `GITHUB_SHA`).

`verify_packages.py` inspects package contents and builds consumers from extracted packages in separate prefixes. It runs custom adapters against the core; STATIC additionally verifies that changing a backend archive refreshes the bundle, and links the single archive directly without imported backend targets. SHARED compiles the distributed adapter sources against dependencies owned by the consumer, then runs the original image pipeline. Mobile checks pass `--build-only` with the target toolchain arguments and establish compile/link compatibility.

For directory installs use `python scripts/dev.py install --preset release` or `release-shared`. Use fresh prefixes when changing variants; installation does not remove old libraries. STATIC and SHARED packages define the same CMake target names and should be consumed from separate prefixes. Do not load both variants into one application.

## Consume the static bundle

Extract the STATIC package and set `CMAKE_PREFIX_PATH` to that directory:

```cmake
find_package(RasterUtility 0.1 CONFIG REQUIRED)
add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE RasterUtility::RasterUtility)
```

Include `<rasterutility/adapters.hpp>` for calls such as `decode(bytes)`, `resize(image, size)` and `rasterize_svg(svg, size)`. Only one library archive is needed. Existing consumers can continue finding `RasterUtilityAdapters` and linking `RasterUtility::Adapters`.

Without CMake, add `include/`, enable C++20 and link `lib/rasterutility.lib` or `lib/librasterutility.a` plus the toolchain's normal system/runtime libraries. No WebP, LunaSVG, PlutoVG, SharpYUV or stb include paths or libraries are required.

## Consume the shared core with application adapters

```cmake
find_package(RasterUtility 0.1 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE RasterUtility::Core)
```

Include `<rasterutility/raster_utility.hpp>` and implement `IImageDecoder`, `IImageResizer`, `IWebPEncoder` and/or `ISvgRenderer` as needed. Call `decode(my_decoder, bytes)` or `resize(my_resizer, image, size)`. Cropping and image storage need no adapters. Follow the [interface contracts](API.md#adapter-interfaces-and-explicit-injection), including limits before allocation, RGBA ownership, filter behavior, SVG fitting, WebP options, errors and concurrency.

## Compile the optional default adapters

Extract AdapterSources into the same prefix as SHARED, or add both prefixes to `CMAKE_PREFIX_PATH`. Your project obtains its own dependencies before calling the helper:

```cmake
find_package(RasterUtilityAdapters 0.1 CONFIG REQUIRED)

# These packages are selected and installed by your project.
find_package(WebP CONFIG REQUIRED)
find_package(lunasvg CONFIG REQUIRED)
find_path(STB_INCLUDE_DIR stb_image.h REQUIRED)
find_path(STB_RESIZE_INCLUDE_DIR stb_image_resize2.h REQUIRED)

rasterutility_add_default_adapters(my_adapters
    WEBP_TARGET WebP::webp
    LUNASVG_TARGET lunasvg::lunasvg
    STB_INCLUDE_DIR "${STB_INCLUDE_DIR}"
    STB_RESIZE_INCLUDE_DIR "${STB_RESIZE_INCLUDE_DIR}")
target_link_libraries(my_app PRIVATE RasterUtility::Adapters)
```

The helper compiles a consumer-owned static target `my_adapters` and defines the compatibility alias `RasterUtility::Adapters`. It never calls FetchContent or find_package for a backend and accepts other dependency target names. Your targets must supply their transitive link requirements. Configure LunaSVG with `LUNASVG_DISABLE_LOAD_SYSTEM_FONTS=ON` and `LUNASVG_DISABLE_EXTERNAL_RESOURCES=ON` to retain the documented headless behavior. The pinned revisions in `THIRD_PARTY_NOTICES.md` are the tested implementations; alternative versions may change output. The source-only package includes no upstream code or backend binaries. The consumer handles backend licenses and deployment.

`tests/consumer/Backends.cmake` demonstrates dependency management in an independent consumer. For source integration, `add_subdirectory(path/to/RasterUtility)` exposes the same library targets; select the distribution before adding the directory. Adapter sources can also be compiled manually using their local validation header and the public RasterUtility headers.

## Tests and supported platforms

`rasterutility_tests` contains core unit tests using custom adapters. `rasterutility_integration_tests` separately owns codec/pipeline fixtures and links the provided default implementations. `rasterutility_golden_tests` checks unchanged diagnostic and artwork reference images. Catch2 and all test/backing libraries are private to these build targets and are never installed. SHARED integration tests build default adapters locally without adding dependencies to the shared core.

Both distributions support Windows, Linux, macOS, Android ARM64/x86_64 (API 24+) and iOS ARM64 device/simulator (iOS 15+). Append `-shared` to the existing desktop or mobile preset for the shared variant. Mobile presets disable both test targets and examples. Android uses the NDK and a consistent libc++ selection. iOS uses the selected Xcode SDK. Match architecture, compiler ABI, configuration and C++ runtime across the core, adapters and application. Local bundled builds were verified with Clang 20 and MSVC 19.44; MSVC 19.51 currently hits an upstream PlutoVG optimizer error (see VALIDATION.md). This C++ API uses STL values and exceptions and is not a stable cross-toolchain C ABI.

Windows DLL consumers receive `RASTERUTILITY_SHARED` through the exported target; manual consumers must define it. Deploy `bin/rasterutility.dll` beside the executable or on PATH. Linux/macOS consumers must deploy the library and configure their runtime search paths. iOS applications must embed and sign the shared dylib under the application's normal Xcode signing process; these unsigned SDK archives do not provide application signing, Swift/JNI bindings, or an XCFramework. Build verification alone does not establish device runtime behavior.

For cross compilation, `verify_install.py --build-only` adds package prefixes to `CMAKE_FIND_ROOT_PATH`; extra `--cmake-arg=-DNAME=VALUE` arguments select the toolchain, ABI and SDK. `verify_packages.py` forwards the same arguments. Dependency source overrides such as `FETCHCONTENT_SOURCE_DIR_WEBP` allow disconnected builds using checkouts at the pinned revisions, including LunaSVG's populated PlutoVG submodule.

## CI and publication to the release repository

`.github/workflows/ci.yml` builds and tests both distributions on Windows, Linux and macOS, checks offline shared-core builds, enforces coverage, and cross-compiles/packages/links both variants for both Android ABIs and both iOS targets. The source helper is exercised by relocated shared consumers. CI uploads binary packages and the optional adapter-source archive.

`.github/workflows/release.yml` runs the entire CI workflow for a `v<major>.<minor>.<patch>` tag, then validates all fourteen binary packages plus AdapterSources. `scripts/prepare_release.py` rejects missing variants/platforms, duplicate binaries, Debug builds, mismatched versions/revisions and differing adapter-source contents. It writes `release-manifest.json` and `SHA256SUMS`. Publication creates a draft in the configured release repository and uploads validated assets. `verify_release.py` checks the hosted inventory, downloads every asset and compares its hash before publication; it then verifies the published state and inventory.

Configure the source repository variable `RASTERUTILITY_RELEASE_REPOSITORY` as `owner/release-repository` and secret `RASTERUTILITY_RELEASE_TOKEN` as a token allowed to create releases and upload assets there. The destination must already exist and have an initial commit. The tag version must match `project(... VERSION ...)`. The upload step alone receives the destination credential. The workflow can also be dispatched against an existing version tag. Existing published tags are not overwritten; a failed draft can be inspected before retrying.

Local builds and validation do not publish anything. See [VALIDATION.md](../VALIDATION.md) for observed checks and remaining hosted/device verification.
