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

/** @file listmode.hpp
 * @brief Defines an interface to List Mode event data
 */

#ifndef PIXIE_ACQ_LISTMODE_H
#define PIXIE_ACQ_LISTMODE_H

#include <cstdint>
#include <functional>

#include <pixie/hw.hpp>
#include <pixie/pool.hpp>
#include <pixie/utils/time.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace list_mode {
/**
 * @brief List Mode capture stats
 */
struct statistics {
    std::atomic_uint64_t accepted_count;
    std::atomic_uint64_t reject_count;
    std::atomic_uint64_t event_overflow;
    std::atomic_uint64_t event_pileup;
    std::atomic_uint64_t event_energy_mismatch;
    std::atomic_uint64_t event_pileup_mismatch;
    std::atomic_size_t event_rate;
    std::atomic_size_t event_peak_rate;
    std::atomic_size_t events_overflow;
    std::atomic_size_t events_requests;
    std::atomic_size_t events_empty;
    uint64_t last_event_count;
    statistics();
    statistics(const statistics& other);
    void clear();
    void clear_events();
    statistics& operator=(const statistics& from);
    statistics operator+(const statistics& right);
    statistics& operator+=(const statistics& right);
};

struct events {
    using event_data = hw::list_mode_event_data;
    using event_data_ptr = event_data*;

    /*
     * The period of time the capture was taken over
     */
    util::time::datetime_timepoint start_time;
    util::time::datetime_timepoint end_time;

    /*
     * The statistics
     */
    statistics stats;

    /*
     * The event data
     */
    size_t level;
    hw::list_mode_events data;

    events();
    ~events();

    void start();
    void end();

    inline bool empty() const;
    inline void clear();
    inline size_t remaining() const;
    inline event_data* at();
    inline void erase(const size_t size);
    inline size_t move(event_data_ptr to, const size_t size);
};

/*
 * The events handle, queue and pool
 */
using events_type = pool::object_type<events>;
using events_handle = pool::handle_type<events_type>;
using events_queue = pool::queue<events_type>;
using events_pool = pool::pool<events_type>;

bool events::empty() const {
    return level == 0;
}

void events::clear() {
    level = 0;
}

size_t events::remaining() const {
    return data.size() - level;
}

events::event_data* events::at() {
    return data.data() + level;
}

void events::erase(const size_t size) {
    if (size < level) {
        const auto remaining = level - size;
        auto* ptr = data.data();
        std::memmove(ptr, ptr + size, remaining);
        level = remaining;
    } else {
        level = 0;
    }
}

size_t events::move(event_data_ptr to, const size_t size) {
    const size_t move_size = std::min(size, level);
    if (move_size > 0) {
        std::memcpy(to, data.data(), move_size);
        erase(move_size);
    }
    return move_size;
}

/*
 * Parse the list mode interface into pieces. The format is:
 *
 *   iface,args
 */
std::string get_iface(const std::string iface);
std::string get_iface_args(const std::string iface);
}  // namespace list_mode
}  // namespace acq
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_ACQ_LISTMODE_H
