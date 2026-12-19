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

#include "fixture_writer.hpp"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

namespace test {
std::vector<std::uint8_t> fixture(const rasterutility::Image& image, Format format) {
    std::vector<std::uint8_t> bytes;
    const auto append = [](void* context, void* data, int length) {
        auto& output = *static_cast<std::vector<std::uint8_t>*>(context);
        const auto* first = static_cast<const std::uint8_t*>(data);
        output.insert(output.end(), first, first + length);
    };
    const auto w = static_cast<int>(image.size().width), h = static_cast<int>(image.size().height);
    int result = 0;
    switch (format) {
    case Format::png: result = stbi_write_png_to_func(append, &bytes, w, h, 4, image.pixels().data(), w * 4); break;
    case Format::jpeg: result = stbi_write_jpg_to_func(append, &bytes, w, h, 4, image.pixels().data(), 100); break;
    case Format::bmp: result = stbi_write_bmp_to_func(append, &bytes, w, h, 4, image.pixels().data()); break;
    case Format::tga: result = stbi_write_tga_to_func(append, &bytes, w, h, 4, image.pixels().data()); break;
    }
    if (!result) throw std::runtime_error("Fixture encoding failed.");
    return bytes;
}
} // namespace test
