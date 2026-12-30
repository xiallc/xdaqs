cmake_minimum_required(VERSION 3.25)

list(APPEND CMAKE_MODULE_PATH
     "${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules"
     "${CMAKE_CURRENT_SOURCE_DIR}/cmake/functions"
     )

include(GitVersion)
get_semver()

project(xdaqs
        VERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}
        LANGUAGES C CXX
        )

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

configure_file(
        "${PROJECT_SOURCE_DIR}/cmake/templates/${PROJECT_NAME}_version.h.in"
        "${CMAKE_CURRENT_BINARY_DIR}/generated/include/${PROJECT_NAME}_version.h"
        @ONLY
        )

include(BuildUtilities)
validate_environment()
configure_shared_paths()
configure_compiler_options()
define_options()
apply_business_logic()


MESSAGE(STATUS "Enabled Options:")
validate_options("Devices" "${XDAQS_DEVICES}")
validate_options("Protocols" "${XDAQS_PROTOCOLS}")
validate_options("Misc" "${XDAQS_MISC_OPTIONS}")

if (WIN32)
    configure_file(
            "${PROJECT_SOURCE_DIR}/cmake/templates/${PROJECT_NAME}.rc.in"
            "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.rc"
            )

    if (NOT DEFINED OPENSSL_ROOT_DIR)
        set(OPENSSL_ROOT_DIR "C:/Program Files/OpenSSL-Win64" CACHE PATH "Default OpenSSL installation path on Windows")
    endif ()
endif ()

add_subdirectory(externals)
add_subdirectory(sdk)
add_subdirectory(examples)

if (XDAQS_TOOLS)
    add_subdirectory(tools/omnitool)
endif ()

if (PROJECT_IS_TOP_LEVEL)
    configure_install_path()
    if (XDAQS_TESTS)
        add_subdirectory(tests)
    endif ()
endif ()

if (EXISTS ${PROJECT_SOURCE_DIR}/cmake/cpack/config.cmake)
    include(${PROJECT_SOURCE_DIR}/cmake/cpack/config.cmake)
endif ()
