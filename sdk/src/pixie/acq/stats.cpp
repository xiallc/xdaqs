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
 * @brief Implements functions and data structures related to acquisition
 * statistics.
 */

#include <pixie/acq/stats.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace stats {
channel::channel() {
    clear();
}

void channel::clear() {
    live_time = 0.0;
    in_events = 0;
    out_events = 0;
    pass_pileup = 0;
    ftdt = 0.0;
    icr = 0.0;
    ocr = 0.0;
    dead_time = 0.0;
    oor = 0.0;
}

channel& channel::operator=(const channel& c) {
    live_time = c.live_time;
    in_events = c.in_events;
    out_events = c.out_events;
    pass_pileup = c.pass_pileup;
    ftdt = c.ftdt;
    icr = c.icr;
    ocr = c.ocr;
    dead_time = c.dead_time;
    oor = c.oor;
    return *this;
}

stats::stats() {
    clear();
}

void stats::clear() {
    record.reset();
    capture = capture_type::unknown;
    run_time = 0.0;
    in_events = 0;
    out_events = 0;
    for (auto& ch : channels) {
        ch.clear();
    }
}

void stats::capture_check() {
    bool flaw = false;
    if (in_events < out_events) {
        flaw = true;
    } else {
        for (const auto& chan : channels) {
            if (chan.live_time == 0.0) {
                flaw = true;
                break;
            }
        }
    }
    if (flaw) {
        capture = capture_type::unknown;
    }
}

stats& stats::operator=(const stats& s) {
    capture = s.capture;
    in_events = s.in_events;
    out_events = s.out_events;
    run_time = s.run_time;
    for (size_t c = 0; c < s.channels.size(); c++) {
        channels[c] = s.channels[c];
    }
    return *this;
}

const char* capture_label(capture_type capture) {
    const char* s = "unknown";
    switch (capture) {
        case capture_type::unknown:
        default:
            break;
        case capture_type::skewed:
            s = "skewed";
            break;
        case capture_type::snapshot:
            s = "snapshot";
            break;
    }
    return s;
}
}
}
}
}
