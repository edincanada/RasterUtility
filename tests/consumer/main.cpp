/*
 * Copyright 2026 Ed Arvelaez
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <rasterutility/adapters.hpp>
#include <algorithm>
#include <iostream>

int main() {
    using namespace rasterutility;
    auto svg = rasterize_svg("<svg width='16' height='9'><rect width='16' height='9' fill='red'/></svg>", {32, 18});
    auto square = crop_to_aspect(svg, {{1, 1}, 64});
    auto resized = resize(square, {8, 8});
    auto decoded = decode(encode_webp(resized));
    if (decoded.size() != Size{8, 8} || !std::ranges::equal(decoded.pixels(), resized.pixels())) return 1;
    std::cout << "Installed RasterUtility consumer passed.\n";
}
