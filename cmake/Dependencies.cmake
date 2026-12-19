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

include(FetchContent)

function(rasterutility_dependencies)
    # Exclude upstream install rules as well as unused build targets.
    set(BUILD_SHARED_LIBS OFF)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(LUNASVG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(LUNASVG_DISABLE_LOAD_SYSTEM_FONTS ON CACHE BOOL "" FORCE)
    set(LUNASVG_DISABLE_EXTERNAL_RESOURCES ON CACHE BOOL "" FORCE)
    foreach(feature ANIM_UTILS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO WEBPMUX EXTRAS LIBWEBPMUX WEBP_JS)
        set(WEBP_BUILD_${feature} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(WEBP_ENABLE_SIMD ON CACHE BOOL "" FORCE)
    FetchContent_Declare(webp SYSTEM EXCLUDE_FROM_ALL GIT_REPOSITORY https://github.com/webmproject/libwebp.git
        GIT_TAG b7e29b9d75bd31422b00c2a446d49d7af06c328d) # v1.6.0
    FetchContent_Declare(lunasvg SYSTEM EXCLUDE_FROM_ALL GIT_REPOSITORY https://github.com/sammycage/lunasvg.git
        GIT_TAG 83c58df8103dc7dca423dfd824992af94d49bed6) # v3.5.0; includes pinned plutovg submodule
    FetchContent_Declare(stb SYSTEM GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7)
    FetchContent_Declare(stb_resize SYSTEM GIT_REPOSITORY https://github.com/nothings/stb_image_resize.git
        GIT_TAG a4f303e34a92d1410d510cbe85a1781ce4b8c9fd)
    FetchContent_MakeAvailable(webp lunasvg stb stb_resize)
    set(webp_SOURCE_DIR "${webp_SOURCE_DIR}" PARENT_SCOPE)
    set(lunasvg_SOURCE_DIR "${lunasvg_SOURCE_DIR}" PARENT_SCOPE)
    set(stb_SOURCE_DIR "${stb_SOURCE_DIR}" PARENT_SCOPE)
    set(stb_resize_SOURCE_DIR "${stb_resize_SOURCE_DIR}" PARENT_SCOPE)
endfunction()

function(rasterutility_install_backend_licenses component)
    install(FILES "${webp_SOURCE_DIR}/COPYING" DESTINATION share/RasterUtility/licenses RENAME libwebp.txt COMPONENT ${component})
    install(FILES "${lunasvg_SOURCE_DIR}/LICENSE" DESTINATION share/RasterUtility/licenses RENAME lunasvg.txt COMPONENT ${component})
    install(FILES "${lunasvg_SOURCE_DIR}/plutovg/LICENSE" DESTINATION share/RasterUtility/licenses RENAME plutovg.txt COMPONENT ${component})
    install(FILES "${stb_SOURCE_DIR}/LICENSE" DESTINATION share/RasterUtility/licenses RENAME stb.txt COMPONENT ${component})
    install(FILES "${stb_resize_SOURCE_DIR}/LICENSE" DESTINATION share/RasterUtility/licenses RENAME stb_image_resize.txt COMPONENT ${component})
endfunction()

function(rasterutility_test_dependency)
    set(BUILD_SHARED_LIBS OFF)
    set(CATCH_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
    set(CATCH_INSTALL_EXTRAS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(Catch2 SYSTEM EXCLUDE_FROM_ALL GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG 5010924c4d8e912e64fd64a11819eecacf572c06) # v3.16.1
    FetchContent_MakeAvailable(Catch2)
    set(catch2_SOURCE_DIR "${catch2_SOURCE_DIR}" PARENT_SCOPE)
endfunction()
