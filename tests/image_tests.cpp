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
#include "test_support.hpp"
#include <array>

using namespace rasterutility;

TEST_CASE("Image owns an exact RGBA buffer and copies independently", "[image]") {
    std::array<std::uint8_t, 4> rgba{1, 2, 3, 4};
    Image image({1, 1}, rgba);
    rgba[0] = 9;
    REQUIRE(image.pixels()[0] == 1);
    auto copy = image;
    copy.pixels()[0] = 8;
    REQUIRE(image.pixels()[0] == 1);
    REQUIRE(Image({2, 3}).pixels().size() == 24);
}

TEST_CASE("Image rejects invalid dimensions and buffer lengths", "[image]") {
    for (auto size : {Size{0, 1}, Size{1, 0}, Size{16'384, 1}, Size{1, 16'384}})
        test::error(ErrorCode::invalid_argument, [&] { Image image(size); });
    test::error(ErrorCode::invalid_argument, [] { Image image({1, 1}, std::span<const std::uint8_t>{}); });
}

TEST_CASE("Image moves preserve data and moved-from images reject processing", "[image]") {
    auto original = test::solid({2, 1});
    auto moved = std::move(original);
    REQUIRE(moved.pixels()[0] == 220);
    REQUIRE(original.size() == Size{0, 0});
    test::error(ErrorCode::invalid_argument, [&] { (void)resize(original, {1, 1}); });
    original = std::move(moved);
    REQUIRE(original.size() == Size{2, 1});
    auto* self = &original;
    original = std::move(*self);
    REQUIRE(original.pixels()[0] == 220);
}
