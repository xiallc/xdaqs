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

/** @file mca.cpp
 * @brief Implements functions and data structures related to the
 * MCA.
 */

#include <pixie/log.hpp>

#include <pixie/acq/mca.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace mca {
statistics::statistics() {
    clear();
}

statistics::statistics(const statistics& other)
    : event_count(other.event_count.load()),
      event_overflow(other.event_overflow.load()),
      event_pileup(other.event_pileup.load()),
      event_rate(other.event_rate.load()),
      event_peak_rate(other.event_peak_rate.load()),
      last_event_count(other.last_event_count) {
}

void statistics::clear() {
    event_count = 0;
    event_overflow = 0;
    event_pileup = 0;
    event_rate = 0;
    event_peak_rate = 0;
    last_event_count = 0;
}

statistics& statistics::operator=(const statistics& from) {
    event_count = from.event_count.load();
    event_overflow = from.event_overflow.load();
    event_pileup = from.event_pileup.load();
    event_rate = from.event_rate.load();
    event_peak_rate = from.event_peak_rate.load();
    last_event_count = from.last_event_count;
    return *this;
}

statistics statistics::operator+(const statistics& right) {
    statistics s = *this;
    s += right;
    return s;
}

statistics& statistics::operator+=(const statistics& right) {
    event_count += right.event_count;
    event_overflow += right.event_overflow;
    event_pileup += right.event_pileup;
    return *this;
}

bins::bins() : channel(-1), bin_base(0), num_bins(0), min(0), max(0) {
}

bins::~bins() {
}

void bins::copy(bins& to) const {
    if (&to != this) {
        to.record = record;
        to.time = time;
        to.channel = channel;
        to.bin_base = bin_base;
        to.num_bins = num_bins;
        to.max = max;
        to.min = min;
        to.stats = stats;
        const auto size = data.size();
        to.data.resize(size);
        std::memcpy(
            to.data.data(), data.data(), byte_length());
    }
}

bins& bins::operator=(const bins& from) {
    from.copy(*this);
    return *this;
}

void bins::start(int channel_, size_t num_bins_) {
    channel = channel_;
    num_bins = num_bins_ == 0 ? data.size() : num_bins_;
    max = 0;
    min = std::numeric_limits<size_t>::max();;
    std::memset(data.data(), 0, byte_length());
    stats.clear();
    time.restart();
}

void bins::end() {
    time.end();
}

header::header(bins& bins_) {
    set(bins_);
}

header::header()
    : status_word(0), run_id(0), run_flags(0), run_index(0), base_bin(0),
      num_bins(0), max(0), min(0), event_count(0), event_overflow(0),
      event_pileup(0), event_rate(0) {
}

void header::insert(util::io::bytestream& bs) {
    bs << status_word
       << run_id
       << run_flags
       << run_index
       << base_bin
       << num_bins
       << max
       << min
       << period
       << event_count
       << event_overflow
       << event_pileup
       << event_rate
       << event_peak_rate;
}

void header::extract(util::io::bytestream& bs) {
    bs >> status_word
       >> run_id
       >> run_flags
       >> run_index
       >> base_bin
       >> num_bins
       >> max
       >> min
       >> period
       >> event_count
       >> event_overflow
       >> event_pileup
       >> event_rate
       >> event_peak_rate;
}

void header::get(bins& bins_) {
    bins_.record = run::record(run_id, run_flags, run_index);
    bins_.channel = status_word & 0xff;
    bins_.bin_base = base_bin;
    bins_.num_bins = num_bins;
    bins_.max = max;
    bins_.min = min;
    bins_.stats.event_count = event_count;
    bins_.stats.event_overflow = event_overflow;
    bins_.stats.event_pileup = event_pileup;
    bins_.stats.event_rate = event_rate;
    bins_.stats.event_peak_rate = event_peak_rate;
    bins_.time.set_msecs(period);
}

void header::set(bins& bins_) {
    status_word = (size << 24) | (bins_.channel & 0xff);
    run_id = bins_.record.id;
    run_flags = bins_.record.flags;
    run_index = static_cast<uint32_t>(bins_.record.index);
    base_bin = static_cast<uint16_t>(bins_.bin_base);
    num_bins = static_cast<uint16_t>(bins_.num_bins);
    max = static_cast<uint32_t>(bins_.max);
    min = static_cast<uint32_t>(bins_.min);
    event_count = static_cast<uint32_t>(bins_.stats.event_count);
    event_overflow = static_cast<uint32_t>(bins_.stats.event_overflow);
    event_pileup = static_cast<uint32_t>(bins_.stats.event_pileup);
    event_rate = static_cast<uint32_t>(bins_.stats.event_rate);
    event_peak_rate = static_cast<uint32_t>(bins_.stats.event_peak_rate);
    period = static_cast<uint32_t>(bins_.time.msecs());
}

bool header::valid_size() {
    return get_size() == size;
}

size_t header::get_size() {
    return status_word >> 24;
}

pool_stats::pool_stats() {
    clear();
}

pool_stats::pool_stats(const pool_stats& other)
    : bins_overflow(other.bins_overflow.load()),
      bins_requests(other.bins_requests.load()),
      bins_empty(other.bins_empty.load()) {
}

void pool_stats::clear() {
    bins_overflow = 0;
    bins_requests = 0;
    bins_empty = 0;
}
}  // namespace mca
}  // namespace acq
}  // namespace pixie
}  // namespace xia
