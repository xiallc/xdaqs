/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

#include <fstream>
#include <limits>
#include <vector>

#include <pixie/acq/controller.hpp>
#include <pixie/acq/connector.hpp>
#include <pixie/error.hpp>
#include <pixie/format.hpp>
#include <pixie/hw.hpp>
#include <pixie/param.hpp>
#include <pixie/run.hpp>
#include <pixie/system.hpp>
#include <pixie/utils/io.hpp>
#include <pixie/utils/time.hpp>

#include <xdaqs/system.hpp>

#include <xdaqs.h>

using xia_error = xia::pixie::error::error;
using xdaqs_ctrl = xia::pixie::acq::controller::controller_ptr;

struct xdaqs_mca_header {
    static const unsigned int mark_1 = 0x6a05b71b;
    static const unsigned int mark_2 = 0x66750f64;

    unsigned int marker_1;
    int run_id;
    uint32_t run_flags;
    size_t run_index;
    int channel;
    uint64_t time;
    uint64_t event_count;
    uint64_t event_overflow;
    uint64_t event_pileup;
    size_t event_rate;
    size_t event_peak_rate;
    size_t data_length;
    unsigned int marker_2;

    explicit xdaqs_mca_header();
    xdaqs_mca_header(const xdaqs_mca_header&) = delete;
    xdaqs_mca_header& operator=(const xdaqs_mca_header&) = delete;
    xdaqs_mca_header(xdaqs_mca_header&&) = delete;
    xdaqs_mca_header& operator=(xdaqs_mca_header&&) = delete;
    bool valid() const;
};

struct xdaqs_wfm_header {
    static const unsigned int mark_1 = 0x902076f6;
    static const unsigned int mark_2 = 0x0103c1be;

    unsigned int marker_1;
    int run_id;
    uint32_t run_flags;
    size_t run_index;
    int channel;
    int bits;
    int msps;
    int cps;
    size_t data_length;
    unsigned int marker_2;

    explicit xdaqs_wfm_header();
    xdaqs_wfm_header(const xdaqs_wfm_header&) = delete;
    xdaqs_wfm_header& operator=(const xdaqs_wfm_header&) = delete;
    xdaqs_wfm_header(xdaqs_wfm_header&&) = delete;
    xdaqs_wfm_header& operator=(xdaqs_wfm_header&&) = delete;
    bool valid() const;
};

/*
 * Use an atomic for the connection device id to avoid locks
 */
static std::atomic_int device_count;

/*
 * Only load the configuration overlay once.
 */
std::once_flag config_overlay;

xdaqs_mca_header::xdaqs_mca_header()
    : marker_1(mark_1), channel(-1), time(0), event_count(0), event_overflow(0),
      event_pileup(0), event_rate(0), event_peak_rate(0), data_length(0),
      marker_2(mark_2) {}

bool xdaqs_mca_header::valid() const {
    return marker_1 == mark_1 && marker_2 == mark_2;
}

static const xdaqs_mca_header& xdaqs_get_mca_header(const void* histogram) {
    auto hdr = static_cast<const xdaqs_mca_header*>(histogram);
    if (!hdr->valid()) {
        throw xia::pixie::error::error(
            xia::pixie::error::code::invalid_value, "MCA header corrupt");
    }
    return *hdr;
}

static void xdaqs_set_mca_header(xdaqs_mca_header& hdr,
                                 xia::pixie::acq::mca::bins& bins) {
    hdr.run_id = bins.record.id;
    hdr.run_flags = bins.record.flags;
    hdr.run_index = bins.record.index;
    hdr.channel = bins.channel;
    hdr.time = bins.time.msecs();
    hdr.event_count = bins.stats.event_count;
    hdr.event_overflow = bins.stats.event_overflow;
    hdr.event_pileup = bins.stats.event_pileup;
    hdr.event_rate = bins.stats.event_rate;
    hdr.event_peak_rate = bins.stats.event_peak_rate;
    hdr.data_length = bins.byte_length();
}

xdaqs_wfm_header::xdaqs_wfm_header()
    : marker_1(mark_1), run_id(-1), run_flags(0), run_index(0), channel(-1),
      bits(0), msps(0), cps(0), data_length(0), marker_2(mark_2) {}

bool xdaqs_wfm_header::valid() const {
    return marker_1 == mark_1 && marker_2 == mark_2;
}

static const xdaqs_wfm_header& xdaqs_get_wfm_header(const void* waveform) {
    const auto* hdr = static_cast<const xdaqs_wfm_header*>(waveform);
    if (!hdr->valid()) {
        throw xia::pixie::error::error(
            xia::pixie::error::code::invalid_value, "Waveform header corrupt");
    }
    return *hdr;
}

static void config_overlay_loader() {
    xia::pixie::system::config::load_overlay(
        std::string(xdaqs::system::get_default_config()));
}

static int xdaqs_handle_decode_group(const xdaqs_handle handle) {
    return (handle >> 16) & 0xffff;
}

static int xdaqs_handle_decode_number(const xdaqs_handle handle) {
    return handle & 0xffff;
}

static void xdaqs_handle_encode(xdaqs_handle& handle, const int group,
                                const int number) {
    handle = ((group & 0xffff) << 16) | (number & 0xffff);
}

static void xdaqs_handle_invalidate(xdaqs_handle& handle) {
    xdaqs_handle_encode(handle, 0xffff, 0xffff);
}

static bool xdaqs_handle_is_invalid(const xdaqs_handle handle) {
    return ((handle & (0xffffU << 16)) == (0xffffU << 16)) ||
            ((handle & 0xffffU) == 0xffffU);
}

static xdaqs_ctrl xdaqs_handle_get_controller(const xdaqs_handle handle) {
    if (xdaqs_handle_is_invalid(handle)) {
        throw std::bad_alloc();
    }
    const int group = xdaqs_handle_decode_group(handle);
    const int number = xdaqs_handle_decode_number(handle);
    return xia::pixie::acq::controller::get(group, number);
}

template<typename T>
static void null_check(T* ptr, const char* func, const char* name) {
    if (ptr == nullptr) {
        xia_log(xia::log::error) << func << " : " << name << " is empty";
        throw std::invalid_argument(name);
    }
}

static std::string os_strerror(int err) {
#if XIA_PIXIE_WINDOWS
    char* s = nullptr;
    DWORD len =
        ::FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
            nullptr, static_cast<DWORD>(err),
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&s), 0, nullptr);
    if (len == 0 || s == nullptr) {
        return "winsock error " + std::to_string(err);
    }
    std::string message(s, len);
    ::LocalFree(s);
    while (!message.empty() &&
           (message.back() == '\r' || message.back() == '\n')) {
        message.pop_back();
    }
    return message;
#else /* XIA_PIXIE_WINDOWS */
    return std::string(::strerror(err));
#endif /* XIA_PIXIE_WINDOWS */
}

static xdaqs_result error_handler(std::function<xdaqs_result()> func) {
    try {
        return func();
    } catch (xia_error& e) {
        xia_log(xia::log::error) << e;
        return e.return_code();
    } catch (std::invalid_argument& e) {
        xia_log(xia::log::error) << "invalid argument: " << e.what();
        return xia::pixie::error::return_code_invalid_argument_error();
    } catch (std::ios_base::failure& e) {
        const std::error_code& ec = e.code();
        xia_log(xia::log::error) << "io: " << ec.category().name()
                                 << ": " << os_strerror(ec.value());
        return xia::pixie::error::return_code_runtime_error();
    } catch (std::system_error& e) {
        xia_log(xia::log::error) << "system: " << e.what();
        return xia::pixie::error::return_code_runtime_error();
    } catch (std::runtime_error& e) {
        xia_log(xia::log::error) << "runtime: " << e.what();
        return xia::pixie::error::return_code_runtime_error();
    } catch (std::bad_alloc& e) {
        xia_log(xia::log::error) << "bad allocation: " << e.what();
        return xia::pixie::error::return_code_bad_alloc_error();
    } catch (std::exception& e) {
        xia_log(xia::log::error) << "unknown error: " << e.what();
        return xia::pixie::error::return_code_unknown_error();
    } catch (...) {
        xia_log(xia::log::error) << "unknown error: unhandled exception";
        return xia::pixie::error::return_code_unknown_error();
    }
}

XDAQS_EXPORT const char* XDAQS_API xdaqs_strerror(const int error) {
    return xia::pixie::error::api_result_text_c_str(error);
}

XDAQS_EXPORT int XDAQS_API xdaqs_log_start(const char* log_level,
                                           const char* log_file) {
    auto call = [&log_level, &log_file]() {
        xia::logging::start("log", log_file, false);
        xia::log::level ll = xia::log::info;
        std::string log_level_str(log_level);
        if (log_level_str == "DEBUG" || log_level_str == "debug") {
            ll = xia::log::debug;
        } else if (log_level_str == "INFO" || log_level_str == "info") {
            ll = xia::log::info;
        } else if (log_level_str == "WARNING" || log_level_str == "warning" ||
                   log_level_str == "WARN" || log_level_str == "warn") {
            ll = xia::log::warning;
        } else if (log_level_str == "ERROR" || log_level_str == "error") {
            ll = xia::log::error;
        }
        xia::logging::set_level(ll);
        xia::logging::set_level("log", ll);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_group(xdaqs_handle handle) {
    return xdaqs_handle_decode_group(handle);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_number(xdaqs_handle handle) {
    return xdaqs_handle_decode_number(handle);
}

XDAQS_EXPORT void XDAQS_API xdaqs_ctrl_invalidate_handle(xdaqs_handle* handle) {
    *handle = std::numeric_limits<uint32_t>::max();
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_connect(const char* device,
                                                       const int lm_port,
                                                       xdaqs_handle* handle) {
    try {
        null_check(device, "xdaqs_ctrl_connect", "device");
    } catch (...) {
        return xia::pixie::error::return_code_invalid_argument_error();
    }
    std::call_once(config_overlay, config_overlay_loader);
    xdaqs_handle_invalidate(*handle);
    auto call = [handle, device, lm_port]() {
        xia::pixie::net::address caddr = device;
        xia::pixie::net::address laddr;
        laddr.set_port(lm_port);
        auto ctrl_maker =
            [&caddr, &laddr](xia::pixie::acq::controller::controller &ctrl) {
                return std::make_shared<xia::pixie::acq::connector::connector>(
                    caddr, laddr, ctrl, "xdaqs");
            };
        auto ctrl =
            xia::pixie::acq::controller::make(device_count++, ctrl_maker);
        ctrl->open();
        xia::pixie::acq::controller::attach(ctrl);
        ctrl->boot();
        xdaqs_handle_encode(*handle, ctrl->group, ctrl->number);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_disconnect(xdaqs_handle handle) {
    auto call = [handle]() {
        auto ctrl = xdaqs_handle_get_controller(handle);
        xia::pixie::acq::controller::detach(ctrl);
        ctrl->close();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_get_num_channels(xdaqs_handle handle,
                                                                size_t* num_channels) {
    auto call = [handle, num_channels]() {
        auto ctrl = xdaqs_handle_get_controller(handle);
        *num_channels = ctrl->num_channels;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_export(xdaqs_handle handle,
                                                          const char* file) {
    try {
        null_check(file, "xdaqs_ctrl_par_export", "file name");
    } catch (...) {
        return xia::pixie::error::return_code_invalid_argument_error();
    }
    const std::string outfile(file);
    auto call = [handle, &outfile]() {
        auto ctrl = xdaqs_handle_get_controller(handle);
        xia::pixie::format::json settings;
        std::stringstream ctrl_name;
        ctrl_name << "controller_" << ctrl->number;
        auto& ctrl_settings = settings[ctrl_name.str()];
        ctrl->params.unload_settings(ctrl_settings);
        std::ofstream output(
            outfile, std::ios::out | std::ios::binary | std::ios::trunc);
        output << settings.dump(0) << std::endl;
        output.close();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_import(xdaqs_handle handle,
                                                          xdaqs_handle src_handle,
                                                          const char* file) {
    try {
        null_check(file, "xdaqs_ctrl_par_import", "file name");
    } catch (...) {
        return xia::pixie::error::return_code_invalid_argument_error();
    }
    const std::string infile(file);
    auto call = [handle, src_handle, &infile]() {
        std::ifstream input(infile, std::ios::in | std::ios::binary);
        if (!input) {
            throw std::runtime_error(
                "opening " + infile + ": " + os_strerror(errno));
        }
        input.exceptions(std::ifstream::badbit | std::ifstream::failbit);
        auto settings = xia::pixie::format::json::parse(input);
        input.close();
        auto ctrl = xdaqs_handle_get_controller(handle);
        ctrl->params.snapshot();
        try {
            const std::string ctrl_key =
                "controller_" +
                std::to_string(xdaqs_handle_decode_number(src_handle));
            if (!settings.contains(ctrl_key)) {
                throw std::runtime_error(
                    "xdaqs: par: import: param controller source not found: " +
                    ctrl_key);
            }
            auto ctrl_settings = settings[ctrl_key];
            ctrl->params.load_settings(ctrl_settings);
            ctrl->validate_pars();
        } catch (...) {
            ctrl->params.rollback();
            throw;
        }
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_sync(xdaqs_handle handle,
                                                        const char* mode) {
    auto call = [&handle, &mode]() {
        null_check(mode, "xdaqs_ctrl_par_sync", "mode");
        auto ctrl = xdaqs_handle_get_controller(handle);
        std::string mode_str(mode);
        if (mode_str == "to") {
            ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        } else if (mode_str == "from") {
            ctrl->sync_vars(xia::pixie::hw::sync_mode::from_hw);
        } else {
            throw std::runtime_error("xdaqs: par: sync: invalid mode");
        }
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_read(xdaqs_handle handle,
                                                        const char* label,
                                                        char* val,
                                                        size_t offset) {
    auto call = [&handle, &label, &val, &offset]() {
        null_check(label, "xdaqs_ctrl_par_read", "label");
        null_check(val, "xdaqs_ctrl_par_read", "value memory");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto& par = ctrl->params.par(label);
        auto par_str = par.get<std::string>(offset);
        std::memcpy(val, par_str.c_str(), par_str.size());
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_read_int(xdaqs_handle handle,
                                                            const char* label,
                                                            int* val,
                                                            size_t offset) {
    auto call = [handle, label, val, offset]() {
        null_check(label, "xdaqs_ctrl_par_read_int", "label");
        null_check(val, "xdaqs_ctrl_par_read_int", "value");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.par(label);
        *val = par.get<int>(offset);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_read_uint(xdaqs_handle handle,
                                                             const char* label,
                                                             unsigned int* val,
                                                             size_t offset) {
    auto call = [handle, label, val, offset]() {
        null_check(label, "xdaqs_ctrl_par_read_uint", "label");
        null_check(val, "xdaqs_ctrl_par_read_uint", "value");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.par(label);
        *val = par.get<unsigned int>(offset);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_read_real(xdaqs_handle handle,
                                                             const char* label,
                                                             double* val,
                                                             size_t offset) {
    auto call = [handle, label, val, offset]() {
        null_check(label, "xdaqs_ctrl_par_read_real", "label");
        null_check(val, "xdaqs_ctrl_par_read_real", "value");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.par(label);
        *val = par.get<double>(offset);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_read(xdaqs_handle handle,
                                                        xdaqs_channel channel,
                                                        const char* label,
                                                        char* val,
                                                        size_t offset) {
    auto call = [handle, channel, label, val, offset]() {
        null_check(label, "xdaqs_chan_par_read", "label");
        null_check(val, "xdaqs_chan_par_read", "value memory");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.get_channel(channel)->par(label);
        auto par_str = par.get<std::string>(offset);
        std::memcpy(val, par_str.c_str(), par_str.size());
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_read_int(xdaqs_handle handle,
                                                            xdaqs_channel channel,
                                                            const char* label,
                                                            int* val,
                                                            size_t offset) {
    auto call = [handle, channel, label, val, offset]() {
        null_check(label, "xdaqs_chan_par_read_int", "label");
        null_check(val, "xdaqs_chan_par_read_int", "value");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.get_channel(channel)->par(label);
        *val = par.get<int>(offset);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_read_uint(xdaqs_handle handle,
                                                             xdaqs_channel channel,
                                                             const char* label,
                                                             unsigned int* val,
                                                             size_t offset) {
    auto call = [handle, channel, label, val, offset]() {
        null_check(label, "xdaqs_chan_par_read_uint", "label");
        null_check(val, "xdaqs_chan_par_read_uint", "value");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.get_channel(channel)->par(label);
        *val = par.get<unsigned int>(offset);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_read_real(xdaqs_handle handle,
                                                             xdaqs_channel channel,
                                                             const char* label,
                                                             double* val,
                                                             size_t offset) {
    auto call = [handle, channel, label, val, offset]() {
        null_check(label, "xdaqs_chan_par_read_real", "label");
        null_check(val, "xdaqs_chan_par_read_real", "value");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.get_channel(channel)->par(label);
        *val = par.get<double>(offset);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_write(xdaqs_handle handle,
                                                         const char* label,
                                                         const char* val,
                                                         size_t offset) {
    auto call = [handle, label, val, offset]() {
        null_check(label, "xdaqs_ctrl_par_write", "label");
        null_check(val, "xdaqs_ctrl_par_write", "value");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.par(label);
        std::string val_str(val);
        par.set(val_str, offset);
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_write_int(xdaqs_handle handle,
                                                             const char* label,
                                                             int val,
                                                             size_t offset) {
    auto call = [handle, label, val, offset]() {
        null_check(label, "xdaqs_ctrl_par_write_int", "label");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.par(label);
        par.set<int>(val, offset);
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_write_uint(xdaqs_handle handle,
                                                              const char* label,
                                                              unsigned int val,
                                                              size_t offset) {
    auto call = [handle, label, val, offset]() {
        null_check(label, "xdaqs_ctrl_par_write_uint", "label");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.par(label);
        par.set<unsigned int>(val, offset);
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_write_real(xdaqs_handle handle,
                                                              const char* label,
                                                              double val,
                                                              size_t offset) {
    auto call = [handle, label, val, offset]() {
        null_check(label, "xdaqs_ctrl_par_write_real", "label");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.par(label);
        par.set<double>(val, offset);
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_write(xdaqs_handle handle,
                                                         xdaqs_channel channel,
                                                         const char* label,
                                                         const char* val,
                                                         size_t offset) {
    auto call = [handle, channel, label, val, offset]() {
        null_check(label, "xdaqs_chan_par_write", "label");
        null_check(val, "xdaqs_chan_par_write", "value");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.get_channel(channel)->par(label);
        std::string val_str(val);
        par.set(val_str, offset);
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_write_int(xdaqs_handle handle,
                                                             xdaqs_channel channel,
                                                             const char* label,
                                                             int val,
                                                             size_t offset) {
    auto call = [handle, channel, label, val, offset]() {
        null_check(label, "xdaqs_chan_par_write_int", "label");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.get_channel(channel)->par(label);
        par.set<int>(val, offset);
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_write_uint(xdaqs_handle handle,
                                                              xdaqs_channel channel,
                                                              const char* label,
                                                              unsigned int val,
                                                              size_t offset) {
    auto call = [handle, channel, label, val, offset]() {
        null_check(label, "xdaqs_chan_par_write_uint", "label");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.get_channel(channel)->par(label);
        par.set<unsigned int>(val, offset);
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_write_real(xdaqs_handle handle,
                                                              xdaqs_channel channel,
                                                              const char* label,
                                                              double val,
                                                              size_t offset) {
    auto call = [handle, channel, label, val, offset]() {
        null_check(label, "xdaqs_chan_par_write_real", "label");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto &par = ctrl->params.get_channel(channel)->par(label);
        par.set<double>(val, offset);
        ctrl->sync_vars(xia::pixie::hw::sync_mode::to_hw);
        ctrl->sync_hw();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_runs_stop(xdaqs_handle handle) {
    auto call = [handle]() {
        auto ctrl = xdaqs_handle_get_controller(handle);
        ctrl->run_end();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT bool XDAQS_API xdaqs_ctrl_run_active(xdaqs_handle handle,
                                                  enum xdaqs_run_type type) {
    auto call = [handle, type]() {
        auto ctrl = xdaqs_handle_get_controller(handle);
        switch (type) {
            case xdaqs_run_any:
                if (ctrl->run_active()) {
                    return 0;
                }
                break;
            case xdaqs_run_lm:
                if (ctrl->run_active(xia::pixie::run::list_mode)) {
                    return 0;
                }
                break;
            case xdaqs_run_mca:
                if (ctrl->run_active(xia::pixie::run::histograms)) {
                    return 0;
                }
                break;
            case xdaqs_run_wfm:
                if (ctrl->run_active(xia::pixie::run::adc_traces)) {
                    return 0;
                }
                break;
            default:
                xia_log(xia::log::error) << "xdaqs: run: active: "
                                            "invalid run type";
                return -1;
        }
        return -1;
    };
    return error_handler(call) == 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_lm_run_start(xdaqs_handle handle,
                                                            double duration,
                                                            const char* iface) {
    try {
        null_check(iface, "xdaqs_ctrl_lm_run_start", "iface");
    } catch (...) {
        return xia::pixie::error::return_code_invalid_argument_error();
    }
    std::string iface_str(iface);
    auto call = [handle, duration, iface_str]() {
        auto ctrl = xdaqs_handle_get_controller(handle);
        if (duration == 0) {
            ctrl->run_list_mode(iface_str);
        } else {
            ctrl->run_list_mode(iface_str, duration);
        }
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_lm_read(xdaqs_handle handle,
                                                       xdaqs_list_mode_data* events,
                                                       size_t num_event_data_bytes,
                                                       xdaqs_timeout timeout) {
    auto call = [handle, events, num_event_data_bytes, timeout]() {
        null_check(events, "xdaqs_ctrl_lm_read", "events");
        auto ctrl = xdaqs_handle_get_controller(handle);
        const auto tmo_msecs = xia::pixie::hw::seconds_to_msecs(timeout);
        size_t rc = ctrl->read_list_mode(events, num_event_data_bytes, tmo_msecs);
        return static_cast<int>(rc);
    };
    return error_handler(call);
}

XDAQS_EXPORT size_t XDAQS_API xdaqs_mca_header_size() {
    return sizeof(xdaqs_mca_header);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_run_id(const void* waveform, int* run_id) {
    null_check(waveform, "xdaqs_mca_get_run_id", "waveform");
    null_check(run_id, "xdaqs_mca_get_run_id", "run_id");
    const auto& hdr = xdaqs_get_mca_header(waveform);
    *run_id = hdr.run_id;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_run_flags(const void* waveform, uint32_t* run_flags) {
    null_check(waveform, "xdaqs_mca_get_run_flags", "waveform");
    null_check(run_flags, "xdaqs_mca_get_run_flags", "run_flags");
    const auto& hdr = xdaqs_get_mca_header(waveform);
    *run_flags = hdr.run_flags;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_run_index(const void* waveform, int* run_index) {
    null_check(waveform, "xdaqs_mca_get_run_index", "waveform");
    null_check(run_index, "xdaqs_mca_get_run_index", "run_index");
    const auto& hdr = xdaqs_get_mca_header(waveform);
    *run_index = static_cast<int>(hdr.run_index);
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_channel(const void* histogram,
                                                          int* num_channels) {
    auto call = [histogram, num_channels]() {
        null_check(histogram, "xdaqs_mca_get_channel", "histogram");
        null_check(num_channels, "xdaqs_mca_get_channel", "num_channels");
        const auto& hdr = xdaqs_get_mca_header(histogram);
        *num_channels =  hdr.channel;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_time(const void* histogram,
                                                       uint64_t* time) {
    auto call = [histogram, time]() {
        null_check(histogram, "xdaqs_mca_get_time", "histogram");
        null_check(time, "xdaqs_mca_get_time", "time");
        const auto& hdr = xdaqs_get_mca_header(histogram);
        *time = hdr.time;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_count(const void* histogram,
                                                              uint64_t* count) {
    auto call = [histogram, count]() {
        null_check(histogram, "xdaqs_mca_get_event_count", "histogram");
        null_check(count, "xdaqs_mca_get_event_count", "count");
        const auto& hdr = xdaqs_get_mca_header(histogram);
        *count = hdr.event_count;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_overflow(const void* histogram,
                                                                 uint64_t* overflows) {
    auto call = [histogram, overflows]() {
        null_check(histogram, "xdaqs_mca_get_event_overflow", "histogram");
        null_check(overflows, "xdaqs_mca_get_event_overflow", "overflows");
        const auto& hdr = xdaqs_get_mca_header(histogram);
        *overflows = hdr.event_overflow;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_pileup(const void* histogram,
                                                               uint64_t* pileups) {
    auto call = [histogram, pileups]() {
        null_check(histogram, "xdaqs_mca_get_event_pileup", "histogram");
        null_check(pileups, "xdaqs_mca_get_event_pileup", "pileups");
        const auto& hdr = xdaqs_get_mca_header(histogram);
        *pileups = hdr.event_pileup;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_rate(const void* histogram,
                                                             size_t* rate) {
    auto call = [histogram, rate]() {
        null_check(histogram, "xdaqs_mca_get_event_rate", "histogram");
        null_check(rate, "xdaqs_mca_get_event_rate", "rate");
        const auto& hdr = xdaqs_get_mca_header(histogram);
        *rate = hdr.event_rate;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_peak_rate(const void* histogram,
                                                                  size_t* peak_rate) {
    auto call = [histogram, peak_rate]() {
        null_check(histogram, "xdaqs_mca_get_event_peak_rate", "histogram");
        null_check(peak_rate, "xdaqs_mca_get_event_peak_rate", "peak_rate");
        const auto& hdr = xdaqs_get_mca_header(histogram);
        *peak_rate = hdr.event_peak_rate;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_data_length(const void* histogram,
                                                              size_t* data_length) {
    auto call = [histogram, data_length]() {
        null_check(histogram, "xdaqs_mca_get_data_length", "histogram");
        null_check(data_length, "xdaqs_mca_get_data_length", "data_length");
        const auto& hdr = xdaqs_get_mca_header(histogram);
        *data_length = hdr.data_length;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_data(const void* histogram,
                                                       const xdaqs_mca_data** data) {
    auto call = [histogram, data]() {
        null_check(histogram, "xdaqs_mca_get_data", "histogram");
        null_check(data, "xdaqs_mca_get_data", "data");
        xdaqs_get_mca_header(histogram);
        const auto buffer = static_cast<const char*>(histogram);
        *data = reinterpret_cast<const xdaqs_mca_data*>(buffer + sizeof(xdaqs_mca_header));
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_run_start(xdaqs_handle handle,
                                                             double duration,
                                                             double period,
                                                             bool reset) {
    auto call = [handle, duration, period, reset]() {
        (void) reset; /* not used */
        auto ctrl = xdaqs_handle_get_controller(handle);
        ctrl->run_histograms(true, duration, period);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_run_start_chans(xdaqs_handle handle,
                                                                   xdaqs_channel* channels,
                                                                   size_t num_channels,
                                                                   double duration,
                                                                   double period,
                                                                   bool reset) {
    auto call = [handle, channels, num_channels, duration, period, reset]() {
        (void) reset; /* not used */
        if (num_channels != 0) {
            null_check(channels, "xdaqs_ctrl_mca_run_start_chans", "channels");
        }
        auto ctrl = xdaqs_handle_get_controller(handle);
        xia::pixie::acq::channel::range range;
        if (num_channels == 0) {
            ctrl->channel_full_range(range);
        } else {
            range.insert(range.end(), channels, channels + num_channels);
        }
        ctrl->run_histograms(range, true, duration, period);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_get_count(xdaqs_handle handle,
                                                             size_t* num_histograms) {
    auto call = [handle, num_histograms]() {
        null_check(num_histograms, "xdaqs_ctrl_mca_get_count",
                   "num_histograms");
        auto ctrl = xdaqs_handle_get_controller(handle);
        *num_histograms = ctrl->mca_bins.count();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_get_length(xdaqs_handle handle,
                                                              size_t* length) {
    auto call = [handle, length]() {
        null_check(length, "xdaqs_ctrl_mca_get_length", "length");
        auto ctrl = xdaqs_handle_get_controller(handle);
        if (!ctrl->mca_bins.empty()) {
            *length =
                xdaqs_mca_header_size() + ctrl->mca_bins.back()->byte_length();
        }
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_max_length(xdaqs_handle handle,
                                                              size_t* length) {
    auto call = [handle, length]() {
        null_check(length, "xdaqs_ctrl_mca_max_length", "length");
        auto ctrl = xdaqs_handle_get_controller(handle);
        auto max_byte_length =
            ctrl->max_histogram_length * sizeof(xdaqs_mca_data);
        *length = xdaqs_mca_header_size() + max_byte_length;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_read(xdaqs_handle handle,
                                                        xdaqs_buffer_data* mca,
                                                        size_t histogram_length,
                                                        xdaqs_timeout timeout) {
    auto call = [handle, mca, &histogram_length, timeout]() {
        null_check(mca, "xdaqs_ctrl_mca_read", "data buffer");
        auto ctrl = xdaqs_handle_get_controller(handle);
        const auto tmo_msecs = xia::pixie::hw::seconds_to_msecs(timeout);
        auto bins = ctrl->mca_bins.pop(tmo_msecs);
        if (!bins) {
            return 0;
        }
        auto expected_length =
            xdaqs_mca_header_size() + bins->byte_length();
        if (histogram_length < expected_length) {
            throw std::invalid_argument("histogram_length");
        }
        xdaqs_mca_header hdr;
        xdaqs_set_mca_header(hdr, *bins);
        std::memcpy(mca, &hdr, xdaqs_mca_header_size());
        std::memcpy(mca + xdaqs_mca_header_size(),
                    bins->data.data(), bins->byte_length());
        return static_cast<int>(bins->byte_length());
    };
    return error_handler(call);
}

XDAQS_EXPORT size_t XDAQS_API xdaqs_wfm_header_size() {
    return sizeof(xdaqs_wfm_header);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_run_id(const void* waveform, int* run_id) {
    null_check(waveform, "xdaqs_wfm_get_run_id", "waveform");
    null_check(run_id, "xdaqs_wfm_get_run_id", "run_id");
    const auto& hdr = xdaqs_get_wfm_header(waveform);
    *run_id = hdr.run_id;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_run_flags(const void* waveform, uint32_t* run_flags) {
    null_check(waveform, "xdaqs_wfm_get_run_flags", "waveform");
    null_check(run_flags, "xdaqs_wfm_get_run_flags", "run_flags");
    const auto& hdr = xdaqs_get_wfm_header(waveform);
    *run_flags = hdr.run_flags;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_run_index(const void* waveform, int* run_index) {
    null_check(waveform, "xdaqs_wfm_get_run_index", "waveform");
    null_check(run_index, "xdaqs_wfm_get_run_index", "run_index");
    const auto& hdr = xdaqs_get_wfm_header(waveform);
    *run_index = static_cast<int>(hdr.run_index);
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_channel(
    const void* waveform, int* channel) {
    null_check(waveform, "xdaqs_wfm_get_channel", "waveform");
    null_check(channel, "xdaqs_wfm_get_channel", "channel");
    const auto& hdr = xdaqs_get_wfm_header(waveform);
    *channel = hdr.channel;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_bits(
    const void* waveform, int* bits) {
    null_check(waveform, "xdaqs_wfm_get_bits", "waveform");
    null_check(bits, "xdaqs_wfm_get_bits", "bits");
    const auto& hdr = xdaqs_get_wfm_header(waveform);
    *bits =  hdr.bits;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_msps(
    const void* waveform, int* msps) {
    null_check(waveform, "xdaqs_wfm_get_msps", "waveform");
    null_check(msps, "xdaqs_wfm_get_msps", "msps");
    const auto& hdr = xdaqs_get_wfm_header(waveform);
    *msps = hdr.msps;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_cps(
    const void* waveform, int* cps) {
    null_check(waveform, "xdaqs_wfm_get_cps", "waveform");
    null_check(cps, "xdaqs_wfm_get_cps", "cps");
    const auto& hdr = xdaqs_get_wfm_header(waveform);
    *cps = hdr.cps;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_data_length(
    const void* waveform, size_t* data_length) {
    null_check(waveform, "xdaqs_wfm_get_data_length", "waveform");
    null_check(data_length, "xdaqs_wfm_get_data_length", "data_length");
    const auto& hdr = xdaqs_get_wfm_header(waveform);
    *data_length = hdr.data_length;
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_data(
    const void* waveform, const xdaqs_wfm_data** data) {
    null_check(waveform, "xdaqs_wfm_get_data", "waveform");
    null_check(data, "xdaqs_wfm_get_data", "data");
    const auto buffer = static_cast<const char*>(waveform);
    *data = reinterpret_cast<const xdaqs_wfm_data*>(
        buffer + sizeof(xdaqs_wfm_header));
    return 0;
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_wfm_run_start(xdaqs_handle handle,
                                                             size_t count,
                                                             double period) {
    auto call = [handle, count, period]() {
        auto ctrl = xdaqs_handle_get_controller(handle);
        if (count == 0) {
            ctrl->run_traces(0., period);
        } else {
            ctrl->run_traces(count, period);
        }
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_wfm_run_start_chans(xdaqs_handle handle,
                                                                   xdaqs_channel* channels,
                                                                   size_t num_channels,
                                                                   size_t count,
                                                                   double period) {
    auto call = [handle, channels, num_channels, count, period]() {
        if (num_channels != 0) {
            null_check(channels, "xdaqs_ctrl_wfm_run_start_chans", "channels");
        }
        auto ctrl = xdaqs_handle_get_controller(handle);
        xia::pixie::acq::channel::range range;
        if (num_channels == 0) {
            ctrl->channel_full_range(range);
        } else {
            range.insert(range.end(), channels, channels + num_channels);
        }
        if (count == 0) {
            ctrl->run_traces(range, 0., period);
        } else {
            ctrl->run_traces(range, count, period);
        }
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_wfm_max_length(xdaqs_handle handle,
                                                              size_t* length) {
    auto call = [handle, length]() {
        null_check(length, "xdaqs_ctrl_wfm_max_length", "length");
        auto ctrl = xdaqs_handle_get_controller(handle);
        size_t max_byte_length =
            ctrl->max_adc_trace_length * sizeof(xdaqs_wfm_data);
        *length = xdaqs_wfm_header_size() + max_byte_length;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_wfm_read(xdaqs_handle handle,
                                                        xdaqs_buffer_data* wfm,
                                                        size_t wfm_data_bytes,
                                                        xdaqs_timeout timeout) {
    auto call = [handle, wfm, wfm_data_bytes, timeout]() {
        null_check(wfm, "xdaqs_ctrl_wfm_read", "buffer data");
        if (wfm_data_bytes <= xdaqs_wfm_header_size()) {
            throw std::runtime_error("");
        }
        auto ctrl = xdaqs_handle_get_controller(handle);
        const auto tmo_msecs = xia::pixie::hw::seconds_to_msecs(timeout);
        auto& hdr = *(::new (static_cast<void*>(wfm)) xdaqs_wfm_header());
        xia::pixie::run::record record;
        size_t rc =
            ctrl->read_trace(wfm + xdaqs_wfm_header_size(),
                             wfm_data_bytes - xdaqs_wfm_header_size(), record,
                             hdr.channel, hdr.bits, hdr.msps, hdr.cps, tmo_msecs);
        if (rc > 0) {
            hdr.data_length = rc;
            hdr.run_id = record.id;
            hdr.run_flags = record.flags;
            hdr.run_index = record.index;
        }
        return static_cast<int>(rc);
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_evt_stats_get_count(xdaqs_handle handle,
                                                                   size_t* num_stats) {
    auto call = [handle, num_stats]() {
        null_check(num_stats, "xdaqs_ctrl_evt_stats_get_count", "num_stats");
        auto ctrl = xdaqs_handle_get_controller(handle);
        *num_stats = ctrl->run_stats.count();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_evt_stats_read(xdaqs_handle handle,
                                                              xdaqs_ctrl_evt_stats* ctrl_stats,
                                                              xdaqs_channel_evt_stats* chan_stats,
                                                              xdaqs_timeout timeout) {
    auto call = [handle, ctrl_stats, chan_stats, timeout]() {
        null_check(ctrl_stats, "xdaqs_ctrl_evt_stats_read", "ctrl_stats");
        null_check(chan_stats, "xdaqs_ctrl_evt_stats_read", "chan_stats");
        std::memset(ctrl_stats, 0, sizeof(xdaqs_ctrl_evt_stats));
        auto ctrl = xdaqs_handle_get_controller(handle);
        const auto tmo_msecs = xia::pixie::hw::seconds_to_msecs(timeout);
        auto evt_stats = ctrl->run_stats.pop(tmo_msecs);
        if (!evt_stats) {
            return 0;
        }
        ctrl_stats->handle = handle;
        ctrl_stats->run_id = evt_stats->record.id;
        ctrl_stats->run_flags = evt_stats->record.flags;
        ctrl_stats->run_index = evt_stats->record.index;
        ctrl_stats->in_events = evt_stats->in_events;
        ctrl_stats->out_events = evt_stats->out_events;
        ctrl_stats->run_time = evt_stats->run_time;
        for (unsigned short ch = 0; ch < ctrl->num_channels; ch++) {
            auto &chan_evt_stats = evt_stats->channels[ch];
            auto &curr_chan_stat = chan_stats[ch];
            curr_chan_stat.channel = ch;
            curr_chan_stat.in_events = chan_evt_stats.in_events;
            curr_chan_stat.out_events = chan_evt_stats.out_events;
            curr_chan_stat.live_time = chan_evt_stats.live_time;
            curr_chan_stat.pass_pileup = chan_evt_stats.pass_pileup;
            curr_chan_stat.ftdt = chan_evt_stats.ftdt;
            curr_chan_stat.icr = chan_evt_stats.icr;
            curr_chan_stat.ocr = chan_evt_stats.ocr;
            curr_chan_stat.dead_time = chan_evt_stats.dead_time;
            curr_chan_stat.oor = chan_evt_stats.oor;
        }
        return 1;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_get(const char* path,
                                                  char* val,
                                                  size_t length) {
    auto call = [&path, &val, &length]() {
        null_check(path, "xdaqs_mib_get", "path");
        null_check(val, "xdaqs_mib_get", "value buffer");
        auto node = xia::mib::find(path);
        node.set_hint(xia::mib::hint::fmt_no_quotes);
        auto s = node.str();
        if (length > (s.length() + 1)) {
            length = s.length() + 1;
        }
        std::memcpy(val, s.c_str(), length - 1);
        val[length - 1] = '\0';
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_get_int(const char* path,
                                                      int* val) {
    auto call = [&path, &val]() {
        null_check(path, "xdaqs_mib_get_int", "path");
        null_check(val, "xdaqs_mib_get_int", "value");
        auto node = xia::mib::find(path);
        *val = node.get<int>();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_get_real(const char* path,
                                                       double* val) {
    auto call = [&path, &val]() {
        null_check(path, "xdaqs_mib_get_real", "path");
        null_check(val, "xdaqs_mib_get_real", "value");
        auto node = xia::mib::find(path);
        *val = node.get<double>();
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_set(const char* path,
                                                  const char* val) {
    auto call = [&path, &val]() {
        null_check(path, "xdaqs_mib_set", "path");
        null_check(val, "xdaqs_mib_set", "value");
        auto node = xia::mib::find(path);
        node.set_value(val);
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_set_int(const char* path,
                                                      int val) {
    auto call = [&path, &val]() {
        null_check(path, "xdaqs_mib_set_int", "path");
        auto node = xia::mib::find(path);
        node = val;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_set_real(const char* path,
                                                       double val) {
    auto call = [&path, &val]() {
        null_check(path, "xdaqs_mib_set_real", "path");
        auto node = xia::mib::find(path);
        node = val;
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_query(const char* query,
                                                    char* resp,
                                                    size_t length) {
    auto call = [&query, &resp, &length]() {
        null_check(query, "xdaqs_mib_query", "query");
        null_check(resp, "xdaqs_mib_query", "resp buffer");
        std::string query_str(query);
        xia::util::string::strings req;
        xia::util::string::split(req, query_str, '=', 2);
        std::regex mib_match(req[0]);
        std::stringstream resp_ss;
        xia::mib::mib_walk_func walker =
                [&resp_ss, &req, &mib_match](xia::mib::node &nod) {
                    auto name = nod.name();
                    if (req[0].empty() || std::regex_search(name, mib_match)) {
                        if (req.size() == 2) {
                            nod.set_value(req[1]);
                        }
                        resp_ss << name << " = " << nod.str() << std::endl;
                    }
                };
        xia::mib::walk(walker);
        std::string resp_str = resp_ss.str();
        if (length > (resp_str.length() + 1)) {
            length = resp_str.length() + 1;
        }
        std::memcpy(resp, resp_str.c_str(), length - 1);
        resp[length - 1] = '\0';
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_cfg_get(const char* path,
                                                  char* val,
                                                  size_t length) {
    auto call = [&path, &val, &length]() {
        null_check(path, "xdaqs_cfg_get", "path");
        null_check(val, "xdaqs_cfg_get", "value buffer");
        std::string str_val = "";
        if (xia::pixie::system::config::has(path)) {
            str_val = xia::pixie::system::config::get(path).get<std::string>();
        }
        if (length > (str_val.length() + 1)) {
            length = str_val.length() + 1;
        }
        std::memcpy(val, str_val.c_str(), length - 1);
        val[length - 1] = '\0';
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_cfg_get_int(const char* path,
                                                      int* val) {
    auto call = [&path, &val]() {
        null_check(path, "xdaqs_cfg_get_int", "path");
        null_check(val, "xdaqs_cfg_get_int", "value");
        if (xia::pixie::system::config::has(path)) {
            *val = xia::pixie::system::config::get(path).get<int>();
        }
        return 0;
    };
    return error_handler(call);
}

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_cfg_get_real(const char* path,
                                                       double* val) {
    auto call = [&path, &val]() {
        null_check(path, "xdaqs_cfg_get_real", "path");
        null_check(val, "xdaqs_cfg_get_real", "value");
        if (xia::pixie::system::config::has(path)) {
            *val = xia::pixie::system::config::get(path).get<double>();
        }
        return 0;
    };
    return error_handler(call);
}
