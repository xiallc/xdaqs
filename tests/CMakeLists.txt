add_library(BaseTestRunnerObjLib OBJECT
            base_test_runner.cpp
            )

target_link_libraries(BaseTestRunnerObjLib PUBLIC
                      xdaqs_externals
                      xdaqs_compiler_flags
                      )

add_subdirectory(unit)
add_subdirectory(integration)
