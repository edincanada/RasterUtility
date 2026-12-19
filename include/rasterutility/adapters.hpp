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

namespace rasterutility::adapters {
// Stateless supplied adapters. Instances support concurrent independent calls.
class ImageDecoder final : public IImageDecoder {
public:
    [[nodiscard]] Image decode(std::span<const std::uint8_t> encoded, ResourceLimits limits) const override;
};
class ImageResizer final : public IImageResizer {
public:
    [[nodiscard]] Image resize(const Image& source, Size target, ResizeFilter filter) const override;
};
class WebPEncoder final : public IWebPEncoder {
public:
    [[nodiscard]] std::vector<std::uint8_t> encode(const Image& image, WebPOptions options) const override;
};
class SvgRenderer final : public ISvgRenderer {
public:
    [[nodiscard]] Image render(std::string_view svg, Size target, ResourceLimits limits) const override;
};
} // namespace rasterutility::adapters

namespace rasterutility {
// Optional convenience overloads backed by the supplied adapters.
[[nodiscard]] Image resize(const Image& source, Size target, ResizeFilter filter = ResizeFilter::automatic);
[[nodiscard]] Image decode(std::span<const std::uint8_t> encoded, ResourceLimits limits = {});
[[nodiscard]] Image load_image(const std::filesystem::path& path, ResourceLimits limits = {});
[[nodiscard]] std::vector<std::uint8_t> encode_webp(const Image& image, WebPOptions options = {});
void save_webp(const Image& image, const std::filesystem::path& path, WebPOptions options = {});
[[nodiscard]] Image rasterize_svg(std::string_view svg, Size target, ResourceLimits limits = {});
[[nodiscard]] Image rasterize_svg_file(const std::filesystem::path& path, Size target, ResourceLimits limits = {});
} // namespace rasterutility
