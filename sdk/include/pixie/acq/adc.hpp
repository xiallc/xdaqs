/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2025 XIA LLC, All rights reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/** @file adc.hpp
 * @brief Defines an interface to ADC data
 */

#ifndef PIXIE_ACQ_ADC_H
#define PIXIE_ACQ_ADC_H

#include <cstdint>
#include <functional>

#include <pixie/hw.hpp>
#include <pixie/pool.hpp>
#include <pixie/run.hpp>
#include <pixie/utils/io.hpp>
#include <pixie/utils/time.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace adc {
/**
 * ADC test modes
 */
enum struct test_mode {
    off,              /**< Disable test modes, default */
    fs_plus,          /**< +FS or +ve full scale */
    fs_minus,         /**< -FS or -ve full scale */
    midscale,         /**< Midscale of the range */
    checkerboard,     /**< Checkerboard or zero/one data */
    pn23,             /**< PN23 longitudinal test */
    pn9,              /**< PN9 longitudinal test */
    one_zero,         /**< One/zero alternating data words */
    ramp              /**< Ramp the value */
};

struct trace {
    static constexpr size_t header_size =
        sizeof(uint32_t) + (3 * sizeof(uint16_t));

    /*
     * Trace metadata
     */
    pixie::run::record record;
    int channel;
    int bits;
    int msp;
    int cps;

    /*
     * Sample range.
     */
    uint16_t min;
    uint16_t max;

    /*
     * The time the capture happened
     */
    util::time::datetime_timepoint timestamp;

    /*
     * The ADC trace data
     */
    hw::adc_trace data;

    trace();
    ~trace();

    size_t byte_length() const;
};

/*
 * The trace handle, queue and pool
 */
using trace_type = pool::object_type<trace>;
using trace_handle = pool::handle_type<trace_type>;
using trace_queue = pool::queue<trace_type>;
using trace_pool = pool::pool<trace_type>;

/**
 * Trace protocol header
 */
struct header {
    static constexpr size_t size =
        (4 * sizeof(uint32_t)) + (3 * sizeof(uint16_t));

    uint32_t status_word;
    uint32_t run_id;
    uint32_t run_flags;
    uint32_t run_index;
    uint16_t cps;
    uint16_t max;
    uint16_t min;

    header(trace& trace_);
    header();

    void insert(util::io::bytestream& bs);
    void extract(util::io::bytestream& bs);

    void get(trace& trace_);
    void set(trace& trace_);

    bool valid_size();
    size_t get_size();

    template<typename T>
    util::io::bytestream make_bs(T data) {
        return util::io::bytestream(data, size);
    }
};

inline size_t trace::byte_length() const {
    return data.size() * sizeof(hw::adc_trace::value_type);
}

/*
 * Make an ADC port
 */
void make_port();

/**
 * Helpers for the ADC test mode and the `unsigned int` set
 * interface.
 */
test_mode get_test_mode(unsigned int mode_value);
bool check_test_mode(unsigned int mode_value);
const char* test_mode_label(test_mode mode);
}  // namespace adc
}  // namespace acq
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_ACQ_ADC_H
