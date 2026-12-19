<!--
Copyright 2026 Ed Arvelaez

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
-->

# RasterUtility API reference

Version 0.1.0. Requires C++20. The dependency-free core header is `<rasterutility/raster_utility.hpp>`; link `RasterUtility::Core` (also named `RasterUtility::RasterUtility`). For supplied adapters and the convenience calls below, include `<rasterutility/adapters.hpp>` and link `RasterUtility::Adapters`.

## Quick start

```cpp
#include <rasterutility/adapters.hpp>

using namespace rasterutility;

auto source = load_image("photo.png");
CropOptions options{
    .ratio = {9, 20},
    .minimum_area = 1080ULL * 2400,
    .preference = CropPreference::balanced,
    .anchor = {0.5, 0.5}
};
auto cropped = crop_to_aspect(source, options);
auto wallpaper = resize(cropped, {1080, 2400});
save_webp(wallpaper, "wallpaper.webp", {.compression = 20, .effort = 4});

auto icon = rasterize_svg_file("icon.svg", {256, 256});
auto bytes = encode_webp(icon); // Lossless, returned in memory.
```

The crop can fail if the source cannot supply the exact ratio and minimum area. Cropping never enlarges an image; resize separately when enlargement is intended.

## Adapter interfaces and explicit injection

The core defines four independent interfaces. Applications implement only the operations they use. In the SHARED distribution, no backend is fetched, linked or selected by the core. STATIC bundles the default implementations without changing these interfaces. Each adapter is borrowed for one synchronous call; there is no global registry or retained adapter pointer.

```cpp
class IImageDecoder {
public:
    virtual ~IImageDecoder() = default;
    virtual Image decode(std::span<const std::uint8_t>, ResourceLimits) const = 0;
};
class IImageResizer {
public:
    virtual ~IImageResizer() = default;
    virtual Image resize(const Image&, Size, ResizeFilter) const = 0;
};
class IWebPEncoder {
public:
    virtual ~IWebPEncoder() = default;
    virtual std::vector<std::uint8_t> encode(const Image&, WebPOptions) const = 0;
};
class ISvgRenderer {
public:
    virtual ~ISvgRenderer() = default;
    virtual Image render(std::string_view, Size, ResourceLimits) const = 0;
};
```

The core operations take the relevant interface as their first argument:

```cpp
Image decode(const IImageDecoder&, std::span<const std::uint8_t>, ResourceLimits = {});
Image load_image(const IImageDecoder&, const std::filesystem::path&, ResourceLimits = {});
Image resize(const IImageResizer&, const Image&, Size, ResizeFilter = ResizeFilter::automatic);
std::vector<std::uint8_t> encode_webp(const IWebPEncoder&, const Image&, WebPOptions = {});
void save_webp(const IWebPEncoder&, const Image&, const std::filesystem::path&, WebPOptions = {});
Image rasterize_svg(const ISvgRenderer&, std::string_view, Size, ResourceLimits = {});
Image rasterize_svg_file(const ISvgRenderer&, const std::filesystem::path&, Size, ResourceLimits = {});
```

For example, `decode(my_decoder, bytes)` and `resize(my_resizer, image, {256, 256})` use application-owned adapters. Crop operations require none. The static bundle or optional default adapter sources provide `adapters::ImageDecoder` (stb plus WebP), `adapters::ImageResizer` (stb), `adapters::WebPEncoder` (libwebp), and `adapters::SvgRenderer` (LunaSVG plus PlutoVG). These can be passed explicitly or selected through the convenience overloads below. Their public declarations expose no third-party types.

Implementations must return owned, tightly packed RGBA8/sRGB/straight-alpha images without retaining input views. Decoders must enforce byte and pixel budgets before allocating decoded pixels, using a header probe where needed. Renderers must enforce budgets before rendering, honor the requested viewport and SVG fitting, and disable external resource access. Resizers must honor the chosen filter, clamp edges, and filter colors in linear light with alpha weighting. Encoders must return valid still WebP honoring the documented lossless/lossy options. Backend failures should use the corresponding ErrorCode; allocation failures may propagate std::bad_alloc. Unsupported capabilities should fail explicitly rather than silently substitute behavior.

The core validates input sizes, option ranges and moved-from images before dispatch. It verifies returned images and expected dimensions, and rejects empty encoded output. It cannot prove codec correctness or prevent a custom backend from allocating before checking limits. Equal-size resizing returns an independent copy without calling the adapter. A size mismatch from a resizer produces `resize_failed`; an SVG size mismatch produces `svg_failed`.

The supplied adapters are stateless and support concurrent independent calls. Custom adapter implementations define their own instance concurrency guarantees; const methods alone do not establish thread safety. Different conforming rendering/resizing libraries may produce different pixels. The exact golden images test the supplied adapters.

Existing convenience call signatures are retained. STATIC consumers include `<rasterutility/adapters.hpp>` and link `RasterUtility::RasterUtility` (or the compatibility `RasterUtility::Adapters` target). SHARED consumers include the core header and supply adapter arguments, or compile the optional default adapter sources and link their adapter target. See the [distribution guide](DISTRIBUTION.md).

## Common conventions

- Coordinates and dimensions are source pixels, with origin at the top left; x increases rightward and y downward.
- Pixel format is tightly packed, row-major RGBA8, sRGB, straight alpha. The byte offset of channel c at (x,y) is `(y * width + x) * 4 + c`.
- Returned images and encoded byte vectors own their storage. Image operations return independent results and leave their inputs intact.
- Actual image dimensions must each be in `[1, 16383]`. The geometry-only planner accepts the full positive uint32_t range.
- EXIF orientation and ICC color management are not applied; metadata is not retained. Supply correctly oriented sRGB data.
- Calls are synchronous. Independent operations using the supplied adapters can run concurrently; custom adapters define their own concurrency guarantees. Do not mutate a shared image while another thread reads it, or write concurrently to the same destination file.

## Geometry types

```cpp
struct Size { std::uint32_t width; std::uint32_t height; };
struct Rect { std::uint32_t x; std::uint32_t y; std::uint32_t width; std::uint32_t height; };
struct AspectRatio { std::uint32_t width; std::uint32_t height; };
```

`Size` and `Rect` support equality comparisons. `Rect` includes columns `[x, x+width)` and rows `[y, y+height)`. `AspectRatio` is a positive integer pair, reduced internally: `{32,18}` and `{16,9}` are equivalent. These aggregates do not validate their fields until passed to an operation; initialize all fields.

## Image

```cpp
class Image final {
public:
    static constexpr std::uint32_t max_dimension = 16'383;
    explicit Image(Size size);
    Image(Size size, std::span<const std::uint8_t> rgba);
    Image(const Image&);
    Image& operator=(const Image&);
    Image(Image&&) noexcept;
    Image& operator=(Image&&) noexcept;
    Size size() const noexcept;
    std::span<const std::uint8_t> pixels() const noexcept;
    std::span<std::uint8_t> pixels() noexcept;
};
```

- `Image(size)` allocates `width * height * 4` zero bytes: transparent black.
- `Image(size, rgba)` copies the supplied buffer, whose length must equal that exact byte count. The caller's buffer may be released after construction.
- Copies own independent pixel storage; moves transfer ownership. A moved-from image has size `{0,0}` and must be reassigned before image processing.
- `size()` returns dimensions by value. `pixels()` returns a borrowed view, with mutable samples for a non-const image; it cannot resize storage. Keep the owner alive. Reacquire views after moving or assigning the owner.
- Invalid dimensions or buffer length throw `Error` with `invalid_argument`. Container allocation can throw `std::bad_alloc`.

## ResourceLimits

```cpp
struct ResourceLimits {
    std::uint64_t max_pixels = 64ULL * 1024 * 1024;
    std::size_t max_input_bytes = 64ULL * 1024 * 1024;
};
```

Used by decode/load and SVG rendering. Both limits are inclusive. `max_input_bytes` counts encoded image bytes or SVG text bytes; `max_pixels` counts decoded/rendered destination pixels. Limits are checked before destination pixel allocation. Zero budgets reject nonempty input or positive output respectively. Raising budgets does not override the 16383 dimension limit. These budgets do not bound all intermediate allocations, SVG complexity or processing time. Direct construction, crop and resize have no ResourceLimits parameter.

## Decode and load

```cpp
Image decode(std::span<const std::uint8_t> encoded, ResourceLimits limits = {});
Image load_image(const std::filesystem::path& path, ResourceLimits limits = {});
```

With the supplied adapter, `decode` detects still PNG, JPEG, BMP, TGA or WebP from bytes and returns an owned RGBA image. Higher PNG bit depths convert to 8-bit. Animated WebP is rejected. Input bytes are borrowed only during the call. `load_image` reads a file and performs the same decoding; the extension does not select a decoder. Native filesystem paths support Unicode.

Errors: empty input is `invalid_argument`; unsupported, corrupt, truncated or animated WebP input is `decode_failed`; exceeded budgets are `resource_limit`; invalid image dimensions are `invalid_argument`. Raster inputs beyond the decoder's signed-int byte limit are `resource_limit`. File open/length/read failures are `io_error`.

## CropOptions and Anchor

```cpp
struct Anchor { double x = 0.5; double y = 0.5; };
enum class CropPreference {
    maximize_width, maximize_height, minimize_width, minimize_height, balanced
};
struct CropOptions {
    AspectRatio ratio{1, 1};
    std::uint64_t minimum_area = 1;
    CropPreference preference = CropPreference::balanced;
    Anchor anchor{};
};
```

`minimum_area` is an inclusive, positive count of source pixels, not a percentage. For reduced ratio p:q, feasible dimensions are exactly `p*k` by `q*k` for positive integer k.

| Preference | Selection |
| --- | --- |
| maximize_width | Largest feasible rectangle. |
| maximize_height | Largest feasible rectangle. |
| minimize_width | Smallest rectangle satisfying minimum_area. |
| minimize_height | Smallest rectangle satisfying minimum_area. |
| balanced | Largest rectangle, centered by the default anchor. |

At a fixed exact ratio, width and height scale together, so the two maximum modes are equivalent, as are the two minimum modes. Balanced follows the agreed largest-crop interpretation; it balances opposing margins through centering. It does not force equal total horizontal/vertical pixels discarded.

Anchor components must be finite in `[0,1]`. They specify the fraction of leftover space placed before the rectangle: `{0,0}` top left, `{1,1}` bottom right. Offsets round to the nearest integer, with half-pixel ties toward right/bottom. An explicit anchor overrides the default centering for every preference.

## plan_crop

```cpp
Rect plan_crop(Size source, const CropOptions& options);
```

Computes a rectangle without allocating image storage. No pixels are copied, padded or resized. Uses integer arithmetic for exact ratio and area selection. A 100×100 source with ratio 16:9 produces `{2,23,96,54}` at the default centered maximum. For ratio 2:1, minimum area 19 and a minimizing preference, dimensions are 8×4; 6×3 is too small.

Errors: zero dimensions/ratio/area, invalid anchor or unknown preference are `invalid_argument`. No integer rectangle that fits and meets the area produces `infeasible_crop`.

## crop

```cpp
Image crop(const Image& source, Rect rectangle);
```

Copies the specified source rows/columns into an independent image of size `{rectangle.width, rectangle.height}`. Does not impose an aspect ratio or resample. Empty/out-of-bounds rectangles and moved-from sources produce `invalid_argument`.

## crop_to_aspect

```cpp
Image crop_to_aspect(const Image& source, const CropOptions& options);
```

Validates the source, computes `plan_crop(source.size(), options)` and copies the selected rectangle. Has the same crop constraint errors. Use `plan_crop` first to inspect the chosen rectangle before copying pixels.

## ResizeFilter and resize

```cpp
enum class ResizeFilter { automatic, box, triangle, catmull_rom, mitchell };
Image resize(const Image& source, Size target,
             ResizeFilter filter = ResizeFilter::automatic);
```

Produces exactly the requested size, including when the target changes aspect ratio. Equal dimensions produce an independent, exact copy. For a fitted wallpaper, crop first, then resize to the viewport.

| Filter | Behavior |
| --- | --- |
| automatic | Catmull-Rom for upsampling and Mitchell for downsampling, selected per axis. |
| box | Area-like averaging; trapezoid kernel with one-pixel ramps. |
| triangle | Bilinear-like interpolation when upsampling. |
| catmull_rom | Interpolating cubic filter. |
| mitchell | Mitchell-Netrevalli cubic filter. |

Colors are filtered in linear light with alpha weighting, then converted back to straight RGBA8. Edges clamp to the source boundary. Unknown filters, invalid target dimensions and moved-from sources produce `invalid_argument`; backend working-memory allocation failure produces `resource_limit`.

## WebPOptions, encode_webp and save_webp

```cpp
struct WebPOptions { int compression = 0; int effort = 4; };
std::vector<std::uint8_t> encode_webp(const Image& image, WebPOptions options = {});
void save_webp(const Image& image, const std::filesystem::path& path,
               WebPOptions options = {});
```

`encode_webp` returns owned bytes for a still WebP image. `save_webp` encodes first, then opens/truncates the destination, writes and closes it. It does not create directories or provide atomic replacement; a write failure can leave a partial destination.

| Option | Contract |
| --- | --- |
| compression = 0 | Genuine lossless encoding, including alpha and RGB beneath zero-alpha pixels. |
| compression = 1..100 | Lossy RGB quality = 100 - compression. Increasing values permit more loss; output byte size is not guaranteed monotonic. Alpha remains lossless. |
| effort = 0..6 | CPU/compression search effort, from fastest to most work. Independent of the lossless/lossy choice. |

Invalid option ranges and moved-from sources produce `invalid_argument`. Encoder ABI/configuration/import/encoding failures produce `encode_failed`; destination open/write/close failures produce `io_error`. WebPOptions has no target file-size setting.

## SVG rasterization

```cpp
Image rasterize_svg(std::string_view svg, Size target, ResourceLimits limits = {});
Image rasterize_svg_file(const std::filesystem::path& path, Size target,
                         ResourceLimits limits = {});
```

Renders SVG text or a file into an RGBA image at the explicit viewport size. SVG `viewBox` and `preserveAspectRatio` control fitting. Without a viewBox, the original intrinsic dimensions supply one. Intrinsic dimensions must be finite and positive. Transparent areas retain alpha.

Static rendering uses LunaSVG. Scripts, animation and SVG filters are outside supported rendering features. External file resources and automatic system-font discovery are disabled. Outline text for portable artwork; the public API does not expose font registration. Input string views are borrowed only during the call.

Errors: empty input/invalid target dimensions are `invalid_argument`; byte/pixel budgets are `resource_limit`; embedded nulls, parse failure, invalid intrinsic dimensions or rendering failure are `svg_failed`; file failures are `io_error`. Not all unsupported SVG features necessarily cause an exception; they may be omitted by the renderer.

## Error and ErrorCode

```cpp
enum class ErrorCode {
    invalid_argument, infeasible_crop, decode_failed, encode_failed,
    svg_failed, io_error, resource_limit, resize_failed
};
class Error final : public std::runtime_error {
public:
    Error(ErrorCode code, const std::string& message);
    ErrorCode code() const noexcept;
};
```

Catch `const Error&`, inspect `code()` for application logic, and use inherited `what()` for diagnostics. Message text is not a parsing contract. Standard container allocation failures can propagate `std::bad_alloc`; standard filesystem/stream/runtime exceptions are not universally translated into Error.

```cpp
try {
    auto image = load_image("input.webp");
    save_webp(resize(image, {256, 256}), "output.webp");
} catch (const rasterutility::Error& error) {
    // Handle error.code(); log error.what().
}
```

## Related documentation

- [Binary and source distribution](DISTRIBUTION.md)
- [Architecture](ARCHITECTURE.md)
- [Build and platform guide](../README.md)
- [Measured validation](../VALIDATION.md)

Regenerate the offline HTML editions with `python scripts/build_api_docs.py`. A runnable in-memory example is in `examples/api_usage.cpp`.
