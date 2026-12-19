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

# Architecture and development

The public API is in `include/rasterutility/raster_utility.hpp`: owned RGBA image values, geometry, options, operations and four abstract interfaces. `RASTERUTILITY_DISTRIBUTION=SHARED` builds only the core with explicit exported API visibility and no imaging dependency. `STATIC` builds one archive containing the core, supplied adapters and all backend objects. `RasterUtility::Core` and `RasterUtility::RasterUtility` select the chosen distribution. `RasterUtility::Adapters` remains a compatibility target. Default backend sources live in `adapters/default/`; their public header remains `include/rasterutility/adapters.hpp`.

| Module | Responsibility |
| --- | --- |
| `image.cpp` | Pixel storage invariants, value semantics and shared resource validation. |
| `crop.cpp` | Pure integer crop planning, followed by independent pixel copying. No codec or filesystem dependency. |
| `operations.cpp` (core) | Input validation, dispatch through caller-supplied interfaces, result validation and file operation orchestration. |
| `io.cpp` (core) | Bounded file input; no codec knowledge. |
| `resize.cpp` (adapters) | Resize-filter selection and the supplied alpha-aware sRGB resampler. |
| `svg.cpp` (adapters) | Supplied SVG parsing, viewport selection, rendering and conversion to straight RGBA. |
| `codec.cpp` (adapters) | Supplied raster input decoding and WebP output encoding. |
| `stb.cpp` (adapters) | One compilation point for the upstream single-header implementations. |
| `default_adapters.cpp` (adapters) | Existing convenience calls delegate to core operations with stateless supplied adapters. |

Processing operations take a const source and return an independently owned result. Backend operations take a const interface reference as their first argument, borrowed only during the call. Four small independent interfaces avoid requiring unused capabilities. There is no global service locator or mutable registry. Backend allocations use RAII, and failures cross the public boundary as typed exceptions. The crop planner can inspect a proposed rectangle before allocating or copying pixels.

Crop sizing is an integer constraint problem. Reducing the ratio by its greatest common divisor yields the exact unit rectangle. Maximum preferences choose the largest scale that fits; minimum preferences binary-search the first scale whose area meets the requirement. Products are evaluated only for rectangles known to fit the source, avoiding overflow even at `uint32_t` dimension limits. Anchor positioning is a separate step.

Core operations depend on interfaces owned by the core; adapter implementations depend on the core and their selected backend libraries. The core never includes adapter or backend headers. It can configure/build offline with adapters and tests disabled. Applications may use the supplied implementations, their own implementations, or a mixture. File I/O is optional: the same pipeline works entirely with in-memory encoded bytes, SVG text and RGBA spans.

Core validation rejects invalid requests before dispatch and checks returned dimensions, image state, decode pixel budgets and empty encoded output. Custom decoders/renderers must enforce limits before allocation; checking the returned image cannot undo an excessive allocation. Interface contracts also cover pixel layout, linear-light alpha-aware resizing, SVG fitting/external resources, WebP options, error reporting and instance concurrency. Pixel-exact golden expectations apply to the supplied adapters.

STATIC and SHARED use separate build/install prefixes and CPack binary components. STATIC flattens the WebP, SharpYUV, LunaSVG and PlutoVG archives into the main archive with the platform librarian; linking a static target to those libraries alone would not embed their members. Explicit archive dependencies ensure backend rebuilds refresh the bundle. No backend headers, targets or archives are installed separately. System runtime link requirements remain public.

SHARED never compiles or links backend implementation objects. Default adapter source code is a separate optional AdapterSources artifact. Its helper accepts consumer-provided dependency targets/include directories and never downloads or discovers backends. Validation helpers are inline private source shared by the core and source adapters; adapters do not call private DLL symbols. Public signatures are unchanged and convenience overloads are retained in the supplied sources.

`rasterutility_tests` links only the selected core API and Catch2. `rasterutility_integration_tests` separately manages codec/image/pipeline fixtures, default adapter implementations and fixture-writer includes. `rasterutility_golden_tests` retains diagnostic/artwork integrations. In SHARED builds the latter two link a local static default-adapter target with its own private backends. None of these targets or dependencies are installed. Coverage merges profiles from the core and fast backend test executables.

`verify_packages.py` inspects archives and tests relocated custom-adapter, direct static-archive and compiled-source-adapter consumers. CI builds both distributions across the existing desktop/mobile matrix and offline shared cores. The release workflow reuses the complete CI gate; `prepare_release.py` requires all platform/variant artifacts with matching version, configuration and revision before producing publication checksums and metadata.

For new behavior:

1. Specify observable input/output or failure behavior in a Catch2 test.
2. Run the focused test and observe it fail for the intended reason.
3. Implement the smallest change that satisfies the behavior.
4. Refactor private helpers while keeping the public contract intact.
5. Run the full suite and coverage gate; run the installed consumer when changing packaging or dependencies.

The original implementation followed this cycle: operation stubs produced nine failing behavior cases, then implementation made the initial suite pass. Additional SVG viewport tests exposed unwanted stretching before its fix. Crop tests use a separate exhaustive enumeration oracle, rather than reproducing the production scale-search algorithm. Test-only image writers generate input fixtures for four decoders. Concurrent tests run independent pipelines and avoid assertions on worker threads.

Coverage includes the library's implementation and public header, excluding upstream implementations and test code. The line and branch gates serve as regression signals; they do not establish that every allocator/backend failure has been forced or that device runtime behavior has been verified. The CI workflow and `scripts/dev.py` use the same build commands available through VS Code tasks.
