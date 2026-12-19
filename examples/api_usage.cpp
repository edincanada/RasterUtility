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
    try {
        const adapters::SvgRenderer renderer;
        const adapters::ImageResizer resizer;
        const adapters::WebPEncoder encoder;
        const adapters::ImageDecoder decoder;
        // Each operation can independently use a supplied or application-defined adapter.
        auto source = rasterize_svg(renderer,
            "<svg width='320' height='240'><rect width='320' height='240' fill='blue'/></svg>", {320, 240});
        CropOptions options{.ratio = {1, 1}, .minimum_area = 64ULL * 64};
        const auto rectangle = plan_crop(source.size(), options);
        auto result = resize(resizer, crop_to_aspect(source, options), {64, 64});
        auto decoded = decode(decoder, encode_webp(encoder, result));
        if (decoded.size() != result.size() || !std::ranges::equal(decoded.pixels(), result.pixels())) return 1;
        std::cout << "Crop: " << rectangle.width << 'x' << rectangle.height
                  << "; lossless output: " << decoded.size().width << 'x' << decoded.size().height << '\n';
        return 0;
    } catch (const Error& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
