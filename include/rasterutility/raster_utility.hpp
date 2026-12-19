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

#include <rasterutility/export.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace rasterutility {

struct Size {
    std::uint32_t width;
    std::uint32_t height;
    friend bool operator==(const Size&, const Size&) = default;
};

struct Rect {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t width;
    std::uint32_t height;
    friend bool operator==(const Rect&, const Rect&) = default;
};

enum class ErrorCode { invalid_argument, infeasible_crop, decode_failed, encode_failed, svg_failed, io_error, resource_limit, resize_failed };

class RASTERUTILITY_API Error final : public std::runtime_error {
public:
    Error(ErrorCode code, const std::string& message) : std::runtime_error(message), code_(code) {}
    [[nodiscard]] ErrorCode code() const noexcept { return code_; }
private:
    ErrorCode code_;
};

// Tightly packed, top-to-bottom RGBA8, sRGB, straight (unassociated) alpha.
class RASTERUTILITY_API Image final {
public:
    static constexpr std::uint32_t max_dimension = 16'383;
    explicit Image(Size size);
    Image(Size size, std::span<const std::uint8_t> rgba);
    Image(const Image&) = default;
    Image& operator=(const Image&) = default;
    Image(Image&& other) noexcept;
    Image& operator=(Image&& other) noexcept;
    [[nodiscard]] Size size() const noexcept { return size_; }
    [[nodiscard]] std::span<const std::uint8_t> pixels() const noexcept { return pixels_; }
    [[nodiscard]] std::span<std::uint8_t> pixels() noexcept { return pixels_; }
private:
    Size size_;
    std::vector<std::uint8_t> pixels_;
};

struct ResourceLimits {
    std::uint64_t max_pixels = 64ULL * 1024 * 1024;
    std::size_t max_input_bytes = 64ULL * 1024 * 1024;
};

struct AspectRatio {
    std::uint32_t width;
    std::uint32_t height;
};

enum class CropPreference {
    maximize_width,
    maximize_height,
    minimize_width,
    minimize_height,
    balanced
};

struct Anchor {
    double x = 0.5;
    double y = 0.5;
};

struct CropOptions {
    AspectRatio ratio{1, 1};
    std::uint64_t minimum_area = 1; // Source pixels, inclusive; no implicit resize.
    CropPreference preference = CropPreference::balanced;
    Anchor anchor{}; // Fraction of unused space before crop: 0=start, 0.5=center, 1=end.
};

// Exact integer ratio. Throws infeasible_crop if no rectangle satisfies every constraint.
[[nodiscard]] RASTERUTILITY_API Rect plan_crop(Size source, const CropOptions& options);
[[nodiscard]] RASTERUTILITY_API Image crop(const Image& source, Rect rectangle);
[[nodiscard]] RASTERUTILITY_API Image crop_to_aspect(const Image& source, const CropOptions& options);

enum class ResizeFilter { automatic, box, triangle, catmull_rom, mitchell };

struct WebPOptions {
    int compression = 0; // 0=lossless; 1..100=lossy, increasing loss (quality=100-compression).
    int effort = 4;      // Encoder CPU effort, 0 (fastest) to 6 (smallest).
};

// Adapters return independently owned RGBA8/sRGB/straight-alpha images and must
// enforce ResourceLimits before allocating destination pixels. Calls are synchronous;
// implementations must document whether one instance supports concurrent calls.
class RASTERUTILITY_API IImageDecoder {
public:
    virtual ~IImageDecoder() = default;
    [[nodiscard]] virtual Image decode(std::span<const std::uint8_t> encoded, ResourceLimits limits) const = 0;
};

class RASTERUTILITY_API IImageResizer {
public:
    virtual ~IImageResizer() = default;
    // Filter in linear light, weight by alpha, clamp edges; return exactly target.
    [[nodiscard]] virtual Image resize(const Image& source, Size target, ResizeFilter filter) const = 0;
};

class RASTERUTILITY_API IWebPEncoder {
public:
    virtual ~IWebPEncoder() = default;
    // Return valid still WebP bytes honoring WebPOptions, including hidden RGB in lossless mode.
    [[nodiscard]] virtual std::vector<std::uint8_t> encode(const Image& image, WebPOptions options) const = 0;
};

class RASTERUTILITY_API ISvgRenderer {
public:
    virtual ~ISvgRenderer() = default;
    // Honor viewBox/preserveAspectRatio; return exactly target. External resources disabled.
    [[nodiscard]] virtual Image render(std::string_view svg, Size target, ResourceLimits limits) const = 0;
};

// Adapters are borrowed only for the duration of the call. No global registration.
[[nodiscard]] RASTERUTILITY_API Image resize(const IImageResizer& adapter, const Image& source, Size target, ResizeFilter filter = ResizeFilter::automatic);
[[nodiscard]] RASTERUTILITY_API Image decode(const IImageDecoder& adapter, std::span<const std::uint8_t> encoded, ResourceLimits limits = {});
[[nodiscard]] RASTERUTILITY_API Image load_image(const IImageDecoder& adapter, const std::filesystem::path& path, ResourceLimits limits = {});
[[nodiscard]] RASTERUTILITY_API std::vector<std::uint8_t> encode_webp(const IWebPEncoder& adapter, const Image& image, WebPOptions options = {});
RASTERUTILITY_API void save_webp(const IWebPEncoder& adapter, const Image& image, const std::filesystem::path& path, WebPOptions options = {});

// Renders into the requested viewport; SVG preserveAspectRatio controls fitting.
[[nodiscard]] RASTERUTILITY_API Image rasterize_svg(const ISvgRenderer& adapter, std::string_view svg, Size target, ResourceLimits limits = {});
[[nodiscard]] RASTERUTILITY_API Image rasterize_svg_file(const ISvgRenderer& adapter, const std::filesystem::path& path, Size target, ResourceLimits limits = {});

} // namespace rasterutility
