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
project(RasterUtility VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(cmake/Dependencies.cmake)
include(cmake/Coverage.cmake)
include(adapters/default/DefaultAdapters.cmake)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
set(RASTERUTILITY_DISTRIBUTION STATIC CACHE STRING "Distribution: STATIC (bundled) or SHARED (core only)")
set_property(CACHE RASTERUTILITY_DISTRIBUTION PROPERTY STRINGS STATIC SHARED)
if(NOT RASTERUTILITY_DISTRIBUTION MATCHES "^(STATIC|SHARED)$")
    message(FATAL_ERROR "RASTERUTILITY_DISTRIBUTION must be STATIC or SHARED")
endif()
set(default_tests OFF)
if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    set(default_tests ON)
endif()
set(default_adapters OFF)
if(RASTERUTILITY_DISTRIBUTION STREQUAL "STATIC")
    set(default_adapters ON)
endif()
option(RASTERUTILITY_BUILD_TESTS "Build core unit tests" ${default_tests})
option(RASTERUTILITY_BUILD_INTEGRATION_TESTS "Build tests with their own default backend dependencies" ${RASTERUTILITY_BUILD_TESTS})
option(RASTERUTILITY_BUILD_ADAPTERS "Build supplied adapters locally (always included in STATIC)" ${default_adapters})
option(RASTERUTILITY_BUILD_EXAMPLES "Build conversion and API examples" ${default_tests})
option(RASTERUTILITY_COVERAGE "Instrument library code for LLVM coverage" OFF)
if(CMAKE_CROSSCOMPILING AND (RASTERUTILITY_BUILD_TESTS OR RASTERUTILITY_BUILD_INTEGRATION_TESTS))
    message(FATAL_ERROR "Cross builds require both test options OFF; run tests on a host build")
endif()

add_library(rasterutility ${RASTERUTILITY_DISTRIBUTION} src/image.cpp src/crop.cpp src/operations.cpp src/io.cpp)
add_library(RasterUtility::RasterUtility ALIAS rasterutility)
add_library(RasterUtility::Core ALIAS rasterutility)
set_target_properties(rasterutility PROPERTIES EXPORT_NAME RasterUtility CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
target_compile_features(rasterutility PUBLIC cxx_std_20)
target_sources(rasterutility PUBLIC FILE_SET HEADERS BASE_DIRS include FILES
    include/rasterutility/raster_utility.hpp include/rasterutility/export.hpp)
set(rasterutility_targets rasterutility)
if(RASTERUTILITY_DISTRIBUTION STREQUAL "SHARED")
    target_compile_definitions(rasterutility PUBLIC RASTERUTILITY_SHARED PRIVATE RASTERUTILITY_BUILDING_CORE)
    set_target_properties(rasterutility PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})
endif()

if(RASTERUTILITY_DISTRIBUTION STREQUAL "STATIC" OR RASTERUTILITY_BUILD_ADAPTERS
        OR RASTERUTILITY_BUILD_INTEGRATION_TESTS OR RASTERUTILITY_BUILD_EXAMPLES)
    rasterutility_dependencies()
    if(RASTERUTILITY_DISTRIBUTION STREQUAL "STATIC")
        target_sources(rasterutility PRIVATE adapters/default/resize.cpp adapters/default/codec.cpp
            adapters/default/svg.cpp adapters/default/stb.cpp adapters/default/default_adapters.cpp)
        target_include_directories(rasterutility PRIVATE src)
        target_include_directories(rasterutility SYSTEM PRIVATE "${stb_SOURCE_DIR}" "${stb_resize_SOURCE_DIR}")
        target_link_libraries(rasterutility PRIVATE "$<BUILD_INTERFACE:lunasvg::lunasvg>" "$<BUILD_INTERFACE:webp>")
        find_package(Threads REQUIRED)
        target_link_libraries(rasterutility PUBLIC Threads::Threads)
        if(UNIX)
            target_link_libraries(rasterutility PUBLIC m ${CMAKE_DL_LIBS})
        endif()
        # The merged archive already contains backend objects. Keep their usage
        # requirements for compilation, but expose only system libraries to callers.
        set_property(TARGET rasterutility PROPERTY INTERFACE_LINK_LIBRARIES Threads::Threads)
        if(UNIX)
            set_property(TARGET rasterutility APPEND PROPERTY INTERFACE_LINK_LIBRARIES m ${CMAKE_DL_LIBS})
        endif()
        set(bundle_targets webp sharpyuv lunasvg plutovg)
        if(TARGET cpufeatures-webp)
            list(APPEND bundle_targets cpufeatures-webp)
        endif()
        set(bundle_archives)
        foreach(dependency IN LISTS bundle_targets)
            list(APPEND bundle_archives "$<TARGET_FILE:${dependency}>")
        endforeach()
        # LINK_DEPENDS is ignored for static targets by some generators. A generated
        # translation unit gives every librarian a real file dependency on the inputs.
        set(bundle_stamp "${CMAKE_CURRENT_BINARY_DIR}/bundle-$<CONFIG>.cpp")
        add_custom_command(OUTPUT "${bundle_stamp}"
            COMMAND "${CMAKE_COMMAND}" "-DOUTPUT=${bundle_stamp}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ArchiveDependency.cmake"
            DEPENDS ${bundle_targets} ${bundle_archives}
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/MergeArchives.cmake"
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ArchiveDependency.cmake" VERBATIM)
        target_sources(rasterutility PRIVATE "${bundle_stamp}")
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bundle-$<CONFIG>.json" CONTENT
            "{\"archive\":\"$<TARGET_FILE:rasterutility>\",\"dependency\":\"$<TARGET_FILE:webp>\"}\n")
        add_custom_command(TARGET rasterutility POST_BUILD
            COMMAND "${CMAKE_COMMAND}" "-DOUTPUT=$<TARGET_FILE:rasterutility>" "-DARCHIVER=${CMAKE_AR}"
                "-DAPPLE_TARGET=${APPLE}" "-DARCHIVES=${bundle_archives}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/MergeArchives.cmake" VERBATIM)
        add_library(rasterutility_adapters INTERFACE)
        add_library(RasterUtility::Adapters ALIAS rasterutility_adapters)
        target_link_libraries(rasterutility_adapters INTERFACE RasterUtility::Core)
        set_source_files_properties(adapters/default/stb.cpp PROPERTIES COMPILE_OPTIONS
            "$<IF:$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>,/w,-w>")
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
            set_property(SOURCE adapters/default/stb.cpp APPEND PROPERTY COMPILE_OPTIONS
                "$<IF:$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>,/clang:-ffp-contract=off,-ffp-contract=off>")
        elseif(MSVC)
            set_property(SOURCE adapters/default/stb.cpp APPEND PROPERTY COMPILE_OPTIONS /fp:precise)
        endif()
    else()
        rasterutility_add_default_adapters(rasterutility_adapters
            WEBP_TARGET webp LUNASVG_TARGET lunasvg::lunasvg
            STB_INCLUDE_DIR "${stb_SOURCE_DIR}" STB_RESIZE_INCLUDE_DIR "${stb_resize_SOURCE_DIR}")
        list(APPEND rasterutility_targets rasterutility_adapters)
    endif()
endif()
foreach(library IN LISTS rasterutility_targets)
    if(MSVC)
        target_compile_options(${library} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${library} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
endforeach()

if(RASTERUTILITY_BUILD_TESTS OR RASTERUTILITY_BUILD_INTEGRATION_TESTS)
    enable_testing()
    rasterutility_test_dependency()
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
    include(Catch)
endif()
if(RASTERUTILITY_BUILD_TESTS)
    add_executable(rasterutility_tests tests/crop_tests.cpp tests/inversion_tests.cpp)
    target_link_libraries(rasterutility_tests PRIVATE RasterUtility::Core Catch2::Catch2WithMain)
    catch_discover_tests(rasterutility_tests DISCOVERY_MODE PRE_TEST PROPERTIES LABELS unit)
endif()
if(RASTERUTILITY_BUILD_INTEGRATION_TESTS)
    add_executable(rasterutility_integration_tests tests/image_tests.cpp tests/pipeline_tests.cpp tests/fixture_writer.cpp)
    target_include_directories(rasterutility_integration_tests SYSTEM PRIVATE "${stb_SOURCE_DIR}")
    target_link_libraries(rasterutility_integration_tests PRIVATE RasterUtility::Adapters Catch2::Catch2WithMain)
    catch_discover_tests(rasterutility_integration_tests DISCOVERY_MODE PRE_TEST PROPERTIES LABELS integration)
    add_executable(rasterutility_golden_tests tests/golden_tests.cpp tests/golden_support.cpp)
    target_link_libraries(rasterutility_golden_tests PRIVATE RasterUtility::Adapters Catch2::Catch2WithMain)
    target_compile_definitions(rasterutility_golden_tests PRIVATE
        RASTERUTILITY_GOLDEN_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden"
        RASTERUTILITY_GOLDEN_FAILURES="${CMAKE_CURRENT_BINARY_DIR}/golden-failures")
    add_test(NAME rasterutility.golden COMMAND rasterutility_golden_tests "[diagnostic]")
    add_test(NAME rasterutility.artistic_goldens COMMAND rasterutility_golden_tests "[artwork]")
    set_tests_properties(rasterutility.golden PROPERTIES LABELS "integration;golden" TIMEOUT 900 RUN_SERIAL TRUE)
    set_tests_properties(rasterutility.artistic_goldens PROPERTIES LABELS "integration;golden;artwork" TIMEOUT 900 RUN_SERIAL TRUE)
    find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
    add_test(NAME rasterutility.golden_assets COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/verify_goldens.py")
    set_tests_properties(rasterutility.golden_assets PROPERTIES LABELS "integration;golden;artwork" TIMEOUT 30)
    set_tests_properties(rasterutility.golden rasterutility.artistic_goldens PROPERTIES DEPENDS rasterutility.golden_assets)
    add_executable(rasterutility_update_goldens EXCLUDE_FROM_ALL tests/update_goldens.cpp tests/golden_support.cpp tests/fixture_writer.cpp)
    target_include_directories(rasterutility_update_goldens SYSTEM PRIVATE "${stb_SOURCE_DIR}")
    target_link_libraries(rasterutility_update_goldens PRIVATE RasterUtility::Adapters)
endif()
if(RASTERUTILITY_BUILD_EXAMPLES)
    add_executable(rasterutility_convert examples/convert.cpp)
    target_link_libraries(rasterutility_convert PRIVATE RasterUtility::Adapters)
    add_executable(rasterutility_api_example examples/api_usage.cpp)
    target_link_libraries(rasterutility_api_example PRIVATE RasterUtility::Adapters)
endif()
if(RASTERUTILITY_COVERAGE)
    rasterutility_enable_coverage()
endif()

set(binary_component ${RASTERUTILITY_DISTRIBUTION})
install(TARGETS rasterutility EXPORT RasterUtilityTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT ${binary_component}
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT ${binary_component}
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT ${binary_component}
    FILE_SET HEADERS COMPONENT ${binary_component})
install(EXPORT RasterUtilityTargets NAMESPACE RasterUtility:: DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/RasterUtility" COMPONENT ${binary_component})
configure_package_config_file(cmake/RasterUtilityConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/RasterUtilityConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/RasterUtility")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/RasterUtilityConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/RasterUtilityConfig.cmake" "${CMAKE_CURRENT_BINARY_DIR}/RasterUtilityConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/RasterUtility" COMPONENT ${binary_component})

# Keep the existing adapter package/target names usable with both distributions.
configure_package_config_file(cmake/RasterUtilityAdaptersConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/RasterUtilityAdaptersConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/RasterUtilityAdapters")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/RasterUtilityAdaptersConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
set(adapter_component AdapterSources)
if(RASTERUTILITY_DISTRIBUTION STREQUAL "STATIC")
    set(adapter_component STATIC)
endif()
install(FILES include/rasterutility/adapters.hpp DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/rasterutility" COMPONENT ${adapter_component})
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/RasterUtilityAdaptersConfig.cmake" "${CMAKE_CURRENT_BINARY_DIR}/RasterUtilityAdaptersConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/RasterUtilityAdapters" COMPONENT ${adapter_component})
install(DIRECTORY adapters/default/ DESTINATION "${CMAKE_INSTALL_DATADIR}/RasterUtility/default-adapters"
    COMPONENT AdapterSources FILES_MATCHING PATTERN "*.cpp" PATTERN "*.cmake")
install(FILES src/validation.hpp DESTINATION "${CMAKE_INSTALL_DATADIR}/RasterUtility/default-adapters" COMPONENT AdapterSources)
install(FILES THIRD_PARTY_NOTICES.md DESTINATION "${CMAKE_INSTALL_DATADIR}/RasterUtility" COMPONENT ${adapter_component})
if(RASTERUTILITY_DISTRIBUTION STREQUAL "STATIC")
    rasterutility_install_backend_licenses(STATIC)
endif()
install(FILES docs/API.md docs/DISTRIBUTION.md docs/API.html docs/DISTRIBUTION.html docs/ARCHITECTURE.md
    DESTINATION "${CMAKE_INSTALL_DATADIR}/RasterUtility/docs" COMPONENT ${binary_component})
install(FILES README.md VALIDATION.md DESTINATION "${CMAKE_INSTALL_DATADIR}/RasterUtility" COMPONENT ${binary_component})

if(PROJECT_IS_TOP_LEVEL)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)
    set(CPACK_COMPONENTS_ALL ${binary_component})
    if(RASTERUTILITY_DISTRIBUTION STREQUAL "SHARED")
        list(APPEND CPACK_COMPONENTS_ALL AdapterSources)
    endif()
    set(package_platform "${CMAKE_SYSTEM_NAME}")
    set(package_arch "${CMAKE_SYSTEM_PROCESSOR}")
    if(CMAKE_OSX_ARCHITECTURES)
        string(REPLACE ";" "_" package_arch "${CMAKE_OSX_ARCHITECTURES}")
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        string(TOLOWER "${CMAKE_OSX_SYSROOT}" sdk)
        if(sdk MATCHES "iphonesimulator")
            string(APPEND package_platform "-simulator")
        else()
            string(APPEND package_platform "-device")
        endif()
    endif()
    set(RASTERUTILITY_SOURCE_COMMIT "$ENV{GITHUB_SHA}" CACHE STRING "Source revision recorded in distribution metadata")
    if(NOT RASTERUTILITY_SOURCE_COMMIT)
        set(RASTERUTILITY_SOURCE_COMMIT unknown)
    endif()
    set(manifest_distribution ${RASTERUTILITY_DISTRIBUTION})
    set(manifest_system ${package_platform})
    set(manifest_arch ${package_arch})
    set(manifest_config "$<CONFIG>")
    configure_file(cmake/distribution.json.in binary-metadata.json.in @ONLY)
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/metadata/$<CONFIG>/distribution.json"
        INPUT "${CMAKE_CURRENT_BINARY_DIR}/binary-metadata.json.in")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/metadata/$<CONFIG>/distribution.json"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/RasterUtility" COMPONENT ${binary_component})
    set(manifest_distribution AdapterSources)
    set(manifest_system Any)
    set(manifest_arch Any)
    set(manifest_config Source)
    configure_file(cmake/distribution.json.in adapter-sources.json @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/adapter-sources.json"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/RasterUtility" COMPONENT AdapterSources)
    set(CPACK_ARCHIVE_ADAPTERSOURCES_FILE_NAME "RasterUtility-${PROJECT_VERSION}-AdapterSources")
    set(CPACK_PACKAGE_FILE_NAME "RasterUtility-${PROJECT_VERSION}-${package_platform}-${package_arch}-${CMAKE_BUILD_TYPE}")
    configure_file(cmake/CPackProjectConfig.cmake.in CPackProjectConfig.cmake @ONLY)
    set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_BINARY_DIR}/CPackProjectConfig.cmake")
    include(CPack)
endif()
