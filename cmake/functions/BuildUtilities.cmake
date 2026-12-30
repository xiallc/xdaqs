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

# @file build_utilities.cmake
# @brief Collects useful cmake functions for various purposes

# Functions that handle configuration and various build options.
#
# Note: We set the protocols and libraries twice because we need those values both
#       locally and in the parent scope. Setting just the parent scope prevents the
#       checks on the devices from executing properly.
#       See https://stackoverflow.com/q/34028300


function(apply_business_logic)
    list(APPEND options ${XDAQS_DEVICES} ${XDAQS_PROTOCOLS} ${XDAQS_MISC_OPTIONS})
    foreach (option ${options})
        if (${option})
            set(${option} ON PARENT_SCOPE)
        else ()
            set(${option} OFF PARENT_SCOPE)
        endif ()
    endforeach ()
endfunction()

# A function to configure compiler options that will be used to compile any of the
# source code within the project.
macro(configure_compiler_options)
    add_library(xdaqs_compiler_flags INTERFACE)

    target_compile_features(xdaqs_compiler_flags INTERFACE cxx_std_20)

    # Because we're enforcing -02 on all our builds (release and debug), we need to strip out
    # conflicting options so that all our externals configure and build properly.
    if (CMAKE_C_COMPILER_ID STREQUAL "MSVC")
        string(REGEX REPLACE "/Od" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
        string(REGEX REPLACE "/RTC1" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
        string(REGEX REPLACE "/Od" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
        string(REGEX REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
        string(REGEX REPLACE "/O2" "" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")
        string(REGEX REPLACE "/O2" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
    else ()
        string(REGEX REPLACE "-O3" "" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")
        string(REGEX REPLACE "-O3" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
    endif ()

    # Enforce -O2 and strict warnings for BOTH C and C++ across ALL build types
    target_compile_options(xdaqs_compiler_flags INTERFACE
                           $<$<OR:$<C_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:Clang>>:-O2;-Wall;-Wextra;-Werror>
                           $<$<OR:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>:/O2;/W4;/WX>
                           )

    # Coverage handling
    if (CMAKE_COVERAGE MATCHES "Y")
        target_compile_options(xdaqs_compiler_flags INTERFACE
                               $<$<CONFIG:Debug>:--coverage>
                               )
        target_link_options(xdaqs_compiler_flags INTERFACE
                            $<$<CONFIG:Debug>:--coverage>
                            )
    endif ()

    target_link_libraries(xdaqs_compiler_flags INTERFACE
                          Threads::Threads
                          $<$<NOT:$<BOOL:${WIN32}>>:m>
                          )

    target_include_directories(xdaqs_compiler_flags INTERFACE
                               $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated/include/>
                               )

    add_library(xdaqs_external_flags INTERFACE)
    target_compile_options(xdaqs_external_flags INTERFACE
                           $<$<OR:$<C_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:Clang>>:-O2;-w>
                           $<$<OR:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>:/O2;/W0>
                           )
endmacro()

function(configure_install_path)
    if (CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
        if (CMAKE_SYSTEM_NAME MATCHES "Linux" OR CMAKE_SYSTEM_NAME MATCHES "FreeBSD")
            set(BASE_INSTALL_PATH "${CMAKE_INSTALL_PREFIX}")
        elseif (WIN32)
            set(BASE_INSTALL_PATH "$ENV{ProgramW6432}")
            if (NOT BASE_INSTALL_PATH)
                set(BASE_INSTALL_PATH "$ENV{ProgramFiles}")
            endif ()
        endif ()
        set(CMAKE_INSTALL_PREFIX
            "${BASE_INSTALL_PATH}/xia/${PROJECT_NAME}/${XDAQS_SEMVER}"
            CACHE PATH "Default install path" FORCE)
    endif ()
    message(STATUS "Install Path: ${CMAKE_INSTALL_PREFIX}")
endfunction()

# Defines all the options that the we need to handle
function(define_options)
    # Define the devices
    set(XDAQS_DEVICES XDAQS_PIXIE_LINK PARENT_SCOPE)
    option(XDAQS_PIXIE_LINK "Include Pixie Link support" ON)

    # Define the protocols
    set(XDAQS_PROTOCOLS XDAQS_NETWORK PARENT_SCOPE)
    option(XDAQS_NETWORK "Include network interface" ON)

    # Define Miscellaneous Build Options
    set(XDAQS_MISC_OPTIONS XDAQS_EXAMPLES XDAQS_SIGN XDAQS_TESTS XDAQS_TOOLS PARENT_SCOPE)
    option(XDAQS_EXAMPLES "Build example programs" ON)
    option(XDAQS_TESTS "Build test programs" ON)
    option(XDAQS_TOOLS "Build tools like omnitool" ON)
    option(XDAQS_SIGN "Sign the exe and dll in Windows" OFF)
endfunction()

# from https://stackoverflow.com/a/72504367
macro(sign_code target)
    if ((CMAKE_HOST_SYSTEM_NAME MATCHES "Windows")
         AND XDAQS_SIGN)
        find_package(signtool REQUIRED)
        if (signtool_EXECUTABLE)
            add_custom_command(TARGET ${target}
                               POST_BUILD
                               COMMAND ${signtool_EXECUTABLE} sign /fd SHA256 /td SHA256 /a /tr "http://timestamp.entrust.net/rfc3161ts2" $<TARGET_FILE:${target}>
                               VERBATIM
                               )
        endif ()
    endif ()
endmacro(sign_code)

# Checks the system, and build types to ensure that we have the proper environments.
macro(validate_environment)
    if (NOT CMAKE_SYSTEM_NAME MATCHES "Linux|Windows|FreeBSD")
        message(FATAL_ERROR "${CMAKE_SYSTEM_NAME} is not supported!")
    endif ()

    if (NOT CMAKE_CONFIGURATION_TYPES)
        message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
    endif ()

    if (MSVC AND MSVC_VERSION LESS 1951)
        message(FATAL_ERROR "MSVC version 19.51 (MSVC_VERSION 1951) or higher is required.")
    endif ()

    find_package(Threads REQUIRED)

    if (WIN32 AND CMAKE_VERSION VERSION_LESS "4.0.0")
        set(OPENSSL_USE_STATIC_LIBS TRUE)
    endif ()

    find_package(OpenSSL REQUIRED)
endmacro()

# Prints the status of the options contained in the list argument
function(validate_options name options)
    set(enabled_options "")
    foreach (option ${options})
        if (${option})
            list(APPEND enabled_options ${option})
        endif ()
    endforeach ()
    MESSAGE(STATUS "    ${name}: ${enabled_options}")
    set(${name}_ENABLED ${enabled_options} PARENT_SCOPE)
endfunction()

macro(configure_shared_paths)
    if (NOT DEFINED XDAQS_SHARED_ROOT)
        if (EXISTS "${PROJECT_SOURCE_DIR}/../wscript")
            set(XDAQS_SHARED_ROOT "${PROJECT_SOURCE_DIR}/..")
        else ()
            set(XDAQS_SHARED_ROOT "${PROJECT_SOURCE_DIR}")
        endif ()
    endif ()
    set(XDAQS_SHARED_EXTERNALS_DIR "${XDAQS_SHARED_ROOT}/externals")
    set(XDAQS_SHARED_SDK_INC_DIR "${XDAQS_SHARED_ROOT}/sdk/include")
    set(XDAQS_SHARED_PIXIE_INC_DIR "${XDAQS_SHARED_ROOT}/sdk/include/pixie")
    set(XDAQS_SHARED_PIXIE_SRC_DIR "${XDAQS_SHARED_ROOT}/sdk/src/pixie")
    set(XDAQS_SHARED_TESTS_DIR "${XDAQS_SHARED_ROOT}/tests")
endmacro()
