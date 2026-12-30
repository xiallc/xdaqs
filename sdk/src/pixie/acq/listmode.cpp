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

/** @file listmode.cpp
 * @brief Implements functions and data structures related to the
 * Listmode.
 */

#include <pixie/log.hpp>

#include <pixie/acq/listmode.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace list_mode {
events::events() : level(0) {
}

events::~events() {
}

void events::start() {
    level = 0;
    start_time = util::time::now();
}

void events::end() {
    end_time = util::time::now();
}

statistics::statistics() {
    clear();
}

statistics::statistics(const statistics& other)
    : accepted_count(other.accepted_count.load()),
      reject_count(other.reject_count.load()),
      event_overflow(other.event_overflow.load()),
      event_pileup(other.event_pileup.load()),
      event_energy_mismatch(other.event_energy_mismatch.load()),
      event_pileup_mismatch(other.event_pileup_mismatch.load()),
      event_rate(other.event_rate.load()),
      event_peak_rate(other.event_peak_rate.load()),
      events_overflow(other.events_overflow.load()),
      events_requests(other.events_requests.load()),
      events_empty(other.events_empty.load()),
      last_event_count(other.last_event_count) {
}

void statistics::clear() {
    clear_events();
    events_overflow = 0;
    events_requests = 0;
    events_empty = 0;
}

void statistics::clear_events() {
    accepted_count = 0;
    reject_count = 0;
    event_overflow = 0;
    event_pileup = 0;
    event_energy_mismatch = 0;
    event_pileup_mismatch = 0;
    event_rate = 0;
    event_peak_rate = 0;
    last_event_count = 0;
}

statistics statistics::operator+(const statistics& right) {
    statistics s = *this;
    s += right;
    return s;
}

statistics& statistics::operator+=(const statistics& right) {
    accepted_count += right.accepted_count;
    reject_count += right.reject_count;
    event_overflow += right.event_overflow;
    event_pileup += right.event_pileup;
    event_energy_mismatch += right.event_energy_mismatch;
    event_pileup_mismatch += right.event_pileup_mismatch;
    event_rate += right.event_rate;
    event_peak_rate =
        std::max(event_peak_rate.load(), right.event_peak_rate.load());
    events_overflow += right.events_overflow;
    events_requests += right.events_requests;
    events_empty += right.events_empty;
    return *this;
}

std::string get_iface(const std::string iface) {
    auto comma = iface.find_first_of(',');
    return iface.substr(0, comma);
}

std::string get_iface_args(const std::string iface) {
    std::string args;
    auto comma = iface.find_first_of(',');
    if (comma != std::string::npos) {
        args = iface.substr(comma + 1);
    }
    return args;
}
}  // namespace list_mode
}  // namespace acq
}  // namespace pixie
}  // namespace xia
