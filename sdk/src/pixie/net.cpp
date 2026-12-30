/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2026 XIA LLC, All rights reserved.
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

/** @file net.cpp
 * @brief Implements functions and data structures related to networking
 * support.
 */

#include <pixie/log.hpp>
#include <pixie/net.hpp>

namespace xia {
namespace pixie {
namespace net
{
statistics_mib::statistics_mib(
    connect::statistics& stats_, const std::string& base, const have_mib& has)
    : stats(stats_) {
    attach(base, has);
}

statistics_mib::statistics_mib(connect::statistics& stats_)
    : stats(stats_) {
}

statistics_mib::~statistics_mib() {
    for (auto& mib : mibs) {
        if (mib.nod.valid()) {
            auto name = mib.nod.name();
            mib.nod.reset();
            try {
                mib::remove_if(name);
            } catch (std::exception& e) {
                xia_log(log::error) << "stats: mib: remove: " << e.what();
            }
        }
    }
    mibs.clear();
}

void statistics_mib::attach(const std::string& base, const have_mib& has) {
    if (has.attach) {
        mibs.emplace_back(base + ".attach", stats.attach);
    }
    if (has.detach) {
        mibs.emplace_back(base + ".detach", stats.detach);
    }
    if (has.in) {
        mibs.emplace_back(base + ".in", stats.in);
    }
    if (has.out) {
        mibs.emplace_back(base + ".out", stats.out);
    }
    if (has.no_buffer) {
        mibs.emplace_back(base + ".no-buffer", stats.no_buffer);
    }
    if (has.dropped) {
        mibs.emplace_back(base + ".dropped", stats.no_buffer);
    }
}

void statistics_mib::detach() {
    for (auto& mib : mibs) {
        if (mib.nod.valid()) {
            const auto name = mib.nod.name();
            mib.nod.reset();
            mib::remove_if(name);
        }
    }
    mibs.clear();
    stats.clear();
}

void statistics_mib::enable() {
    for (auto& mib : mibs) {
        if (mib.nod.valid()) {
            mib.nod.enable();
        }
    }
}

void statistics_mib::disable() {
    for (auto& mib : mibs) {
        if (mib.nod.valid()) {
            mib.nod.disable();
        }
    }
}
}  // namespace net
}  // namespace pixie
}  // namespace xia
