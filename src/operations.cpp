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
#include <fstream>

namespace rasterutility {
namespace {
void validate_filter(ResizeFilter filter) {
    switch (filter) {
    case ResizeFilter::automatic: case ResizeFilter::box: case ResizeFilter::triangle:
    case ResizeFilter::catmull_rom: case ResizeFilter::mitchell: return;
    }
    throw Error(ErrorCode::invalid_argument, "Unknown resize filter.");
}

void validate_result(const Image& image, Size target, ErrorCode code) {
    detail::validate_image(image);
    if (image.size() != target) throw Error(code, "Adapter returned unexpected image dimensions.");
}
}

Image resize(const IImageResizer& adapter, const Image& source, Size target, ResizeFilter filter) {
    detail::validate_image(source);
    validate_filter(filter);
    (void)detail::byte_count(target);
    if (target == source.size()) return source;
    auto output = adapter.resize(source, target, filter);
    validate_result(output, target, ErrorCode::resize_failed);
    return output;
}

Image decode(const IImageDecoder& adapter, std::span<const std::uint8_t> encoded, ResourceLimits limits) {
    detail::validate_input(encoded.size(), limits);
    auto output = adapter.decode(encoded, limits);
    detail::validate_image(output);
    detail::validate_limits(output.size(), limits);
    return output;
}

Image load_image(const IImageDecoder& adapter, const std::filesystem::path& path, ResourceLimits limits) {
    return decode(adapter, detail::read_file(path, limits), limits);
}

std::vector<std::uint8_t> encode_webp(const IWebPEncoder& adapter, const Image& image, WebPOptions options) {
    detail::validate_image(image);
    if (options.compression < 0 || options.compression > 100 || options.effort < 0 || options.effort > 6)
        throw Error(ErrorCode::invalid_argument, "WebP compression must be in [0,100] and effort in [0,6].");
    auto output = adapter.encode(image, options);
    if (output.empty()) throw Error(ErrorCode::encode_failed, "Adapter returned no encoded bytes.");
    return output;
}

void save_webp(const IWebPEncoder& adapter, const Image& image, const std::filesystem::path& path, WebPOptions options) {
    const auto bytes = encode_webp(adapter, image, options);
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) throw Error(ErrorCode::io_error, "Cannot open the WebP output file.");
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    if (!stream) throw Error(ErrorCode::io_error, "Cannot write the complete WebP output file.");
}

Image rasterize_svg(const ISvgRenderer& adapter, std::string_view svg, Size target, ResourceLimits limits) {
    detail::validate_input(svg.size(), limits);
    detail::validate_limits(target, limits);
    if (svg.find('\0') != std::string_view::npos)
        throw Error(ErrorCode::svg_failed, "SVG input must not contain embedded null bytes.");
    auto output = adapter.render(svg, target, limits);
    validate_result(output, target, ErrorCode::svg_failed);
    return output;
}

Image rasterize_svg_file(const ISvgRenderer& adapter, const std::filesystem::path& path, Size target, ResourceLimits limits) {
    const auto bytes = detail::read_file(path, limits);
    return rasterize_svg(adapter, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), target, limits);
}
} // namespace rasterutility
