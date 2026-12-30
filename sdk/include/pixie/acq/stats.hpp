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

/** @file stats.hpp
 * @brief Defines functions and data structures related to acquisition
 * statistics.
 */

#ifndef PIXIE_ACQ_STATS_H
#define PIXIE_ACQ_STATS_H

#include <array>

#include <pixie/fixture.hpp>
#include <pixie/format.hpp>
#include <pixie/mib.hpp>
#include <pixie/param.hpp>
#include <pixie/pool.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace stats {
/* Can be overridden on the compiler command line */
#if !defined(PIXIE_ACQ_STATS_CHANNELS)
    #define PIXIE_ACQ_STATS_CHANNELS 64
#endif

using value_type = uint64_t;

/**
 * @brief The ttpe of capture used to get the statistics
 */
enum struct capture_type {
    unknown,
    skewed,
    snapshot
};

/**
 * @brief A data structure holding channel statistics read from the module.
 */
struct channel {
    double live_time;          /* seconds */
    value_type in_events;      /* count */
    value_type out_events;     /* count */
    value_type pass_pileup;    /* count */
    double ftdt;               /* seconds */
    double icr;                /* HZ */
    double ocr;                /* HZ */
    double dead_time;          /* % */
    double oor;                /* HZ */

    channel();

    void clear();

    channel& operator=(const channel& c);
};

/**
 * @brief A data structure aggregating module and channel statistics from a single module.
 */
struct stats {
    static constexpr size_t stats_channels = PIXIE_ACQ_STATS_CHANNELS;
    using channels_stats = std::array<channel, stats_channels>;

    run::record record;

    capture_type capture;

    double run_time;           /* seconds */
    value_type in_events;      /* count */
    value_type out_events;     /* count */

    channels_stats channels;

    stats();

    void clear();

    void capture_check();

    stats& operator=(const stats& s);
};

using stats_type = pool::object_type<stats>;
using handle = pool::handle_type<stats_type>;
using queue = pool::queue<stats_type>;
using pool = pool::pool<stats_type>;

/**
 * @breif Get the label for a type of capture
 */
const char* capture_label(capture_type capture);
}  // namespace stats
}  // namespace acq
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_ACQ_STATS_H
