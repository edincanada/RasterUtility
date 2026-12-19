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

cmake_minimum_required(VERSION 4.0)
project(RasterUtilityConsumer LANGUAGES CXX)
find_package(RasterUtility 0.1 CONFIG REQUIRED)
option(RASTERUTILITY_CONSUMER_ADAPTERS "Exercise optional supplied adapters" ON)
add_executable(core_consumer core.cpp)
target_link_libraries(core_consumer PRIVATE RasterUtility::Core)
if(RASTERUTILITY_CONSUMER_ADAPTERS)
    find_package(RasterUtilityAdapters 0.1 CONFIG REQUIRED)
    if(RasterUtility_DISTRIBUTION STREQUAL "SHARED")
        # This executable owns dependency selection. The shipped helper only compiles sources.
        include(Backends.cmake)
        rasterutility_add_default_adapters(consumer_adapters
            WEBP_TARGET webp LUNASVG_TARGET lunasvg::lunasvg
            STB_INCLUDE_DIR "${stb_SOURCE_DIR}" STB_RESIZE_INCLUDE_DIR "${stb_resize_SOURCE_DIR}")
    endif()
    add_executable(consumer main.cpp)
    target_link_libraries(consumer PRIVATE RasterUtility::Adapters)
endif()
set(RASTERUTILITY_RAW_ARCHIVE "" CACHE FILEPATH "Also link a bundled archive directly, without imported library targets")
if(RASTERUTILITY_RAW_ARCHIVE)
    find_package(Threads REQUIRED)
    add_executable(raw_consumer main.cpp)
    target_compile_features(raw_consumer PRIVATE cxx_std_20)
    target_include_directories(raw_consumer PRIVATE "${RASTERUTILITY_RAW_INCLUDE}")
    target_link_libraries(raw_consumer PRIVATE "${RASTERUTILITY_RAW_ARCHIVE}" Threads::Threads)
    if(UNIX)
        target_link_libraries(raw_consumer PRIVATE m ${CMAKE_DL_LIBS})
    endif()
endif()
