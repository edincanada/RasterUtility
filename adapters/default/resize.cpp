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

#include "validation.hpp"
#include <rasterutility/adapters.hpp>
#include <stb_image_resize2.h>

namespace rasterutility {
namespace {
stbir_filter native_filter(ResizeFilter filter) {
    switch (filter) {
    case ResizeFilter::automatic: return STBIR_FILTER_DEFAULT;
    case ResizeFilter::box: return STBIR_FILTER_BOX;
    case ResizeFilter::triangle: return STBIR_FILTER_TRIANGLE;
    case ResizeFilter::catmull_rom: return STBIR_FILTER_CATMULLROM;
    case ResizeFilter::mitchell: return STBIR_FILTER_MITCHELL;
    }
    throw Error(ErrorCode::invalid_argument, "Unknown resize filter.");
}
} // namespace

Image adapters::ImageResizer::resize(const Image& source, Size target, ResizeFilter filter) const {
    detail::validate_image(source);
    const auto selected_filter = native_filter(filter);
    (void)detail::byte_count(target);
    if (target == source.size()) return source;
    Image output(target);
    const auto size = source.size();
    // sRGB colors are filtered in linear light, with alpha weighting and straight RGBA output.
    if (!stbir_resize(source.pixels().data(), static_cast<int>(size.width), static_cast<int>(size.height), 0,
                      output.pixels().data(), static_cast<int>(target.width), static_cast<int>(target.height), 0,
                      STBIR_RGBA, STBIR_TYPE_UINT8_SRGB, STBIR_EDGE_CLAMP, selected_filter))
        throw Error(ErrorCode::resource_limit, "The image resampler could not allocate working memory.");
    return output;
}
} // namespace rasterutility
