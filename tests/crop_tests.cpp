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

#include "test_support.hpp"
#include <cmath>
#include <limits>

using namespace rasterutility;

TEST_CASE("Maximum crop preferences retain the largest exact aspect rectangle", "[crop]") {
    for (auto preference : {CropPreference::maximize_width, CropPreference::maximize_height, CropPreference::balanced}) {
        const CropOptions options{{16, 9}, 1, preference};
        REQUIRE(plan_crop({100, 100}, options) == Rect{2, 23, 96, 54});
        REQUIRE(plan_crop({1920, 1080}, options) == Rect{0, 0, 1920, 1080});
    }
}

TEST_CASE("Minimum crop preferences round up to satisfy the inclusive minimum area", "[crop]") {
    for (auto preference : {CropPreference::minimize_width, CropPreference::minimize_height}) {
        REQUIRE(plan_crop({100, 100}, {{4, 2}, 19, preference}) == Rect{46, 48, 8, 4});
        REQUIRE(plan_crop({100, 100}, {{2, 1}, 18, preference}) == Rect{47, 49, 6, 3});
        REQUIRE(plan_crop({9, 9}, {{1, 1}, 1, preference}) == Rect{4, 4, 1, 1});
    }
}

TEST_CASE("Crop anchors locate rectangles using the available margins", "[crop]") {
    REQUIRE(plan_crop({11, 7}, {{1, 1}, 4, CropPreference::minimize_width, {0, 0}}) == Rect{0, 0, 2, 2});
    REQUIRE(plan_crop({11, 7}, {{1, 1}, 4, CropPreference::minimize_height, {1, 1}}) == Rect{9, 5, 2, 2});
    REQUIRE(plan_crop({11, 7}, {{1, 1}, 4, CropPreference::minimize_width}) == Rect{5, 3, 2, 2});
}

TEST_CASE("Crop rejects impossible constraints rather than silently resizing", "[crop]") {
    test::error(ErrorCode::infeasible_crop, [] { (void)plan_crop({15, 8}, {{16, 9}}); });
    test::error(ErrorCode::infeasible_crop, [] { (void)plan_crop({100, 100}, {{16, 9}, 5185}); });
    test::error(ErrorCode::infeasible_crop, [] { (void)plan_crop({1, 1}, {{1, 1}, UINT64_MAX}); });
    for (auto options : {CropOptions{{0, 1}}, CropOptions{{1, 0}}, CropOptions{{1, 1}, 0},
                         CropOptions{{1, 1}, 1, CropPreference::balanced, {-0.1, 0}},
                         CropOptions{{1, 1}, 1, CropPreference::balanced, {0, 1.1}},
                         CropOptions{{1, 1}, 1, CropPreference::balanced, {NAN, 0}},
                         CropOptions{{1, 1}, 1, static_cast<CropPreference>(99)}})
        test::error(ErrorCode::invalid_argument, [&] { (void)plan_crop({100, 100}, options); });
    test::error(ErrorCode::invalid_argument, [] { (void)plan_crop({0, 10}, {}); });
}

TEST_CASE("Crop geometry remains exact near the uint32 limit", "[crop]") {
    constexpr auto large = UINT32_MAX;
    REQUIRE(plan_crop({large, large}, {{large, large}, UINT64_MAX - 2ULL * large}) == Rect{0, 0, large, large});
    REQUIRE(plan_crop({large, large}, {{1, 1}, std::uint64_t{large} * large, CropPreference::minimize_width}) == Rect{0, 0, large, large});
}

TEST_CASE("Crop copies only selected rows without changing source pixels", "[crop]") {
    Image image({4, 3});
    for (std::size_t i = 0; i < image.pixels().size(); ++i) image.pixels()[i] = static_cast<std::uint8_t>(i);
    auto result = crop(image, {1, 1, 2, 2});
    REQUIRE(result.size() == Size{2, 2});
    REQUIRE(result.pixels()[0] == image.pixels()[20]);
    REQUIRE(result.pixels()[8] == image.pixels()[36]);
    result.pixels()[0] = 255;
    REQUIRE(image.pixels()[20] == 20);
    REQUIRE(test::same_pixels(crop_to_aspect(image, {{4, 3}}), image));
    for (auto rect : {Rect{0, 0, 0, 1}, Rect{0, 0, 1, 0}, Rect{4, 0, 1, 1}, Rect{0, 3, 1, 1},
                     Rect{1, 0, UINT32_MAX, 1}, Rect{0, 1, 1, UINT32_MAX}})
        test::error(ErrorCode::invalid_argument, [&] { (void)crop(image, rect); });
}

TEST_CASE("Exhaustive small crops satisfy ratio area bounds and optimal scale", "[crop][property]") {
    for (std::uint32_t w = 1; w <= 16; ++w) for (std::uint32_t h = 1; h <= 16; ++h)
        for (auto ratio : {AspectRatio{1, 1}, AspectRatio{2, 3}, AspectRatio{4, 2}, AspectRatio{3, 1}})
            for (std::uint64_t area : {1ULL, 7ULL, 25ULL, 100ULL}) {
                std::uint64_t smallest = UINT64_MAX, largest = 0;
                for (std::uint32_t x = 1; x <= w; ++x) for (std::uint32_t y = 1; y <= h; ++y)
                    if (x * ratio.height == y * ratio.width && std::uint64_t{x} * y >= area) {
                        smallest = std::min(smallest, std::uint64_t{x} * y);
                        largest = std::max(largest, std::uint64_t{x} * y);
                    }
                for (auto preference : {CropPreference::maximize_width, CropPreference::maximize_height,
                                        CropPreference::minimize_width, CropPreference::minimize_height, CropPreference::balanced}) {
                    CropOptions options{ratio, area, preference};
                    if (largest == 0) {
                        test::error(ErrorCode::infeasible_crop, [&] { (void)plan_crop({w, h}, options); });
                    } else {
                        auto rect = plan_crop({w, h}, options);
                        REQUIRE(rect.x + rect.width <= w);
                        REQUIRE(rect.y + rect.height <= h);
                        REQUIRE(rect.width * ratio.height == rect.height * ratio.width);
                        const bool minimum = preference == CropPreference::minimize_width || preference == CropPreference::minimize_height;
                        REQUIRE(std::uint64_t{rect.width} * rect.height == (minimum ? smallest : largest));
                    }
                }
            }
}
