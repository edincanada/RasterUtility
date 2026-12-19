# Copyright 2026 Ed Arvelaez
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

# Consumer-owned adapter build: this helper never downloads or discovers dependencies.
function(rasterutility_add_default_adapters target)
    cmake_parse_arguments(PARSE_ARGV 1 adapter "" "WEBP_TARGET;LUNASVG_TARGET;STB_INCLUDE_DIR;STB_RESIZE_INCLUDE_DIR" "")
    if(adapter_UNPARSED_ARGUMENTS OR adapter_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "Invalid arguments to rasterutility_add_default_adapters")
    endif()
    foreach(required WEBP_TARGET LUNASVG_TARGET STB_INCLUDE_DIR STB_RESIZE_INCLUDE_DIR)
        if(NOT adapter_${required})
            message(FATAL_ERROR "rasterutility_add_default_adapters requires ${required}")
        endif()
    endforeach()
    if(NOT TARGET RasterUtility::Core OR NOT TARGET ${adapter_WEBP_TARGET} OR NOT TARGET ${adapter_LUNASVG_TARGET})
        message(FATAL_ERROR "Create the Core, WebP and LunaSVG targets before adding the default adapters")
    endif()
    set(source_dir "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    add_library(${target} STATIC
        "${source_dir}/codec.cpp" "${source_dir}/resize.cpp" "${source_dir}/svg.cpp"
        "${source_dir}/stb.cpp" "${source_dir}/default_adapters.cpp")
    target_compile_features(${target} PUBLIC cxx_std_20)
    if(EXISTS "${source_dir}/../../../include/rasterutility/adapters.hpp")
        target_include_directories(${target} PUBLIC "${source_dir}/../../../include")
    else()
        target_include_directories(${target} PUBLIC "${source_dir}/../../include")
    endif()
    if(NOT EXISTS "${source_dir}/validation.hpp")
        target_include_directories(${target} PRIVATE "${source_dir}/../../src")
    endif()
    target_include_directories(${target} SYSTEM PRIVATE "${adapter_STB_INCLUDE_DIR}" "${adapter_STB_RESIZE_INCLUDE_DIR}")
    target_link_libraries(${target} PUBLIC RasterUtility::Core PRIVATE ${adapter_WEBP_TARGET} ${adapter_LUNASVG_TARGET})
    set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_EXTENSIONS OFF)
    # Preserve deterministic resize output across compiler configurations.
    if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        set_property(SOURCE "${source_dir}/stb.cpp" APPEND PROPERTY COMPILE_OPTIONS /w)
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            set_property(SOURCE "${source_dir}/stb.cpp" APPEND PROPERTY COMPILE_OPTIONS /clang:-ffp-contract=off)
        else()
            set_property(SOURCE "${source_dir}/stb.cpp" APPEND PROPERTY COMPILE_OPTIONS /fp:precise)
        endif()
    else()
        set_property(SOURCE "${source_dir}/stb.cpp" APPEND PROPERTY COMPILE_OPTIONS -w -ffp-contract=off)
    endif()
    if(NOT TARGET RasterUtility::Adapters)
        add_library(RasterUtility::Adapters ALIAS ${target})
    endif()
endfunction()
