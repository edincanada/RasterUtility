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

namespace rasterutility {
Image resize(const Image& source, Size target, ResizeFilter filter) {
    return resize(adapters::ImageResizer{}, source, target, filter);
}
Image decode(std::span<const std::uint8_t> encoded, ResourceLimits limits) {
    return decode(adapters::ImageDecoder{}, encoded, limits);
}
Image load_image(const std::filesystem::path& path, ResourceLimits limits) {
    return load_image(adapters::ImageDecoder{}, path, limits);
}
std::vector<std::uint8_t> encode_webp(const Image& image, WebPOptions options) {
    return encode_webp(adapters::WebPEncoder{}, image, options);
}
void save_webp(const Image& image, const std::filesystem::path& path, WebPOptions options) {
    save_webp(adapters::WebPEncoder{}, image, path, options);
}
Image rasterize_svg(std::string_view svg, Size target, ResourceLimits limits) {
    return rasterize_svg(adapters::SvgRenderer{}, svg, target, limits);
}
Image rasterize_svg_file(const std::filesystem::path& path, Size target, ResourceLimits limits) {
    return rasterize_svg_file(adapters::SvgRenderer{}, path, target, limits);
}
} // namespace rasterutility
