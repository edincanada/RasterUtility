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

// The installed CMake target supplies RASTERUTILITY_SHARED for DLL consumers.
#if defined(_WIN32) && defined(RASTERUTILITY_SHARED)
#  if defined(RASTERUTILITY_BUILDING_CORE)
#    define RASTERUTILITY_API __declspec(dllexport)
#  else
#    define RASTERUTILITY_API __declspec(dllimport)
#  endif
#elif defined(RASTERUTILITY_SHARED)
#  define RASTERUTILITY_API __attribute__((visibility("default")))
#else
#  define RASTERUTILITY_API
#endif
