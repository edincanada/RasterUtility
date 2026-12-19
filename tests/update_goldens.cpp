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

// Explicit maintenance tool; never built or executed by a normal test run.
#include "golden_support.hpp"
#include "fixture_writer.hpp"
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>
#include <string_view>

namespace {
using namespace rasterutility;

Image source_chart(bool alpha) {
    const auto [width, height] = golden::source_size;
    Image image(golden::source_size);
    constexpr std::uint8_t opacity[]{0, 64, 128, 192, 255};
    for (std::uint32_t y = 0; y < height; ++y) for (std::uint32_t x = 0; x < width; ++x) {
        const auto offset = (std::size_t{y} * width + x) * 4;
        auto* pixel = image.pixels().data() + offset;
        pixel[0] = static_cast<std::uint8_t>(x * 255 / (width - 1));
        pixel[1] = static_cast<std::uint8_t>(y * 255 / (height - 1));
        pixel[2] = static_cast<std::uint8_t>(32 + ((x / 257 + y / 263) % 2) * 128);
        pixel[3] = alpha ? opacity[(x / 683 + y / 887) % 5] : 255;
        if (x % 257 < 3 || y % 263 < 3) pixel[0] = pixel[1] = pixel[2] = 240;
        if (std::abs(int(x * height) - int(y * width)) < int(width * 8)) {
            pixel[0] = 255; pixel[1] = 32; pixel[2] = 192;
        }
        if ((x < 480 || x >= width - 480) && (y < 480 || y >= height - 480)) {
            pixel[0] = x < 480 ? 255 : 20;
            pixel[1] = y < 480 ? 220 : 30;
            pixel[2] = x < 480 ? 20 : 255;
            if (!alpha) pixel[3] = 255;
        }
    }
    return image;
}

void write_sources(const std::filesystem::path& root, bool missing_only) {
    std::filesystem::create_directories(root / "sources");
    for (bool alpha : {false, true}) {
        const auto path = root / "sources" / (alpha ? "alpha.png" : "grid.png");
        if (missing_only && std::filesystem::exists(path)) continue;
        const auto bytes = test::fixture(source_chart(alpha), test::Format::png);
        std::ofstream output(path, std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        output.close();
        if (!output) throw std::runtime_error("Cannot write golden source fixture.");
    }
}

// Use the independently enumerated rectangle, never the production crop planner/copier.
Image reference_crop(const Image& source, Rect rectangle) {
    Image result({rectangle.width, rectangle.height});
    for (std::uint32_t row = 0; row < rectangle.height; ++row) {
        const auto offset = (std::size_t{rectangle.y + row} * source.size().width + rectangle.x) * 4;
        std::memcpy(result.pixels().data() + std::size_t{row} * rectangle.width * 4,
                    source.pixels().data() + offset, std::size_t{rectangle.width} * 4);
    }
    return result;
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 4 && std::string_view(argv[1]) == "--prepare-artwork") {
            const auto original = load_image(argv[2]);
            save_webp(resize(original, golden::source_size), argv[3], {.effort = 0});
            std::cout << "Prepared " << original.size().width << 'x' << original.size().height << " artwork as "
                      << golden::source_size.width << 'x' << golden::source_size.height << ": " << argv[3] << '\n';
            return 0;
        }
        if (argc != 2 && !(argc == 3 && std::string_view(argv[2]) == "--missing-only")) {
            std::cerr << "Usage: rasterutility_update_goldens golden-directory [--missing-only]\n"
                         "   or: rasterutility_update_goldens --prepare-artwork input-image output.webp\n";
            return 2;
        }
        const bool missing_only = argc == 3;
        const std::filesystem::path root = argv[1];
        const auto cases = golden::read_cases(root);
        write_sources(root, missing_only);
        std::filesystem::create_directories(root / "expected");
        golden::SourceCache sources(root);
        std::set<std::string> completed;
        std::size_t written = 0;
        for (const auto& entry : cases) {
            if (entry.infeasible || !completed.insert(entry.reference).second) continue;
            const auto destination = root / "expected" / entry.reference;
            if (missing_only && std::filesystem::exists(destination)) continue;
            const auto cropped = reference_crop(sources.get(entry.fixture), entry.expected);
            save_webp(resize(cropped, entry.target), destination, {.effort = 0});
            std::cout << "Wrote reference " << ++written << ": " << entry.reference << '\n' << std::flush;
        }
        std::cout << "Reference inventory: " << completed.size() << "; wrote " << written << " for " << cases.size() << " cases.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
