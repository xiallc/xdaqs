add_library(${PROJECT_NAME} SHARED
            xdaqs.cpp
            )

add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})

set_target_properties(${PROJECT_NAME} PROPERTIES
                      C_STANDARD 11
                      C_STANDARD_REQUIRED ON
                      C_EXTENSIONS OFF
                      )

if (CMAKE_HOST_SYSTEM_NAME MATCHES "Windows")
    target_sources(${PROJECT_NAME} PRIVATE ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.rc)
endif ()

set_property(TARGET ${PROJECT_NAME} PROPERTY POSITION_INDEPENDENT_CODE 1)

target_include_directories(${PROJECT_NAME} PUBLIC
                           $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/sdk/include>
                           )

target_link_libraries(${PROJECT_NAME} PRIVATE
                      ${PROJECT_NAME}::sdk
                      xdaqs_compiler_flags
                      )

sign_code(${PROJECT_NAME})
install(TARGETS ${PROJECT_NAME} LIBRARY DESTINATION lib)