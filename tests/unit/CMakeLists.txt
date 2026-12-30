add_executable(xdaqs_unit_test_runner
               $<TARGET_OBJECTS:BaseTestRunnerObjLib>

               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_cs_aligned.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_cs_compress.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_cs_config.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_cs_net_ip.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_cs_net_pool.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_cs_pool.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_cs_sync.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_pixie_error.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_pixie_firmware.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_pixie_mib.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_pixie_log.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_pixie_param.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_pixie_thread.cpp"
               "${XDAQS_SHARED_TESTS_DIR}/unit/sdk/test_pixie_util.cpp"
               )

target_link_libraries(xdaqs_unit_test_runner PRIVATE
                      ${PROJECT_NAME}::sdk
                      xdaqs_compiler_flags
                      )

target_precompile_headers(xdaqs_unit_test_runner PRIVATE
                          <doctest/doctest.h>
                          <vector>
                          <string>
                          <memory>
                          )

sign_code(xdaqs_unit_test_runner)
install(TARGETS xdaqs_unit_test_runner RUNTIME DESTINATION bin)
