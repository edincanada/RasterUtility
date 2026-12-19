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
#include <rasterutility/adapters.hpp>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace golden {
inline constexpr rasterutility::Size source_size{6144, 6144};

struct Case {
    std::string id;
    std::string fixture;
    rasterutility::Size target{};
    rasterutility::CropOptions options{};
    rasterutility::Rect expected{};
    std::string reference;
    bool infeasible = false;
};

[[nodiscard]] std::vector<Case> read_cases(const std::filesystem::path& root);

// Retain only one 144 MiB source at a time; the manifest groups cases by fixture.
class SourceCache {
public:
    explicit SourceCache(std::filesystem::path root) : root_(std::move(root)) {}
    [[nodiscard]] const rasterutility::Image& get(const std::string& fixture);
private:
    std::filesystem::path root_;
    std::string name_;
    std::unique_ptr<rasterutility::Image> image_;
};
} // namespace golden
