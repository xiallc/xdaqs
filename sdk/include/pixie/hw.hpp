/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2021 XIA LLC, All rights reserved.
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

/** @file hw.hpp
 * @brief Defines hardware specific data.
 */

#ifndef PIXIE_HW_H
#define PIXIE_HW_H

#include <chrono>
#include <thread>
#include <vector>

#include <cstdint>

#include <pixie/error.hpp>

namespace xia {
namespace pixie {
/**
 * @brief Collects Pixie-16 specific hardware information.
 */
namespace hw {
/**
 * @brief Defines how we store time as seconds. It is a double where
 *        fractional parts are parts of a second.
 */
using seconds = double;

/**
 * @brief If seconds is forever the period is not bounded.
 */
static constexpr seconds forever = 0.0;

/**
 * @brief Defines a type for memory register addresses.
 */
using address = uintptr_t;

/**
 * @brief Defines a type for the basic unit of read/write communication
 */
using word = uint32_t;

/**
 * @brief defines a type for a pointer to a word
 */
using word_ptr = word*;

/**
 * @brief defines a type for a const pointer to a word
 */
using const_word_ptr = const word*;

/**
 * @brief Defines a type for a vector of words. Used to handle blocks of memory.
 */
using words = std::vector<word>;

/**
 * @brief Defines a type for ADC trace words.
 */
using adc_word = uint16_t;

/**
 * @brief defines a type for ADC traces
 */
using adc_trace = std::vector<adc_word>;

/**
 * @brief defines a type for a container of ADC traces
 */
using adc_traces = std::vector<adc_trace>;

/**
 * @brief Defines a type for trace data.
 */
using trace_data = uint8_t;

/**
 * @brief Defines a type for trace data pointers.
 */
using trace_data_ptr = trace_data*;

/**
 * @brief Defines a type for MCA bin words.
 */
using mca_bin_word = uint32_t;

/**
 * @brief defines a type for MCA bins
 */
using mca_bins = std::vector<mca_bin_word>;

/**
 * @brief Defines a type for List Mode event words.
 */
using list_mode_event_word = uint16_t;

/**
 * @brief Defines a type for List Mode event data.
 */
using list_mode_event_data = uint8_t;

/**
 * @brief Defines a type for List Mode event data pointers.
 */
using list_mode_event_data_ptr = list_mode_event_data*;

/**
 * @brief defines a type for Listnmode events
 */
using list_mode_events = std::vector<list_mode_event_data>;

/**
 * @brief defines a type for a container of doubles
 */
using doubles = std::vector<double>;

/*
 * Value type.
 */
using value_type = uint32_t;

/*
 * Values.
 */
using values = std::vector<value_type>;

/*
 * Synchronising direction
 */
enum struct sync_mode {
    none,
    to_hw,
    from_hw,
    to_from_hw
};

/**
 * @brief Defines a type for Hardware errors
 */
using error = error::error;

/**
 * @brief Wait in microseconds.
 * @todo We need to check how well this works.
 * @param microseconds The number of microseconds we should wait.
 */
inline void wait(size_t microseconds) {
    std::this_thread::sleep_for(
        std::chrono::microseconds(microseconds));
}

/**
 * Bus interface calls.
 */
inline word read_word(void* addr) {
    volatile word* ptr = static_cast<volatile word*>(addr);
    return *ptr;
}

inline word read_word(void* addr, const int offset) {
    volatile word* ptr = static_cast<volatile word*>(addr);
    return *(ptr + (offset / 4));
}

inline void write_word(void* addr, const word value) {
    volatile word* ptr = static_cast<volatile word*>(addr);
    *ptr = value;
}

inline void write_word(void* addr, const int offset, const word value) {
    volatile word* ptr = static_cast<volatile word*>(addr);
    *(ptr + (offset / 4)) = value;
}

/**
 * Seconds calls
 */
inline size_t seconds_to_secs(seconds secs) {
    return static_cast<size_t>(secs);
}
inline size_t seconds_to_msecs(seconds secs) {
    return static_cast<size_t>(secs * 1e3);
}
inline size_t seconds_to_usecs(seconds secs) {
    return static_cast<size_t>(secs * 1e6);
}
inline uint64_t seconds_to_nsecs(seconds secs) {
    return static_cast<uint64_t>(secs * 1e9);
}

/*
 * Convert seconds to a count of microseconds rounded up.
 */
size_t seconds_to_count_seconds(hw::seconds time, hw::seconds period);
size_t seconds_to_count_usecs(hw::seconds time, size_t period);

/*
 * Formatted output seconds with `forever`
 */
std::string seconds_str(seconds secs);
}  // namespace hw
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_HW_H
