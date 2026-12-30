include(FetchContent)

find_package(ZLIB QUIET)
if (NOT ZLIB_FOUND)
    set(SKIP_INSTALL_ALL ON CACHE BOOL "Disable ZLIB installation" FORCE)

    FetchContent_Declare(
            zlib_fetch
            GIT_REPOSITORY https://github.com/madler/zlib.git
            GIT_TAG v1.3.1
            PATCH_COMMAND ${CMAKE_COMMAND} -E rm -f zconf.h
            EXCLUDE_FROM_ALL
            )

    # We add TEMP_BUILD_TESTING here to prevent zlib from polluting our namespace
    # with a bunch of CTest variables and targets.
    set(XDAQS_TEMP_BUILD_TESTING ${BUILD_TESTING})
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

    FetchContent_MakeAvailable(zlib_fetch)

    set(BUILD_TESTING ${XDAQS_TEMP_BUILD_TESTING} CACHE BOOL "" FORCE)

    add_library(ZLIB::ZLIB ALIAS zlibstatic)
else ()
    set_property(TARGET ZLIB::ZLIB PROPERTY IMPORTED_GLOBAL TRUE)
endif ()

find_package(yaml-cpp QUIET)
if (NOT yaml-cpp_FOUND)
    set(YAML_CPP_BUILD_TESTS OFF CACHE BOOL "Disable YAML-CPP tests" FORCE)
    set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "Disable YAML-CPP tools" FORCE)
    FetchContent_Declare(
            yaml_cpp_fetch
            GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
            GIT_TAG yaml-cpp-0.9.0
            EXCLUDE_FROM_ALL
            )
    FetchContent_MakeAvailable(yaml_cpp_fetch)
    if (NOT TARGET yaml-cpp::yaml-cpp)
        add_library(yaml-cpp::yaml-cpp ALIAS yaml-cpp)
    endif ()
else ()
    if (TARGET yaml-cpp::yaml-cpp)
        set_property(TARGET yaml-cpp::yaml-cpp PROPERTY IMPORTED_GLOBAL TRUE)
    elseif (TARGET yaml-cpp)
        set_property(TARGET yaml-cpp PROPERTY IMPORTED_GLOBAL TRUE)
        add_library(yaml-cpp::yaml-cpp ALIAS yaml-cpp)
    endif ()
endif ()

# Creates an interface target that allows us to include these in include paths later.
add_library(xdaqs_externals INTERFACE)
target_include_directories(xdaqs_externals SYSTEM INTERFACE
                           "${XDAQS_SHARED_EXTERNALS_DIR}"
                           )
target_link_libraries(xdaqs_externals INTERFACE
                      OpenSSL::SSL
                      OpenSSL::Crypto
                      yaml-cpp::yaml-cpp
                      ZLIB::ZLIB
                      )

add_library(CrosslineObjLib OBJECT "${XDAQS_SHARED_ROOT}/externals/crossline/crossline.c")
set_target_properties(CrosslineObjLib PROPERTIES
                      C_STANDARD 11
                      C_STANDARD_REQUIRED ON
                      POSITION_INDEPENDENT_CODE 1
                      )
target_compile_definitions(CrosslineObjLib PUBLIC -D_CRT_SECURE_NO_WARNINGS)
target_link_libraries(CrosslineObjLib PUBLIC xdaqs_externals xdaqs_external_flags)

add_library(CsObjLib OBJECT
            "${XDAQS_SHARED_ROOT}/externals/cs/compress.cpp"
            "${XDAQS_SHARED_ROOT}/externals/cs/config.cpp"
            "${XDAQS_SHARED_ROOT}/externals/cs/error.cpp"
            "${XDAQS_SHARED_ROOT}/externals/cs/net-connect.cpp"
            "${XDAQS_SHARED_ROOT}/externals/cs/net-ip.cpp"
            "${XDAQS_SHARED_ROOT}/externals/cs/timer.cpp"
            )
set_target_properties(CsObjLib PROPERTIES POSITION_INDEPENDENT_CODE 1)
target_link_libraries(CsObjLib PUBLIC xdaqs_externals xdaqs_compiler_flags ZLIB::ZLIB yaml-cpp::yaml-cpp)
if (CMAKE_HOST_SYSTEM_NAME MATCHES "FreeBSD")
    target_compile_definitions(CsObjLib PUBLIC HAVE_KQUEUE=1 HAVE_POLL=1)
elseif (CMAKE_HOST_SYSTEM_NAME MATCHES "Linux")
    target_compile_definitions(CsObjLib PUBLIC HAVE_POLL=1)
else ()
endif ()

add_library(RTEMSObjLib OBJECT
            "${XDAQS_SHARED_ROOT}/externals/rtems/error.cpp"
            "${XDAQS_SHARED_ROOT}/externals/rtems/thread.cpp"
            )
set_target_properties(RTEMSObjLib PROPERTIES POSITION_INDEPENDENT_CODE 1)
target_link_libraries(RTEMSObjLib PUBLIC xdaqs_externals xdaqs_compiler_flags)

install(DIRECTORY "${XDAQS_SHARED_ROOT}/externals/nolhmann" TYPE INCLUDE)
install(DIRECTORY "${XDAQS_SHARED_ROOT}/externals/semver" TYPE INCLUDE)
