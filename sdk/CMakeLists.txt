add_subdirectory(src/api)
add_subdirectory(src/config)
add_subdirectory(src/pixie)

add_library(${PROJECT_NAME}_sdk STATIC
            $<TARGET_OBJECTS:ConfigObjLib>
            $<TARGET_OBJECTS:PixieObjLib>
            $<TARGET_OBJECTS:CsObjLib>
            $<TARGET_OBJECTS:RTEMSObjLib>
            $<TARGET_OBJECTS:CrosslineObjLib>
            )

add_library(${PROJECT_NAME}::sdk ALIAS ${PROJECT_NAME}_sdk)

set_target_properties(${PROJECT_NAME}_sdk PROPERTIES
                      POSITION_INDEPENDENT_CODE 1
                      )

target_include_directories(${PROJECT_NAME}_sdk PUBLIC
                           $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/sdk/include>
                           $<BUILD_INTERFACE:${XDAQS_SHARED_SDK_INC_DIR}>
                           )

target_link_libraries(${PROJECT_NAME}_sdk
                      PUBLIC xdaqs_externals
                      PRIVATE xdaqs_compiler_flags
                      )
