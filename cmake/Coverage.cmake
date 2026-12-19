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

function(rasterutility_enable_coverage)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "Coverage requires Clang/AppleClang, llvm-cov, llvm-profdata and Python 3.")
    endif()
    if(NOT RASTERUTILITY_BUILD_TESTS OR NOT RASTERUTILITY_BUILD_INTEGRATION_TESTS OR NOT RASTERUTILITY_DISTRIBUTION STREQUAL "STATIC")
        message(FATAL_ERROR "Coverage requires the STATIC distribution and both test targets enabled.")
    endif()
    if(MSVC)
        foreach(library IN LISTS rasterutility_targets)
            target_compile_options(${library} PRIVATE /clang:-fprofile-instr-generate /clang:-fcoverage-mapping)
        endforeach()
        set_property(SOURCE adapters/default/stb.cpp APPEND PROPERTY COMPILE_OPTIONS /clang:-fno-profile-instr-generate /clang:-fno-coverage-mapping)
        target_link_options(rasterutility INTERFACE /INCREMENTAL:NO)
        foreach(test_target rasterutility_tests rasterutility_integration_tests rasterutility_golden_tests)
            if(NOT TARGET ${test_target})
                continue()
            endif()
            target_compile_options(${test_target} PRIVATE /clang:-fprofile-instr-generate /clang:-fcoverage-mapping)
            target_link_options(${test_target} PRIVATE /INCREMENTAL:NO)
        endforeach()
    else()
        foreach(library IN LISTS rasterutility_targets)
            target_compile_options(${library} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        endforeach()
        set_property(SOURCE adapters/default/stb.cpp APPEND PROPERTY COMPILE_OPTIONS -fno-profile-instr-generate -fno-coverage-mapping)
        target_link_options(rasterutility INTERFACE -fprofile-instr-generate)
    endif()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    get_filename_component(compiler_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_program(LLVM_COV NAMES llvm-cov HINTS "${compiler_bin}" REQUIRED)
    find_program(LLVM_PROFDATA NAMES llvm-profdata HINTS "${compiler_bin}" REQUIRED)
    add_custom_target(coverage
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/scripts/coverage.py"
            --binary "$<TARGET_FILE:rasterutility_tests>" --binary "$<TARGET_FILE:rasterutility_integration_tests>" --source "${PROJECT_SOURCE_DIR}"
            --output "${PROJECT_BINARY_DIR}/coverage" --llvm-cov "${LLVM_COV}" --llvm-profdata "${LLVM_PROFDATA}"
        DEPENDS rasterutility_tests rasterutility_integration_tests USES_TERMINAL VERBATIM)
endfunction()
