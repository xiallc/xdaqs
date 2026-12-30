add_executable(xdaqs_test_c_api src/xdaqs_test_c_api.c)

set_property(TARGET xdaqs_test_c_api PROPERTY C_STANDARD 11)

target_include_directories(xdaqs_test_c_api PUBLIC
                           "${PROJECT_SOURCE_DIR}/sdk/include"
                           "${PROJECT_SOURCE_DIR}/externals"
                           )

target_link_libraries(xdaqs_test_c_api PRIVATE
                      ${PROJECT_NAME}::${PROJECT_NAME}
                      )

sign_code(xdaqs_test_c_api)
install(TARGETS xdaqs_test_c_api RUNTIME DESTINATION bin)
