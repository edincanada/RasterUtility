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
namespace detail {
std::vector<std::uint8_t> read_file(const std::filesystem::path& path, ResourceLimits limits) {
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if (!stream) throw Error(ErrorCode::io_error, "Cannot open the input file.");
    const auto length = stream.tellg();
    if (length < 0) throw Error(ErrorCode::io_error, "Cannot determine the input file length.");
    if (static_cast<std::uint64_t>(length) > limits.max_input_bytes)
        throw Error(ErrorCode::resource_limit, "Input file exceeds the configured byte limit.");
    validate_input(static_cast<std::size_t>(length), limits);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
        throw Error(ErrorCode::io_error, "Cannot read the complete input file.");
    return bytes;
}
} // namespace detail

} // namespace rasterutility
