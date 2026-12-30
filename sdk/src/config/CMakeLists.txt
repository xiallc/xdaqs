set(FIXTURES_YAML "${PROJECT_SOURCE_DIR}/sdk/config/fixtures.yaml")
set(SYSTEM_YAML "${PROJECT_SOURCE_DIR}/sdk/config/system.yaml")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${FIXTURES_YAML}"
             "${SYSTEM_YAML}")

file(READ "${FIXTURES_YAML}" FIXTURES_YAML_CONTENT)
file(READ "${SYSTEM_YAML}" SYSTEM_YAML_CONTENT)

set(GENERATED_SYSTEM_CPP "${CMAKE_CURRENT_BINARY_DIR}/system.cpp")
configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/system.cpp.in"
        "${GENERATED_SYSTEM_CPP}"
        @ONLY
        )

add_library(ConfigObjLib OBJECT
            "${GENERATED_SYSTEM_CPP}"
            )

set_target_properties(ConfigObjLib PROPERTIES POSITION_INDEPENDENT_CODE 1)

target_include_directories(ConfigObjLib PUBLIC
                           $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/sdk/include>
                           $<BUILD_INTERFACE:${XDAQS_SHARED_SDK_INC_DIR}>
                           )

target_link_libraries(ConfigObjLib PUBLIC
                      xdaqs_compiler_flags
                      xdaqs_externals
                      )
