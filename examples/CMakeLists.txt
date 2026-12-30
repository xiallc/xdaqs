set(C_EXAMPLE_SOURCES
    api/c/configuration/rw_chan_par.c
    api/c/configuration/rw_cntlr_par.c
    api/c/configuration/settings_io.c
    api/c/connection/connect.c
    api/c/daq/event_stats.c
    api/c/daq/list_mode.c
    api/c/daq/mca.c
    api/c/daq/stop_run.c
    api/c/daq/waveform.c
    api/c/queries/query_config.c
    api/c/queries/query_mib.c
    )

set(CPP_EXAMPLE_SOURCES
    api/cpp/connection/connect.cpp
    api/cpp/daq/list_mode.cpp
    api/cpp/daq/mca.cpp
    api/cpp/daq/waveform.cpp
    )

function(create_example_targets SOURCES_LIST LANG_PREFIX)
    foreach (EXAMPLE_SRC IN LISTS ${SOURCES_LIST})
        get_filename_component(TARGET_NAME ${EXAMPLE_SRC} NAME_WE)

        # Prefixes target with project name and language (e.g., project_c_connect)
        set(FULL_TARGET_NAME "${PROJECT_NAME}_${LANG_PREFIX}_${TARGET_NAME}")

        add_executable(${FULL_TARGET_NAME} ${EXAMPLE_SRC})

        target_include_directories(${FULL_TARGET_NAME} PUBLIC
                                   "api/common/"
                                   "${PROJECT_SOURCE_DIR}/sdk/include"
                                   $<$<STREQUAL:${LANG_PREFIX},cpp>:${XDAQS_SHARED_EXTERNALS_DIR}>
                                   )
        target_link_libraries(${FULL_TARGET_NAME} PRIVATE
                              ${PROJECT_NAME}::${PROJECT_NAME}
                              $<$<STREQUAL:${LANG_PREFIX},cpp>:Threads::Threads>
                              )
        sign_code(${FULL_TARGET_NAME})
        install(TARGETS ${FULL_TARGET_NAME} RUNTIME DESTINATION bin)
    endforeach ()
endfunction()

# Call the function for both lists
create_example_targets(C_EXAMPLE_SOURCES "c")
create_example_targets(CPP_EXAMPLE_SOURCES "cpp")
