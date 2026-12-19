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

#include "golden_support.hpp"
#include <fstream>
#include <sstream>

namespace golden {
namespace {
rasterutility::CropPreference preference(const std::string& name) {
    using enum rasterutility::CropPreference;
    if (name == "maximize_width") return maximize_width;
    if (name == "maximize_height") return maximize_height;
    if (name == "minimize_width") return minimize_width;
    if (name == "minimize_height") return minimize_height;
    if (name == "balanced") return balanced;
    throw std::runtime_error("Unknown preference in golden manifest: " + name);
}
} // namespace

std::vector<Case> read_cases(const std::filesystem::path& root) {
    std::ifstream input(root / "cases.tsv");
    if (!input) throw std::runtime_error("Cannot open the checked-in golden manifest.");
    std::vector<Case> cases;
    for (std::string line; std::getline(input, line);) {
        if (line.empty() || line.front() == '#') continue;
        Case entry;
        std::string selected, result, extra;
        std::istringstream fields(line);
        if (!(fields >> entry.id >> entry.fixture >> entry.target.width >> entry.target.height
              >> entry.options.minimum_area >> selected >> entry.options.anchor.x >> entry.options.anchor.y
              >> entry.expected.x >> entry.expected.y >> entry.expected.width >> entry.expected.height
              >> entry.reference >> result) || (fields >> extra))
            throw std::runtime_error("Invalid golden manifest row: " + line);
        entry.options.ratio = {entry.target.width, entry.target.height};
        entry.options.preference = preference(selected);
        if (result != "ok" && result != "infeasible") throw std::runtime_error("Invalid golden result: " + result);
        entry.infeasible = result == "infeasible";
        cases.push_back(std::move(entry));
    }
    if (cases.empty()) throw std::runtime_error("Golden manifest must not be empty.");
    return cases;
}

const rasterutility::Image& SourceCache::get(const std::string& fixture) {
    if (name_ != fixture) {
        image_.reset();
        image_ = std::make_unique<rasterutility::Image>(rasterutility::load_image(root_ / "sources" / fixture));
        if (image_->size() != source_size) throw std::runtime_error("Golden source must be exactly 6144 by 6144 pixels.");
        name_ = fixture;
    }
    return *image_;
}
} // namespace golden
