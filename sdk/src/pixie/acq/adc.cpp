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

/** @file adc.cpp
 * @brief Implements functions and data structures related to the
 * ADC.
 */

#include <pixie/log.hpp>
#include <pixie/run.hpp>

#include <pixie/acq/adc.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace adc {
trace::trace()
    : channel(-1), bits(0), msp(0), cps(0), min(0), max(0) {
}

trace::~trace() {
}

header::header(trace& trace_) {
    set(trace_);
}

header::header()
    : status_word(0), run_id(0), run_flags(0), run_index(0), cps(0),
      max(0), min(0) {
}

void header::insert(util::io::bytestream& bs) {
    bs << status_word
       << run_id
       << run_flags
       << run_index
       << cps
       << max
       << min;
}

void header::extract(util::io::bytestream& bs) {
    bs >> status_word
       >> run_id
       >> run_flags
       >> run_index
       >> cps
       >> max
       >> min;
}

void header::get(trace& trace_) {
    trace_.record = run::record(run_id, run_flags, run_index);
    trace_.bits = (status_word >> 19) & 0x1f;
    trace_.msp = (status_word >> 8) & 0xff;
    trace_.channel = status_word & 0xff;
    trace_.cps = cps;
    trace_.max = max;
    trace_.min = min;
}

void header::set(trace& trace_) {
    status_word =
        ((size & 0xff) << 24) |
        ((trace_.bits & 0x1f) << 19) |
        ((trace_.msp & 0x7ff) << 8) |
        (trace_.channel & 0xff);
    run_id = trace_.record.id;
    run_flags = trace_.record.flags;
    run_index = static_cast<uint32_t>(trace_.record.index);
    cps = static_cast<uint16_t>(trace_.cps);
    max = trace_.max;
    min = trace_.min;
}

bool header::valid_size() {
    return get_size() == size;
}

size_t header::get_size() {
    return status_word >> 24;
}

test_mode get_test_mode(unsigned int mode_value) {
    return static_cast<test_mode>(mode_value);
}

bool check_test_mode(unsigned int mode_value) {
    bool result = true;
    switch (get_test_mode(mode_value)) {
    default:
        result = false;
        break;
    case test_mode::off:
    case test_mode::fs_plus:
    case test_mode::fs_minus:
    case test_mode::midscale:
    case test_mode::checkerboard:
    case test_mode::pn23:
    case test_mode::pn9:
    case test_mode::one_zero:
    case test_mode::ramp:
        break;
    }
    return result;
}

const char* test_mode_label(test_mode mode) {
    const char* label = "invalid";
    switch (mode) {
    default:
        break;
    case test_mode::off:
        label = "off";
        break;
    case test_mode::fs_plus:
        label = "+FS";
        break;
    case test_mode::fs_minus:
        label = "-FS";
        break;
    case test_mode::midscale:
        label = "midscale";
        break;
    case test_mode::checkerboard:
        label = "checkerboard";
        break;
    case test_mode::pn23:
        label = "pn23";
        break;
    case test_mode::pn9:
        label = "pn9";
        break;
    case test_mode::one_zero:
        label = "one/zero";
        break;
    case test_mode::ramp:
        label = "ramp";
        break;
    }
    return label;
}
}  // namespace adc
}  // namespace acq
}  // namespace pixie
}  // namespace xia
