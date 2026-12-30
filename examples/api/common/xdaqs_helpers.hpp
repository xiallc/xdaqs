/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

#ifndef XDAQS_HELPERS_HPP
#define XDAQS_HELPERS_HPP

/** @file xdaqs_halper.hpp
 * @brief Helpers to support these examples
 */

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <xdaqs.h>

namespace xdaqs {
/* Error */
static std::string error_str(const char* call, int error) {
    std::ostringstream oss;
    oss << "xdaqs_ctrl_connect: [" << error << "] "
        << xdaqs_strerror(error);
    return oss.str();
}

static void raise_error(const char* call, int error) {
    throw std::runtime_error(error_str(call, error));
}

/* Log */
struct logging {
    logging(std::string level, std::string file) {
        std::cout << "Start log: " << file << std::endl;
        int rc = xdaqs_log_start(level.c_str(), file.c_str());
        if (rc != 0) {
            raise_error("xdaqs_log_start", rc);
        }
    }
};

/* Connection */
struct connection {
    std::string addr;
    xdaqs_handle handle;
    connection() { xdaqs_ctrl_invalidate_handle(&handle); }
    connection(const std::string addr_)
        : addr(addr_) {
        std::cout << "Connecting: " << addr << std::endl;
        int rc = xdaqs_ctrl_connect(addr.c_str(), 11111, &handle);
        if (rc != 0) {
            raise_error("xdaqs_ctrl_connect", rc);
        }
    }
    connection(const connection&) = delete;
    connection(connection&& other) noexcept
        : addr(std::move(other.addr)), handle(other.handle) {
        xdaqs_ctrl_invalidate_handle(&other.handle);
    }
    ~connection() {
        if (handle != -1) {
            std::cout << "Disconnecting: " << addr << std::endl;
            int rc = xdaqs_ctrl_disconnect(handle);
            if (rc != 0) {
                std::cout << "error: xdaqs_ctrl_disconnect: "
                          << addr << " (" << label() << ") "
                          << " [" << rc << "] "
                          << xdaqs_strerror(rc)
                          << std::endl;
            }
        }
    }
    connection& operator=(connection&& other) noexcept {
        if (this != &other) {
            if (handle != -1) {
                xdaqs_ctrl_disconnect(handle);
            }
            addr = std::move(other.addr);
            handle = other.handle;
            xdaqs_ctrl_invalidate_handle(&other.handle);
        }
        return *this;
    }
    int group() {
        return xdaqs_ctrl_group(handle);
    }
    int number() {
        return xdaqs_ctrl_number(handle);
    }
    std::string label() {
        return std::to_string(group()) + '.' + std::to_string(number());
    }
    size_t num_channels() {
        size_t num_chans;
        int rc = xdaqs_ctrl_get_num_channels(handle, &num_chans);
        if (rc != 0) {
            raise_error("xdaqs_ctrl_get_num_channels", rc);
        }
        return num_chans;
    }
    size_t mca_max_length() {
        size_t max_length;
        int rc = xdaqs_ctrl_mca_max_length(handle, &max_length);
        if (rc != 0) {
            raise_error("xdaqs_ctrl_mca_max_length", rc);
        }
        return max_length;
    }
    size_t waveform_max_length() {
        size_t max_length;
        int rc = xdaqs_ctrl_wfm_max_length(handle, &max_length);
        if (rc != 0) {
            raise_error("xdaqs_ctrl_wfm_max_length", rc);
        }
        return max_length;
    }
};

using connections = std::vector<connection>;

template<typename T>
std::string humanize(
    T value, const size_t precision = 0, const std::string suffix = "") {
    const char* units = " KMGTPEZY";
    const char* unit = units;
    double num = static_cast<double>(value);
    while (*unit != '\0') {
        if (std::abs(num) < 1024.0) {
            break;
        }
        ++unit;
        num /= 1024.0;
    }
    if (*unit == '\0') {
        --unit;
    }
    std::ostringstream oss;
    oss << std::setprecision(precision) << std::fixed << num << *unit << suffix;
    return oss.str();
}
} // xdaqs

#endif /* XDAQS_HELPERS_HPP */
