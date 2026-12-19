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

#include "detail.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace rasterutility {


Image::Image(Size size) : size_(size), pixels_(detail::byte_count(size), 0) {}
Image::Image(Size size, std::span<const std::uint8_t> rgba) : size_(size) {
    if (rgba.size() != detail::byte_count(size))
        throw Error(ErrorCode::invalid_argument, "RGBA buffer length does not match the dimensions.");
    pixels_.assign(rgba.begin(), rgba.end());
}
Image::Image(Image&& other) noexcept : size_(std::exchange(other.size_, Size{})), pixels_(std::move(other.pixels_)) {}
Image& Image::operator=(Image&& other) noexcept {
    if (this != &other) {
        size_ = std::exchange(other.size_, Size{});
        pixels_ = std::move(other.pixels_);
    }
    return *this;
}
} // namespace rasterutility
