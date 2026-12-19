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
#include <cmath>
#include <numeric>

namespace rasterutility {
namespace {
bool prefers_minimum(CropPreference preference) {
    switch (preference) {
    case CropPreference::minimize_width:
    case CropPreference::minimize_height: return true;
    case CropPreference::maximize_width:
    case CropPreference::maximize_height:
    case CropPreference::balanced: return false;
    }
    throw Error(ErrorCode::invalid_argument, "Unknown crop preference.");
}

bool valid_anchor(double value) { return std::isfinite(value) && value >= 0.0 && value <= 1.0; }

std::uint64_t area_at_scale(AspectRatio ratio, std::uint32_t scale) {
    return (std::uint64_t{ratio.width} * scale) * (std::uint64_t{ratio.height} * scale);
}

std::uint32_t minimum_scale(AspectRatio ratio, std::uint32_t maximum, std::uint64_t area) {
    // All candidates fit the source, so even their area products fit uint64_t.
    std::uint32_t low = 1;
    while (low < maximum) {
        const auto middle = low + (maximum - low) / 2;
        if (area_at_scale(ratio, middle) >= area) maximum = middle;
        else low = middle + 1;
    }
    return low;
}

std::uint32_t offset(std::uint32_t margin, double anchor) {
    return static_cast<std::uint32_t>(std::floor(static_cast<double>(margin) * anchor + 0.5));
}
} // namespace

Rect plan_crop(Size source, const CropOptions& options) {
    if (source.width == 0 || source.height == 0 || options.ratio.width == 0 || options.ratio.height == 0 ||
        options.minimum_area == 0 || !valid_anchor(options.anchor.x) || !valid_anchor(options.anchor.y))
        throw Error(ErrorCode::invalid_argument, "Crop dimensions, ratio and minimum area must be positive; anchors must be finite in [0,1].");
    const bool minimum = prefers_minimum(options.preference);
    const auto divisor = std::gcd(options.ratio.width, options.ratio.height);
    const AspectRatio ratio{options.ratio.width / divisor, options.ratio.height / divisor};
    const auto maximum = std::min(source.width / ratio.width, source.height / ratio.height);
    if (maximum == 0 || area_at_scale(ratio, maximum) < options.minimum_area)
        throw Error(ErrorCode::infeasible_crop, "No exact integer crop fits the source and minimum area.");
    const auto scale = minimum ? minimum_scale(ratio, maximum, options.minimum_area) : maximum;
    const auto width = ratio.width * scale;
    const auto height = ratio.height * scale;
    return {offset(source.width - width, options.anchor.x), offset(source.height - height, options.anchor.y), width, height};
}

Image crop(const Image& source, Rect rectangle) {
    detail::validate_image(source);
    const auto size = source.size();
    if (rectangle.width == 0 || rectangle.height == 0 || rectangle.x >= size.width || rectangle.y >= size.height ||
        rectangle.width > size.width - rectangle.x || rectangle.height > size.height - rectangle.y)
        throw Error(ErrorCode::invalid_argument, "Crop rectangle must be nonempty and entirely inside the source.");
    Image output({rectangle.width, rectangle.height});
    const auto row_bytes = std::size_t{rectangle.width} * 4;
    for (std::uint32_t row = 0; row < rectangle.height; ++row) {
        const auto from = (std::size_t{rectangle.y + row} * size.width + rectangle.x) * 4;
        std::copy_n(source.pixels().data() + from, row_bytes, output.pixels().data() + std::size_t{row} * row_bytes);
    }
    return output;
}

Image crop_to_aspect(const Image& image, const CropOptions& options) {
    detail::validate_image(image);
    return crop(image, plan_crop(image.size(), options));
}
} // namespace rasterutility
