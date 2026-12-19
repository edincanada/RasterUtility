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
#include <lunasvg.h>
#include <algorithm>
#include <cmath>

namespace rasterutility {
Image adapters::SvgRenderer::render(std::string_view svg, Size target, ResourceLimits limits) const {
    detail::validate_input(svg.size(), limits);
    detail::validate_limits(target, limits);
    if (svg.find('\0') != std::string_view::npos)
        throw Error(ErrorCode::svg_failed, "SVG input must not contain embedded null bytes.");
    auto document = lunasvg::Document::loadFromData(svg.data(), svg.size());
    if (!document) throw Error(ErrorCode::svg_failed, "SVG document could not be parsed.");
    const auto width = document->width(), height = document->height();
    if (!std::isfinite(width) || !std::isfinite(height) || width <= 0 || height <= 0)
        throw Error(ErrorCode::svg_failed, "SVG intrinsic dimensions must be finite and positive.");
    auto root = document->documentElement();
    if (root.getAttribute("viewBox").empty())
        root.setAttribute("viewBox", "0 0 " + std::to_string(width) + " " + std::to_string(height));
    root.setAttribute("width", std::to_string(target.width));
    root.setAttribute("height", std::to_string(target.height));
    auto bitmap = document->renderToBitmap(static_cast<int>(target.width), static_cast<int>(target.height));
    if (bitmap.isNull()) throw Error(ErrorCode::svg_failed, "SVG document could not be rasterized.");
    bitmap.convertToRGBA();
    Image output(target);
    const auto row_bytes = std::size_t{target.width} * 4;
    for (std::uint32_t row = 0; row < target.height; ++row)
        std::copy_n(bitmap.data() + std::size_t{row} * static_cast<std::size_t>(bitmap.stride()), row_bytes,
                    output.pixels().data() + std::size_t{row} * row_bytes);
    return output;
}

} // namespace rasterutility
