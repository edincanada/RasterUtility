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

// Link test doubles against the installed core only. No third-party headers or libraries.
#include <rasterutility/raster_utility.hpp>
#include <array>
#include <iostream>

using namespace rasterutility;
namespace {
class Decoder final : public IImageDecoder {
    Image decode(std::span<const std::uint8_t>, ResourceLimits) const override { return Image({4, 4}); }
};
class Resizer final : public IImageResizer {
    Image resize(const Image&, Size target, ResizeFilter) const override { return Image(target); }
};
class Encoder final : public IWebPEncoder {
    std::vector<std::uint8_t> encode(const Image&, WebPOptions) const override { return {42}; }
};
class Renderer final : public ISvgRenderer {
    Image render(std::string_view, Size target, ResourceLimits) const override { return Image(target); }
};
}
int main() {
    Decoder decoder;
    Resizer resizer;
    Encoder encoder;
    Renderer renderer;
    const std::array<std::uint8_t, 1> input{42};
    auto image = decode(decoder, input);
    auto cropped = crop_to_aspect(image, {{2, 1}, 2});
    if (cropped.size() != Size{4, 2}) return 1;
    auto scaled = resize(resizer, cropped, {2, 1});
    if (scaled.size() != Size{2, 1}) return 2;
    if (encode_webp(encoder, scaled) != std::vector<std::uint8_t>{42}) return 3;
    if (rasterize_svg(renderer, "<svg/>", {3, 2}).size() != Size{3, 2}) return 4;
    try {
        (void)resize(resizer, image, {0, 1});
        return 5;
    } catch (const Error& error) {
        if (error.code() != ErrorCode::invalid_argument) return 6;
    }
    std::cout << "Installed core with custom adapters passed.\n";
}
