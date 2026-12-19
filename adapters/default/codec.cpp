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

#include <stb_image.h>
#include <webp/decode.h>
#include <webp/encode.h>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>

namespace rasterutility {

namespace {
bool is_webp(std::span<const std::uint8_t> bytes) {
    constexpr std::array<std::uint8_t, 4> riff{'R', 'I', 'F', 'F'}, webp{'W', 'E', 'B', 'P'};
    return bytes.size() >= 12 && std::equal(riff.begin(), riff.end(), bytes.begin()) &&
           std::equal(webp.begin(), webp.end(), bytes.begin() + 8);
}

Image decode_webp(std::span<const std::uint8_t> encoded, ResourceLimits limits) {
    WebPBitstreamFeatures features{};
    if (WebPGetFeatures(encoded.data(), encoded.size(), &features) != VP8_STATUS_OK || features.has_animation)
        throw Error(ErrorCode::decode_failed, "WebP input is invalid or animated; only still images are supported.");
    const Size size{static_cast<std::uint32_t>(features.width), static_cast<std::uint32_t>(features.height)};
    detail::validate_limits(size, limits);
    Image output(size);
    if (!WebPDecodeRGBAInto(encoded.data(), encoded.size(), output.pixels().data(), output.pixels().size(), static_cast<int>(size.width * 4)))
        throw Error(ErrorCode::decode_failed, "WebP pixel data could not be decoded.");
    return output;
}

Image decode_raster(std::span<const std::uint8_t> encoded, ResourceLimits limits) {
    if (encoded.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw Error(ErrorCode::resource_limit, "Raster input exceeds the decoder's byte limit.");
    int width = 0, height = 0, channels = 0;
    const auto length = static_cast<int>(encoded.size());
    if (!stbi_info_from_memory(encoded.data(), length, &width, &height, &channels))
        throw Error(ErrorCode::decode_failed, "Unsupported or invalid image; expected PNG, JPEG, BMP, TGA or WebP.");
    const Size size{static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)};
    detail::validate_limits(size, limits);
    using Pixels = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;
    Pixels pixels(stbi_load_from_memory(encoded.data(), length, &width, &height, &channels, STBI_rgb_alpha), &stbi_image_free);
    if (!pixels) throw Error(ErrorCode::decode_failed, "Image pixel data could not be decoded.");
    return Image(size, std::span<const std::uint8_t>(pixels.get(), detail::byte_count(size)));
}

struct Picture {
    WebPPicture value{};
    Picture() {
        if (!WebPPictureInit(&value)) throw Error(ErrorCode::encode_failed, "WebP encoder ABI mismatch.");
    }
    ~Picture() { WebPPictureFree(&value); }
    Picture(const Picture&) = delete;
    Picture& operator=(const Picture&) = delete;
};

struct MemoryWriter {
    WebPMemoryWriter value{};
    MemoryWriter() { WebPMemoryWriterInit(&value); }
    ~MemoryWriter() { WebPMemoryWriterClear(&value); }
    MemoryWriter(const MemoryWriter&) = delete;
    MemoryWriter& operator=(const MemoryWriter&) = delete;
};
} // namespace

Image adapters::ImageDecoder::decode(std::span<const std::uint8_t> encoded, ResourceLimits limits) const {
    detail::validate_input(encoded.size(), limits);
    return is_webp(encoded) ? decode_webp(encoded, limits) : decode_raster(encoded, limits);
}

std::vector<std::uint8_t> adapters::WebPEncoder::encode(const Image& image, WebPOptions options) const {
    detail::validate_image(image);
    if (options.compression < 0 || options.compression > 100 || options.effort < 0 || options.effort > 6)
        throw Error(ErrorCode::invalid_argument, "WebP compression must be in [0,100] and effort in [0,6].");
    WebPConfig config{};
    if (!WebPConfigInit(&config)) throw Error(ErrorCode::encode_failed, "WebP encoder ABI mismatch.");
    config.lossless = options.compression == 0;
    config.quality = options.compression == 0 ? 100.0F : static_cast<float>(100 - options.compression);
    config.method = options.effort;
    config.exact = 1; // Preserve RGB even under fully transparent pixels in lossless mode.
    if (!WebPValidateConfig(&config)) throw Error(ErrorCode::encode_failed, "Invalid WebP encoder configuration.");
    Picture picture;
    MemoryWriter writer;
    picture.value.width = static_cast<int>(image.size().width);
    picture.value.height = static_cast<int>(image.size().height);
    picture.value.use_argb = 1;
    picture.value.writer = WebPMemoryWrite;
    picture.value.custom_ptr = &writer.value;
    if (!WebPPictureImportRGBA(&picture.value, image.pixels().data(), static_cast<int>(image.size().width * 4)))
        throw Error(ErrorCode::encode_failed, "WebP encoder could not import RGBA pixels.");
    if (!WebPEncode(&config, &picture.value))
        throw Error(ErrorCode::encode_failed, "WebP encoding failed with code " + std::to_string(picture.value.error_code) + ".");
    return {writer.value.mem, writer.value.mem + writer.value.size};
}

} // namespace rasterutility
