add_executable(omnitool
               "src/omnitool.cpp"
               "src/core/commands.cpp"
               "src/core/script.cpp"
               "src/sys/commands.cpp"
               "src/sys/connection.cpp"
               "src/sys/mib.cpp"
               )

target_include_directories(omnitool PRIVATE
                           "include"
                           "${PROJECT_SOURCE_DIR}/externals"
                           )

target_link_libraries(omnitool PRIVATE
                      "$<LINK_LIBRARY:WHOLE_ARCHIVE,${PROJECT_NAME}::sdk>"
                      xdaqs_compiler_flags
                      )

target_precompile_headers(omnitool PRIVATE
                          <vector>
                          <string>
                          <memory>
                          <map>
                          <iostream>
                          )

sign_code(omnitool)
install(TARGETS omnitool RUNTIME DESTINATION bin)