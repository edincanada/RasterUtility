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

# Third-party components

Fetched at immutable revisions in `cmake/Dependencies.cmake`:

- libwebp 1.6.0: BSD-3-Clause; https://github.com/webmproject/libwebp/blob/v1.6.0/COPYING
- LunaSVG 3.5.0: MIT; https://github.com/sammycage/lunasvg/blob/v3.5.0/LICENSE
- PlutoVG: MIT, pinned by LunaSVG's git submodule; https://github.com/sammycage/plutovg
- stb_image: MIT or public domain; https://github.com/nothings/stb/blob/master/LICENSE
- stb_image_resize2: MIT or public domain; https://github.com/nothings/stb_image_resize/blob/main/LICENSE
- Catch2 3.16.1 (tests only): BSL-1.0; https://github.com/catchorg/Catch2/blob/v3.16.1/LICENSE.txt

Keep the upstream license texts when redistributing these dependencies. The install rules include license copies.
