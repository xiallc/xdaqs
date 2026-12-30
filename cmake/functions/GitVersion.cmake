# SPDX-License-Identifier: Apache-2.0

# Copyright 2024 XIA LLC, All rights reserved.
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

# @file GitVersion.cmake
# @brief Generates a semantic version from the information available from git tags. We
#        follow the Semantic Version 2.0.0 spec. (https://semver.org/spec/v2.0.0.html)
#
# Modified from
# https://github.com/khozaei/gsmapp/tree/29bfdcfe8c758525560cff934e928cc529e5c49f
#
function(get_semver)
    macro(set_dev_fallback warning_msg)
        message(STATUS "${warning_msg} - Falling back to 0.0.0-dev")
        set(PROJECT_VERSION_MAJOR 0 PARENT_SCOPE)
        set(PROJECT_VERSION_MINOR 0 PARENT_SCOPE)
        set(PROJECT_VERSION_PATCH 0 PARENT_SCOPE)
        set(PROJECT_VERSION_BUILD "dev" PARENT_SCOPE)
        set(XDAQS_SEMVER "0.0.0-dev" PARENT_SCOPE)
        set(GIT_HASH "unknown-commit" PARENT_SCOPE)
    endmacro()

    find_package(Git QUIET)
    if (NOT Git_FOUND)
        set_dev_fallback("git not found")
        return()
    endif ()

    execute_process(
            COMMAND ${GIT_EXECUTABLE} describe --tags --candidates=1 --always --dirty=-dirty
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            OUTPUT_VARIABLE GIT_TAG
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE GIT_RESULT
            ERROR_QUIET
            )

    if (NOT GIT_RESULT EQUAL 0)
        set_dev_fallback("git describe failed - check repo")
        return()
    endif ()

    execute_process(
            COMMAND ${GIT_EXECUTABLE} rev-parse HEAD
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            OUTPUT_VARIABLE CURRENT_GIT_HASH
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE HASH_RESULT
            ERROR_QUIET
            )

    if (HASH_RESULT EQUAL 0 AND NOT CURRENT_GIT_HASH STREQUAL "")
        set(GIT_HASH "${CURRENT_GIT_HASH}" PARENT_SCOPE)
    else ()
        set(GIT_HASH "unknown-commit" PARENT_SCOPE)
    endif ()

    if (GIT_TAG MATCHES "^v?([0-9]+)\\.([0-9]+)\\.([0-9]+)(.+)?$")
        set(PROJECT_VERSION_MAJOR "${CMAKE_MATCH_1}" PARENT_SCOPE)
        set(PROJECT_VERSION_MINOR "${CMAKE_MATCH_2}" PARENT_SCOPE)
        set(PROJECT_VERSION_PATCH "${CMAKE_MATCH_3}" PARENT_SCOPE)

        set(LOCAL_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")

        if (NOT "${CMAKE_MATCH_4}" STREQUAL "")
            string(SUBSTRING "${CMAKE_MATCH_4}" 1 -1 CMAKE_MATCH_4)
            string(REPLACE "-" ";" CMAKE_MATCH_4 "${CMAKE_MATCH_4}")
            list(JOIN CMAKE_MATCH_4 "." CMAKE_MATCH_4)
            set(PROJECT_VERSION_BUILD "${CMAKE_MATCH_4}" PARENT_SCOPE)
            string(APPEND LOCAL_VERSION "+${CMAKE_MATCH_4}")
        else ()
            set(PROJECT_VERSION_BUILD "" PARENT_SCOPE)
        endif ()
    else ()
        message(STATUS "no semver, set from describe")
        set(PROJECT_VERSION_MAJOR 0 PARENT_SCOPE)
        set(PROJECT_VERSION_MINOR 0 PARENT_SCOPE)
        set(PROJECT_VERSION_PATCH 0 PARENT_SCOPE)
        string(REPLACE "-" "." GIT_TAG "${GIT_TAG}")
        set(PROJECT_VERSION_BUILD "${GIT_TAG}" PARENT_SCOPE)
        set(LOCAL_VERSION "0.0.0+${GIT_TAG}")
    endif ()
    message(STATUS "Project Version: ${LOCAL_VERSION}")
    set(XDAQS_SEMVER ${LOCAL_VERSION} PARENT_SCOPE)
endfunction()