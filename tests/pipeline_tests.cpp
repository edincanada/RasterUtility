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
#include "test_support.hpp"
#include "fixture_writer.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <future>

namespace {
class TemporaryDirectory {
public:
    TemporaryDirectory() {
        static std::atomic<unsigned> sequence{0};
        path = std::filesystem::temp_directory_path() / ("rasterutility-tests-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(sequence++));
        if (!std::filesystem::create_directory(path)) throw std::runtime_error("Cannot create a unique test directory.");
    }
    ~TemporaryDirectory() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    std::filesystem::path path;
};

std::uint8_t sample(const rasterutility::Image& image, unsigned x, unsigned y, unsigned channel) {
    return image.pixels()[(std::size_t{y} * image.size().width + x) * 4 + channel];
}
} // namespace

using namespace rasterutility;
TEST_CASE("Lossless WebP round trips preserve all RGBA samples", "[codec]") {
    auto image = test::solid({3, 2}, 35, 77, 180, 0);
    image.pixels()[3] = 128;
    image.pixels()[7] = 255;
    auto bytes = encode_webp(image);
    REQUIRE(bytes.size() > 12);
    REQUIRE(std::string(bytes.begin(), bytes.begin() + 4) == "RIFF");
    REQUIRE(std::string(bytes.begin() + 8, bytes.begin() + 12) == "WEBP");
    REQUIRE(test::same_pixels(decode(bytes), image));
}

TEST_CASE("SVG rasterization supplies straight RGBA at an explicit size", "[svg]") {
    auto image = rasterize_svg(R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10"><rect width="10" height="10" fill="#ff8000" opacity="0.5"/></svg>)", {20, 20});
    REQUIRE(image.size() == Size{20, 20});
    REQUIRE(image.pixels()[0] >= 254);
    REQUIRE(image.pixels()[1] >= 127);
    REQUIRE(image.pixels()[2] == 0);
    REQUIRE(image.pixels()[3] >= 127);
    REQUIRE(image.pixels()[3] <= 128);
}

TEST_CASE("Resize up and down preserves a constant opaque color", "[resize]") {
    auto source = test::solid({5, 7});
    for (auto size : {Size{20, 28}, Size{2, 3}, Size{5, 7}, Size{1, 1}})
        for (auto filter : {ResizeFilter::automatic, ResizeFilter::box, ResizeFilter::triangle, ResizeFilter::catmull_rom, ResizeFilter::mitchell}) {
            auto result = resize(source, size, filter);
            REQUIRE(test::same_pixels(result, test::solid(size)));
        }
}

TEST_CASE("Resampling averages in linear light and weights colors by alpha", "[resize]") {
    const std::array<std::uint8_t, 8> black_white{0, 0, 0, 255, 255, 255, 255, 255};
    auto average = resize(Image({2, 1}, black_white), {1, 1}, ResizeFilter::box);
    REQUIRE(average.pixels()[0] >= 187);
    REQUIRE(average.pixels()[0] <= 189);
    const std::array<std::uint8_t, 8> red_transparent_blue{255, 0, 0, 255, 0, 0, 255, 0};
    average = resize(Image({2, 1}, red_transparent_blue), {1, 1}, ResizeFilter::box);
    REQUIRE(average.pixels()[0] == 255);
    REQUIRE(average.pixels()[2] == 0);
    REQUIRE(average.pixels()[3] >= 127);
    REQUIRE(average.pixels()[3] <= 128);
    auto source = test::solid({4, 3});
    test::error(ErrorCode::invalid_argument, [&] { (void)resize(source, {0, 1}); });
    test::error(ErrorCode::invalid_argument, [&] { (void)resize(source, {4, 3}, static_cast<ResizeFilter>(99)); });
    auto copy = resize(source, source.size());
    copy.pixels()[0] = 0;
    REQUIRE(source.pixels()[0] == 220);
}

TEST_CASE("Raster decoding supports PNG JPEG BMP and TGA input", "[codec]") {
    const auto image = test::solid({8, 6}, 120, 40, 200);
    for (const auto format : {test::Format::png, test::Format::jpeg, test::Format::bmp, test::Format::tga}) {
        auto encoded = test::fixture(image, format);
        auto result = decode(encoded);
        REQUIRE(result.size() == image.size());
        if (format == test::Format::jpeg) {
            for (unsigned channel = 0; channel < 3; ++channel)
                REQUIRE(std::abs(int(result.pixels()[channel]) - int(image.pixels()[channel])) <= 3);
        } else REQUIRE(test::same_pixels(result, image));
        test::error(ErrorCode::resource_limit, [&] { (void)decode(encoded, {47, encoded.size()}); });
        test::error(ErrorCode::resource_limit, [&] { (void)decode(encoded, {100, encoded.size() - 1}); });
    }
}

TEST_CASE("WebP compression endpoints and effort levels produce decodable images", "[codec]") {
    auto image = test::solid({16, 8}, 35, 77, 180, 180);
    for (int compression : {0, 1, 25, 75, 100}) for (int effort : {0, 6}) {
        auto bytes = encode_webp(image, {compression, effort});
        auto decoded = decode(bytes);
        REQUIRE(decoded.size() == image.size());
        REQUIRE(decoded.pixels()[3] == 180);
        if (compression == 0) REQUIRE(test::same_pixels(image, decoded));
        test::error(ErrorCode::resource_limit, [&] { (void)decode(bytes, {127, bytes.size()}); });
    }
    for (auto options : {WebPOptions{-1}, WebPOptions{101}, WebPOptions{0, -1}, WebPOptions{0, 7}})
        test::error(ErrorCode::invalid_argument, [&] { (void)encode_webp(image, options); });
}

TEST_CASE("Decoders reject empty corrupt truncated and oversized inputs", "[codec]") {
    test::error(ErrorCode::invalid_argument, [] { (void)decode({}); });
    const std::array<std::uint8_t, 4> garbage{1, 2, 3, 4};
    test::error(ErrorCode::decode_failed, [&] { (void)decode(garbage); });
    auto webp = encode_webp(test::solid({16, 8}));
    test::error(ErrorCode::decode_failed, [&] { (void)decode(std::span(webp).first(12)); });
    webp.resize(webp.size() - 5);
    test::error(ErrorCode::decode_failed, [&] { (void)decode(webp); });
    auto png = test::fixture(test::solid({16, 8}), test::Format::png);
    png.resize(35); // Header is present; compressed pixel data is absent.
    test::error(ErrorCode::decode_failed, [&] { (void)decode(png); });
    test::error(ErrorCode::resource_limit, [&] { (void)decode(garbage, {100, 3}); });
}

TEST_CASE("SVG viewBox fitting honors preserveAspectRatio in the target viewport", "[svg]") {
    constexpr auto svg = R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10"><rect width="10" height="10" fill="red"/></svg>)";
    auto contained = rasterize_svg(svg, {20, 10});
    REQUIRE(sample(contained, 0, 5, 3) == 0);
    REQUIRE(sample(contained, 10, 5, 0) == 255);
    REQUIRE(sample(contained, 19, 5, 3) == 0);
    auto stretched = rasterize_svg(R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10" preserveAspectRatio="none"><rect width="10" height="10" fill="red"/></svg>)", {20, 10});
    REQUIRE(sample(stretched, 0, 5, 3) == 255);
    REQUIRE(sample(stretched, 19, 5, 3) == 255);
    auto implicit = rasterize_svg(R"(<svg width="10" height="10"><rect width="10" height="10" fill="red"/></svg>)", {20, 10});
    REQUIRE(sample(implicit, 0, 5, 3) == 0);
    REQUIRE(sample(implicit, 10, 5, 3) == 255);
}

TEST_CASE("SVG rejects invalid documents dimensions and resource excess", "[svg]") {
    test::error(ErrorCode::invalid_argument, [] { (void)rasterize_svg("", {10, 10}); });
    for (auto svg : {"garbage", "<html/>", "<svg><rect></svg>", "<svg width='0' height='0'/>"})
        test::error(ErrorCode::svg_failed, [&] { (void)rasterize_svg(svg, {10, 10}); });
    std::string embedded("<svg/>\0garbage", 14);
    test::error(ErrorCode::svg_failed, [&] { (void)rasterize_svg(embedded, {10, 10}); });
    test::error(ErrorCode::invalid_argument, [] { (void)rasterize_svg("<svg/>", {0, 10}); });
    test::error(ErrorCode::resource_limit, [] { (void)rasterize_svg("<svg/>", {10, 10}, {99, 100}); });
    test::error(ErrorCode::resource_limit, [] { (void)rasterize_svg("<svg/>", {10, 10}, {100, 3}); });
}

TEST_CASE("Image and SVG files support filesystem paths and enforce limits", "[files]") {
    TemporaryDirectory directory;
    auto path = directory.path / std::filesystem::path(u8"résultat-画像.webp");
    auto original = test::solid({4, 3});
    save_webp(original, path);
    REQUIRE(test::same_pixels(load_image(path), original));
    save_webp(test::solid({1, 1}), path); // Replacing a larger file must truncate it.
    REQUIRE(load_image(path).size() == Size{1, 1});
    test::error(ErrorCode::resource_limit, [&] { (void)load_image(path, {100, 1}); });
    test::error(ErrorCode::io_error, [&] { (void)load_image(directory.path / "missing"); });
    test::error(ErrorCode::io_error, [&] { save_webp(original, directory.path / "missing" / "out.webp"); });
    auto svg = directory.path / "test.svg";
    { std::ofstream file(svg); file << "<svg width='4' height='3'><rect width='4' height='3' fill='red'/></svg>"; }
    REQUIRE(rasterize_svg_file(svg, {8, 6}).size() == Size{8, 6});
    test::error(ErrorCode::io_error, [&] { (void)rasterize_svg_file(directory.path / "missing.svg", {4, 3}); });
    { std::ofstream empty(directory.path / "empty"); }
    test::error(ErrorCode::invalid_argument, [&] { (void)load_image(directory.path / "empty"); });
}

TEST_CASE("SVG to crop to resize to WebP pipeline works with independent concurrent calls", "[pipeline]") {
    std::vector<std::future<bool>> operations;
    for (unsigned i = 0; i < 8; ++i) operations.push_back(std::async(std::launch::async, [] {
        auto svg = rasterize_svg("<svg width='12' height='8'><rect width='12' height='8' fill='blue'/></svg>", {24, 16});
        auto cropped = crop_to_aspect(svg, {{1, 1}, 64});
        auto scaled = resize(cropped, {8, 8});
        return test::same_pixels(decode(encode_webp(scaled)), test::solid({8, 8}, 0, 0, 255));
    }));
    for (auto& operation : operations) REQUIRE(operation.get());
}
