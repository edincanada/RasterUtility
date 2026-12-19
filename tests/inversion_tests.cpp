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

#include <rasterutility/raster_utility.hpp>
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <utility>

using namespace rasterutility;
namespace {
class Decoder final : public IImageDecoder {
public:
    mutable unsigned calls = 0;
    Image decode(std::span<const std::uint8_t> bytes, ResourceLimits limits) const override {
        ++calls;
        REQUIRE(bytes.size() == 1);
        REQUIRE(limits.max_input_bytes == 1);
        return Image({2, 2});
    }
};
class Resizer final : public IImageResizer {
public:
    mutable unsigned calls = 0;
    bool wrong_size = false;
    Image resize(const Image&, Size target, ResizeFilter filter) const override {
        ++calls;
        REQUIRE(filter == ResizeFilter::triangle);
        return Image(wrong_size ? Size{1, 1} : target);
    }
};
class Encoder final : public IWebPEncoder {
public:
    bool empty_output = false;
    std::vector<std::uint8_t> encode(const Image& image, WebPOptions options) const override {
        REQUIRE(image.size() == Size{2, 2});
        REQUIRE(options.effort == 2);
        return empty_output ? std::vector<std::uint8_t>{} : std::vector<std::uint8_t>{42};
    }
};
class Renderer final : public ISvgRenderer {
public:
    bool wrong_size = false;
    Image render(std::string_view svg, Size target, ResourceLimits limits) const override {
        REQUIRE(bool(svg == "custom-svg"));
        REQUIRE(limits.max_pixels == 4);
        return Image(wrong_size ? Size{1, 1} : target);
    }
};
}

TEST_CASE("Core operations use caller supplied adapters", "[inversion]") {
    Decoder decoder;
    Resizer resizer;
    Encoder encoder;
    Renderer renderer;
    const std::array<std::uint8_t, 1> input{42};
    auto image = decode(decoder, input, {4, 1});
    auto result = resize(resizer, image, {1, 2}, ResizeFilter::triangle);
    REQUIRE(result.size() == Size{1, 2});
    REQUIRE(encode_webp(encoder, image, {0, 2}) == std::vector<std::uint8_t>{42});
    REQUIRE(rasterize_svg(renderer, "custom-svg", {2, 2}, {4, 10}).size() == Size{2, 2});
    REQUIRE(decoder.calls == 1);
    REQUIRE(resizer.calls == 1);
}

TEST_CASE("Core validates requests before invoking custom adapters", "[inversion]") {
    Decoder decoder;
    Resizer resizer;
    Encoder encoder;
    Renderer renderer;
    const std::array<std::uint8_t, 1> input{42};
    REQUIRE_THROWS_AS(decode(decoder, input, {4, 0}), Error);
    REQUIRE_THROWS_AS(decode(decoder, {}), Error);
    Image image({2, 2});
    REQUIRE_THROWS_AS(resize(resizer, image, {0, 2}), Error);
    REQUIRE_THROWS_AS(resize(resizer, image, {2, 2}, static_cast<ResizeFilter>(99)), Error);
    REQUIRE_THROWS_AS(encode_webp(encoder, image, {101}), Error);
    REQUIRE_THROWS_AS(rasterize_svg(renderer, "custom-svg", {2, 2}, {3, 10}), Error);
    REQUIRE(decoder.calls == 0);
    REQUIRE(resizer.calls == 0);
    auto copy = resize(resizer, image, image.size());
    copy.pixels()[0] = 42;
    REQUIRE(image.pixels()[0] == 0);
    REQUIRE(resizer.calls == 0);
}

TEST_CASE("Core rejects invalid adapter results", "[inversion]") {
    Decoder decoder;
    Resizer resizer;
    Renderer renderer;
    Encoder encoder;
    const std::array<std::uint8_t, 1> input{42};
    REQUIRE_THROWS_AS(decode(decoder, input, {3, 1}), Error);
    resizer.wrong_size = true;
    REQUIRE_THROWS_AS(resize(resizer, Image({2, 2}), {3, 3}, ResizeFilter::triangle), Error);
    renderer.wrong_size = true;
    REQUIRE_THROWS_AS(rasterize_svg(renderer, "custom-svg", {2, 2}, {4, 10}), Error);
    encoder.empty_output = true;
    REQUIRE_THROWS_AS(encode_webp(encoder, Image({2, 2}), {0, 2}), Error);
}

TEST_CASE("Core rejects moved-from images returned by custom adapters", "[inversion]") {
    class InvalidDecoder final : public IImageDecoder {
        Image decode(std::span<const std::uint8_t>, ResourceLimits) const override {
            Image image({1, 1});
            Image owner(std::move(image));
            return image;
        }
    } decoder;
    const std::array<std::uint8_t, 1> input{42};
    REQUIRE_THROWS_AS(decode(decoder, input), Error);
}
