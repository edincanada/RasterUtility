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

#include "golden_support.hpp"
#include "test_support.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <set>

namespace {
using namespace rasterutility;

bool selected_pixels_match(const Image& source, const Image& actual, Rect expected) {
    if (actual.size() != Size{expected.width, expected.height}) return false;
    const auto row_bytes = std::size_t{expected.width} * 4;
    for (std::uint32_t row = 0; row < expected.height; ++row) {
        const auto source_offset = (std::size_t{expected.y + row} * source.size().width + expected.x) * 4;
        if (std::memcmp(actual.pixels().data() + std::size_t{row} * row_bytes,
                        source.pixels().data() + source_offset, row_bytes) != 0) return false;
    }
    return true;
}

void write_failure(const golden::Case& entry, const Image& actual, const Image& expected) {
    const std::filesystem::path folder = std::filesystem::path(RASTERUTILITY_GOLDEN_FAILURES) / entry.id;
    std::filesystem::create_directories(folder);
    save_webp(actual, folder / "actual.webp", {.effort = 0});
    save_webp(expected, folder / "expected.webp", {.effort = 0});
    Image difference(actual.size());
    std::uint64_t changed = 0;
    unsigned maximum_delta = 0;
    for (std::size_t offset = 0; offset < actual.pixels().size(); offset += 4) {
        bool different = false;
        for (unsigned channel = 0; channel < 4; ++channel) {
            const auto delta = static_cast<unsigned>(std::abs(int(actual.pixels()[offset + channel]) - int(expected.pixels()[offset + channel])));
            maximum_delta = std::max(maximum_delta, delta);
            different |= delta != 0;
            // Alpha differences are also visible in the RGB difference image.
            if (channel < 3) difference.pixels()[offset + channel] = static_cast<std::uint8_t>(std::min(255U, delta * 8));
            else if (delta != 0) difference.pixels()[offset] = 255;
        }
        difference.pixels()[offset + 3] = 255;
        changed += different;
    }
    save_webp(difference, folder / "difference.webp", {.effort = 0});
    std::ofstream report(folder / "comparison.txt");
    report << entry.id << "\nReference: " << entry.reference << "\nDifferent pixels: " << changed
           << "\nMaximum channel difference: " << maximum_delta << '\n';
}
void check_goldens(bool artwork) {
    const std::filesystem::path root = RASTERUTILITY_GOLDEN_ROOT;
    const auto cases = golden::read_cases(root);
    REQUIRE(cases.size() == 744);
    const unsigned expected_successful = artwork ? 88 : 496;
    golden::SourceCache sources(root);
    std::set<std::string> references;
    unsigned successful = 0, rejected = 0, written_failures = 0;
    for (const auto& entry : cases) {
        const bool diagnostic = entry.fixture == "grid.png" || entry.fixture == "alpha.png";
        if (diagnostic == artwork) continue;
        INFO("Golden case: " << entry.id << "; minimum source area: " << entry.options.minimum_area);
        if (entry.infeasible) {
            test::error(ErrorCode::infeasible_crop, [&] { (void)crop_to_aspect(sources.get(entry.fixture), entry.options); });
            ++rejected;
            continue;
        }
        const auto& source = sources.get(entry.fixture);
        REQUIRE(source.size() == golden::source_size);
        REQUIRE(plan_crop(source.size(), entry.options) == entry.expected);
        const auto cropped = crop_to_aspect(source, entry.options);
        REQUIRE(selected_pixels_match(source, cropped, entry.expected));
        const auto resized = resize(cropped, entry.target);
        const auto actual = decode(encode_webp(resized, {.effort = 0}));
        const auto expected = load_image(root / "expected" / entry.reference);
        REQUIRE(actual.size() == entry.target);
        REQUIRE(expected.size() == entry.target);
        const bool equal = std::memcmp(actual.pixels().data(), expected.pixels().data(), actual.pixels().size()) == 0;
        if (!equal && written_failures++ < 12) write_failure(entry, actual, expected);
        CHECK(equal);
        references.insert(entry.reference);
        if (++successful % (artwork ? 4 : 32) == 0)
            std::cout << (artwork ? "Artistic wallpapers: " : "Diagnostic goldens: ") << successful << '/' << expected_successful << '\n' << std::flush;
    }
    REQUIRE(successful == expected_successful);
    REQUIRE(rejected == (artwork ? 0 : 160));
    REQUIRE(references.size() == (artwork ? 60 : 144));
}
} // namespace

TEST_CASE("Large diagnostic phone crops match checked-in golden images", "[integration][golden][diagnostic]") {
    check_goldens(false);
}

TEST_CASE("Artistic phone and tablet wallpapers match checked-in golden images", "[integration][golden][artwork]") {
    check_goldens(true);
}
