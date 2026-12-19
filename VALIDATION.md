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

# Validation record

Current STATIC/SHARED distribution architecture, checked locally on Windows:

| Check | Result |
| --- | --- |
| Windows STATIC and SHARED | Clang 20.1.8 Release configure/build passed for both variants. MSVC 19.44 also built and merged the bundled archive, and its relocated CMake/direct-archive consumers ran successfully. MSVC 19.51 built the shared core and its installed custom-adapter consumer ran successfully. Existing public signatures and default backend behavior retained. |
| Full suites for both variants | 28/28 CTest checks passed per variant, including all diagnostic and artwork goldens against unchanged references. Core unit and fast backend integrations are separate executables. |
| Static archive independence | Relocated CMake consumers and a direct-archive consumer compiled, linked and ran with backend discovery disabled. The STATIC ZIP contains exactly one archive and all five backend license texts; no separate backend targets, archives or headers. |
| Incremental static bundling | A backend-archive-only timestamp change rebuilt the merged archive with LLVM ar (Windows and both Android ABIs) and MSVC lib.exe. Relocated consumers then linked successfully; Windows consumers also ran. |
| Shared core independence | DLL import/export inspection found no imaging backend dependency. A custom-adapter consumer linked and ran with backend discovery disabled. |
| Optional adapter sources | Extracted to a separate prefix and compiled by an independent consumer against consumer-owned dependencies; original SVG/crop/resize/WebP pipeline ran successfully. No implementation binaries or upstream headers/sources are in this optional artifact. |
| Offline core | Dependency-disconnected shared-core configure/build passed; no _deps directory was created. Its separate installed consumer compiled, linked and ran. |
| Android ARM64 and x86_64 | STATIC and SHARED Release builds, ZIP inspection and relocated consumer compile/link checks passed for both ABIs with NDK 30, API 24 and static libc++. Direct static-archive linking and consumer-built default adapter sources were checked for both ABIs. No device execution. |
| Adapter source consistency | Windows, Android ARM64 and Android x86_64 source archives have byte-identical file contents, including their platform-independent package metadata. |
| Coverage | Both core and fast backend executable profiles were merged: 97.13% lines, 86.87% branches, 100% functions. Existing 90%/80% gates passed. LLVM reported one mismatched function mapping across the two binaries; the per-file measured totals and gates were produced successfully. |
| Release safeguards | Ten Python tests passed: full matrix acceptance, incomplete/mixed revision/Debug rejection, source consistency, hosted inventory, and downloaded-content checks. Hosted operations were mocked in these tests; no publication occurred. |
| Workflow and documentation checks | Both workflows passed actionlint 1.7.12; Python tooling compiled; checked-in offline HTML matches Markdown. |

MSVC 19.51 /O2 currently raises C1001 inside the unchanged upstream PlutoVG font loader. Clang and MSVC 19.44 static builds passed; the shared core is unaffected. Use the matching MSVC 19.44 compiler/header environment or the validated Clang toolchain when building the bundled backends. This compiler-specific issue is not resolved by archive merging.

Coverage artifacts are in `build/coverage-windows/coverage/`. Remaining uncovered paths include backend ABI/allocation failures, unusual I/O failures, nonfinite SVG dimensions and extreme decoder byte limits. Upstream implementation code is excluded. Pixel/limit/concurrency requirements for custom adapters remain the consumer's responsibility.

CI now configures both variants for every existing desktop/mobile target and reuses that entire gate before release publication. The release workflow validates fourteen platform/variant binaries and one source package, then checks uploaded asset contents before publishing. It requires the documented destination repository variable and token. Hosted CI, Linux/macOS and iOS builds, mobile runtime execution, and live release publication have not been run in this workspace. This supplied directory has no Git metadata; local package source revisions are recorded as `unknown`, which the release assembler deliberately rejects. GitHub builds record `GITHUB_SHA`.

The records below describe earlier architectures and are retained as history.


Dependency inversion validation on December 13, 2026 (Windows, local checks):

| Check | Result |
| --- | --- |
| Split native build | Debug and Release produce separate core and supplied-adapter static libraries. |
| Core without dependencies | Fresh offline Release configure/build passed with adapters, tests and examples disabled; no _deps directory was created. A separate installed consumer using custom adapters compiled, linked and ran. |
| Core tests without supplied adapters | 11 Catch2 cases passed, 62,670 assertions; only Catch2 was provided from an existing checkout. |
| Full Debug image integrations | Asset integrity, diagnostic goldens and artistic goldens passed against unchanged references; initial full CTest run passed 27/27 checks in 817.35 seconds (diagnostics 500.00s, artistic 315.80s). |
| Release unit suite | 25 cases passed. Includes injected adapters, pre-dispatch validation, same-size copies, result size/budget checks, empty encoded output and moved-from adapter results. |
| Coverage of core and supplied adapters | 97.13% lines, 86.87% branches and 100% functions; both configured gates passed. Upstream stb implementations and test code excluded. |
| Component ZIP packaging | Separate Core and Adapters ZIPs produced in Debug and Release. Core contains only its own static library/API and no backend packages; Adapters contains its implementations, backend archives and five upstream license texts, without duplicating Core. |
| Relocated binary consumers | Passed with Core alone and custom test adapters, then with Core and Adapters extracted into separate prefixes. Backend package discovery disabled for the core-only check. |
| Android ARM64 | Both split libraries cross-compiled with NDK 30 / API 24 / static libc++; component ZIPs generated; separate installed custom/supplied-adapter consumers cross-compiled and linked. No device execution. |
| Documentation and tools | Offline HTML regenerated and checked; Python tooling compiled; source and binary consumption instructions, interface contracts, VS Code package tasks and CI updated. |

Coverage artifacts remain under build/coverage-windows/coverage/. Uncovered paths include backend ABI/allocation failures, unusual file I/O failures, nonfinite SVG dimensions and extreme decoder input limits; these were not all forced. The core cannot enforce pre-allocation budgets or codec correctness inside application-defined adapters; those are explicit interface obligations.

Hosted CI, Linux/macOS, iOS and Android x86_64 validation of this rearchitecture remain pending. CI now packages both components for desktop and mobile jobs, verifies relocated desktop packages, and checks a backend-free core build.

Earlier validation records follow; their counts and measurements refer to the previous architecture.


API documentation and binary installation checks on December 13, 2026: generated offline API/distribution HTML matches its Markdown sources; the new in-memory API example compiled and ran in Release, reporting a 240×240 crop and 64×64 lossless output. A Release install under `build/package/windows-x64-release/` was consumed by a separate application that configured, compiled, linked and ran successfully. Its RasterUtility/LunaSVG/WebP exported target files contained no build-machine source paths. These checks did not rerun the image suites because library implementation code was unchanged.

Verified locally on Windows on December 11, 2026. These results describe this checkout, not a hosted CI run.

| Check | Result |
| --- | --- |
| Native configure/build | Debug and Release passed with CMake 4.2.3, Ninja and Clang 20.1.8 targeting the MSVC runtime. |
| Fast Catch2 unit suite | 21 cases passed; 62,830 assertions, including exhaustive crop comparisons. |
| Full Release CTest suite | 24/24 checks passed: 21 unit cases, asset integrity, diagnostic goldens and artistic goldens. |
| Diagnostic goldens | Original 656 scenarios passed: 496 crop/resize/WebP comparisons and 160 infeasible-area rejections; 3,300 Catch2 assertions. All 146 original image files and the original manifest rows remain unchanged. |
| Artistic goldens | 88 cases passed in Release and Debug; 532 assertions per build. Covers eight phone sizes and three tablet sizes in both orientations, centered wallpaper crops and preference/area variants. |
| Golden sources and references | Four 6144×6144 sources (two diagnostic PNGs and two artistic lossless WebPs), 204 distinct reference WebPs, 744 scenarios total. |
| Artwork generation | Built-in image_gen created two 1254×1254 PNG masters. RasterUtility upscaled them to exact 6144×6144 lossless WebP sources. Native masters and complete prompts are retained in tests/golden/artwork/. |
| Golden integrity | All 212 SHA-256 entries verified: sources, references, manifest, prompts and native masters. Source dimensions and exact reference inventory verified. LF metadata and binary Git attributes keep checkouts portable. |
| Deliberate wrong-reference check | Correctly failed the pixel comparison and wrote actual/expected/difference images and a report. The original manifest was restored byte-for-byte and integrity rechecked. |
| LLVM coverage | Passed with clang-cl 20.1.8: 97.55% line, 89.41% branch and 100% function coverage of library sources/public header. |
| Coverage thresholds | 90% lines and 80% branches enforced by the coverage target. |
| Native package installation | Passed; installed libraries, headers, CMake configs and dependency licenses. |
| Separate installed native consumer | Configured, compiled, linked and ran successfully. Exercises SVG, crop, resize, lossless encode and decode. |
| Android ARM64 library | Cross-compiled and installed with NDK 30.0.16248370 / Clang 21, API 24 and static libc++. |
| Separate installed Android ARM64 consumer | Cross-compiled and linked successfully; not executed on a device. |
| Python tooling/preset syntax | Python scripts compiled; CMake preset listing parsed successfully. |

Coverage artifacts: `build/coverage-windows/coverage/summary.txt`, `coverage.json`, `coverage.lcov` and `html/index.html`. Upstream code and tests are excluded from the reported totals. The integer crop implementation has 100% line coverage. Remaining uncovered paths include backend allocation/ABI failures, unusual file seek/read/write failures, extreme decoder input limits and nonfinite SVG dimensions. These paths have explicit error handling but were not all forced in tests; no claim of fault-injection coverage is made.

The full Release suite took **261.92 seconds**: diagnostic goldens 92.17 seconds, artistic goldens 168.29 seconds, with unit cases completing in under a second. The additional Debug artistic run took **348.31 seconds**, plus integrity verification. Both builds compare decoded pixels with zero tolerance against the same references. Release verification reused the existing pinned dependency source checkouts.

The earlier diagnostic-only Debug run took **512.61 seconds**. Coverage was measured after introducing goldens and the floating-point compilation settings: 97.55% lines / 89.41% branches. Library source code did not change for the artwork addition; coverage collection runs the fast units, and the image suites run separately through CTest.

Golden references and the visual gallery are under `tests/golden/`; see [the guide](tests/golden/README.md), [gallery](tests/golden/index.html) and [artwork provenance](tests/golden/artwork/README.md). The independent Python oracle enumerates crop dimensions; the saved resized images are regression snapshots using the pinned resampler. All decoded RGBA comparisons use zero tolerance. The golden suites were verified on Windows here; Linux/macOS execution remains pending hosted CI. The corpus occupies about 177 MiB, including the retained generated masters.

The native library is available under `build/debug/`; an installed package is under `build/install/debug/`. Android output is under `build/android-arm64/` and `build/install/android-arm64/`. The latter includes an ARM64 static archive, not a Windows binary.

Linux, macOS, iOS device/simulator, Android x86_64, MSVC's own compiler and real mobile runtime behavior have not been verified locally. CI definitions cover native tests and installed consumers on Windows/Linux/macOS, the coverage gate on Linux, Android ARM64/x86_64 builds plus installed consumer links, and iOS ARM64 device/simulator builds. The hosted workflow has not been run from this folder.

The confirmed crop interpretation is minimum source-pixel area with no implicit resizing, and largest feasible centered crops for the balanced preference. Opposing margins are balanced; width-wise and height-wise removed totals need not be equal. See the README for exact integer sizing and anchor rounding.
