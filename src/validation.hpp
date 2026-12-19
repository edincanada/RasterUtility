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
#include <limits>

namespace rasterutility {
namespace detail {
inline std::size_t byte_count(Size size) {
    if (size.width == 0 || size.height == 0 || size.width > Image::max_dimension || size.height > Image::max_dimension)
        throw Error(ErrorCode::invalid_argument, "Image dimensions must be between 1 and 16383.");
    const auto bytes = std::uint64_t{size.width} * size.height * 4;
    if (bytes > std::numeric_limits<std::size_t>::max())
        throw Error(ErrorCode::resource_limit, "Image allocation exceeds the addressable size.");
    return static_cast<std::size_t>(bytes);
}

inline void validate_image(const Image& image) {
    if (image.pixels().empty())
        throw Error(ErrorCode::invalid_argument, "Cannot process a moved-from image.");
}

inline void validate_input(std::size_t bytes, ResourceLimits limits) {
    if (bytes == 0)
        throw Error(ErrorCode::invalid_argument, "Input must not be empty.");
    if (bytes > limits.max_input_bytes)
        throw Error(ErrorCode::resource_limit, "Input exceeds the configured byte limit.");
}

inline void validate_limits(Size size, ResourceLimits limits) {
    (void)byte_count(size);
    if (std::uint64_t{size.width} * size.height > limits.max_pixels)
        throw Error(ErrorCode::resource_limit, "Image exceeds the configured pixel limit.");
}
} // namespace detail
} // namespace rasterutility
