set(PIXIE_SHARED_SOURCES
    "acq/adc.cpp"
    "acq/channel.cpp"
    "acq/commands.cpp"
    "acq/connector.cpp"
    "acq/controller.cpp"
    "acq/listmode.cpp"
    "acq/mca.cpp"
    "acq/plot.cpp"
    "acq/stats.cpp"
    "utils/crc.cpp"
    "utils/data.cpp"
    "utils/error.cpp"
    "utils/io.cpp"
    "utils/numerics.cpp"
    "utils/path.cpp"
    "utils/string.cpp"
    "utils/thread.cpp"
    "utils/time.cpp"
    "command-completions.cpp"
    "commands.cpp"
    "eeprom.cpp"
    "error.cpp"
    "fixture.cpp"
    "fw.cpp"
    "hw.cpp"
    "log.cpp"
    "mib.cpp"
    "net.cpp"
    "param.cpp"
    "run.cpp"
    "system.cpp"
    )
list(TRANSFORM PIXIE_SHARED_SOURCES PREPEND "${XDAQS_SHARED_PIXIE_SRC_DIR}/")

set(PIXIE_SHARED_HEADERS
    "acq/adc.hpp"
    "acq/channel.hpp"
    "acq/commands.hpp"
    "acq/connector.hpp"
    "acq/controller.hpp"
    "acq/listmode.hpp"
    "acq/mca.hpp"
    "acq/plot.hpp"
    "acq/stats.hpp"
    "acq/task.hpp"
    "utils/bits.hpp"
    "utils/crc.hpp"
    "utils/data.hpp"
    "utils/error.hpp"
    "utils/io.hpp"
    "utils/numerics.hpp"
    "utils/path.hpp"
    "utils/string.hpp"
    "utils/thread.hpp"
    "utils/time.hpp"
    "utils/version.hpp"
    "command-completions.hpp"
    "commands.hpp"
    "eeprom.hpp"
    "error.hpp"
    "fixture.hpp"
    "format.hpp"
    "fw.hpp"
    "hw.hpp"
    "log.hpp"
    "mib.hpp"
    "net.hpp"
    "os_compat.h"
    "param.hpp"
    "pool.hpp"
    "run.hpp"
    "sync.hpp"
    "system.hpp"
    "thread.hpp"
    "timer.hpp"
    "unlock.hpp"
    )
list(TRANSFORM PIXIE_SHARED_HEADERS PREPEND "${XDAQS_SHARED_PIXIE_INC_DIR}/")

set(PIXIE_SHARED_SOURCES "${PIXIE_SHARED_SOURCES}" CACHE INTERNAL "Globally scoped pixie sources")
set(PIXIE_SHARED_HEADERS "${PIXIE_SHARED_HEADERS}" CACHE INTERNAL "Globally scoped pixie headers")

add_library(PixieObjLib OBJECT
            ${PIXIE_SHARED_SOURCES}
            ${PIXIE_SHARED_HEADERS}
            )

set_target_properties(PixieObjLib PROPERTIES POSITION_INDEPENDENT_CODE 1)

target_include_directories(PixieObjLib PUBLIC
                           $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/sdk/include>
                           $<BUILD_INTERFACE:${XDAQS_SHARED_SDK_INC_DIR}>
                           )

target_link_libraries(PixieObjLib PUBLIC
                      xdaqs_compiler_flags
                      xdaqs_externals
                      )
