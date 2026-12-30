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

/** @file mca.hpp
 * @brief Defines an interface to MCA data
 */

#ifndef PIXIE_ACQ_MCA_H
#define PIXIE_ACQ_MCA_H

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
namespace mca {
/**
 * @brief MCA stats
 */
struct statistics {
    std::atomic_uint64_t event_count;
    std::atomic_uint64_t event_overflow;
    std::atomic_uint64_t event_pileup;
    std::atomic_size_t event_rate;
    std::atomic_size_t event_peak_rate;
    uint64_t last_event_count;
    statistics();
    statistics(const statistics& other);
    void clear();
    statistics& operator=(const statistics& from);
    statistics operator+(const statistics& right);
    statistics& operator+=(const statistics& right);
};

struct bins {
    /*
     * The run record metadata
     */
    pixie::run::record record;

    /*
     * The channel the trace is captured from
     */
    int channel;

    /*
     * ROI values
     */
    size_t bin_base;
    size_t num_bins;

    /*
     * Bin range.
     */
    size_t min;
    size_t max;

    /*
     * The period of capture
     */
    util::time::timepoint time;

    /*
     * Stats
     */
    statistics stats;

    /*
     * The MCA bin data
     */
    hw::mca_bins data;

    bins();
    ~bins();

    void copy(bins& to) const;
    bins& operator=(const bins& from);

    void start(int channel, size_t num_bins);
    void end();

    size_t byte_length() const;
};

/*
 * The trace handle, queue and pool
 */
using bins_type = pool::object_type<bins>;
using bins_handle = pool::handle_type<bins_type>;
using bins_queue = pool::queue<bins_type>;
using bins_pool = pool::pool<bins_type>;

/**
 * MCA protocol header
 */
struct header {
    static constexpr size_t size =
        (4 * sizeof(uint32_t)) + (2 * sizeof(uint16_t)) + (8 * sizeof(uint32_t));

    uint32_t status_word;
    uint32_t run_id;
    uint32_t run_flags;
    uint32_t run_index;
    uint16_t base_bin;
    uint16_t num_bins;
    uint32_t max;
    uint32_t min;
    uint32_t event_count;
    uint32_t event_overflow;
    uint32_t event_pileup;
    uint32_t event_rate;
    uint32_t event_peak_rate;
    uint32_t period;

    header(bins& bins_);
    header();

    void insert(util::io::bytestream& bs);
    void extract(util::io::bytestream& bs);

    void get(bins& bins_);
    void set(bins& bins_);

    bool valid_size();
    size_t get_size();

    template<typename T>
    util::io::bytestream make_bs(T data) {
        return util::io::bytestream(data, size);
    }
};

/**
 * @brief MCA pool stats
 */
struct pool_stats {
    std::atomic_size_t bins_overflow;
    std::atomic_size_t bins_requests;
    std::atomic_size_t bins_empty;
    pool_stats();
    pool_stats(const pool_stats& other);
    void clear();
};

inline size_t bins::byte_length() const {
    return num_bins * sizeof(hw::mca_bins::value_type);
}
}  // namespace mca
}  // namespace acq
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_ACQ_MCA_H
