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

# Flatten archives into one real archive, preserving members with duplicate names.
# Called after the ordinary archive rule; ArchiveDependency tracks backend inputs.
set(merged "${OUTPUT}.merged")
get_filename_component(archiver_name "${ARCHIVER}" NAME)
if(APPLE_TARGET)
    execute_process(COMMAND /usr/bin/libtool -static -o "${merged}" "${OUTPUT}" ${ARCHIVES}
        COMMAND_ERROR_IS_FATAL ANY)
elseif(archiver_name MATCHES "^(lib|llvm-lib)(\\.exe)?$")
    execute_process(COMMAND "${ARCHIVER}" /NOLOGO "/OUT:${merged}" "${OUTPUT}" ${ARCHIVES}
        COMMAND_ERROR_IS_FATAL ANY)
else()
    set(script "CREATE \"${merged}\"\nADDLIB \"${OUTPUT}\"\n")
    foreach(archive IN LISTS ARCHIVES)
        string(APPEND script "ADDLIB \"${archive}\"\n")
    endforeach()
    string(APPEND script "SAVE\nEND\n")
    file(WRITE "${OUTPUT}.mri" "${script}")
    execute_process(COMMAND "${ARCHIVER}" -M INPUT_FILE "${OUTPUT}.mri" COMMAND_ERROR_IS_FATAL ANY)
endif()
file(RENAME "${merged}" "${OUTPUT}")
