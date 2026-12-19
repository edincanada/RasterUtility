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

#pragma once
#include <rasterutility/raster_utility.hpp>
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <utility>

namespace test {
inline rasterutility::Image solid(rasterutility::Size size, std::uint8_t r = 220, std::uint8_t g = 80,
                                 std::uint8_t b = 30, std::uint8_t a = 255) {
    rasterutility::Image image(size);
    for (std::size_t i = 0; i < image.pixels().size(); i += 4) {
        image.pixels()[i] = r; image.pixels()[i + 1] = g;
        image.pixels()[i + 2] = b; image.pixels()[i + 3] = a;
    }
    return image;
}
template<class F> void error(rasterutility::ErrorCode code, F&& action) {
    try { std::forward<F>(action)(); FAIL("Expected rasterutility::Error"); }
    catch (const rasterutility::Error& exception) { REQUIRE(exception.code() == code); REQUIRE_FALSE(std::string(exception.what()).empty()); }
}
inline bool same_pixels(const rasterutility::Image& a, const rasterutility::Image& b) {
    return a.size() == b.size() && std::ranges::equal(a.pixels(), b.pixels());
}
} // namespace test
