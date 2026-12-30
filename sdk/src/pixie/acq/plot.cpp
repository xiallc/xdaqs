/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2024 XIA LLC, All rights reserved.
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

/** @file plot.cpp
 * @brief Implements ASCII plot
 */

#include <algorithm>
#include <limits>
#include <iomanip>
#include <sstream>

#include <pixie/os_compat.h>
#include <pixie/acq/plot.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace plot {

void ascii(
    const hw::adc_trace& trace, write_string_func writer,
    size_t cols, size_t rows) {
    if (trace.empty()) {
        std::ostringstream oss;
        oss << "ADC trace data empty" << std::endl;
        writer(oss.str());
        return;
    }
    hw::adc_word r_min = std::numeric_limits<hw::adc_word>::max();
    hw::adc_word r_max = 0;
    size_t r_unit = 0;
    size_t x_unit;
    for (auto sample : trace) {
        r_max = std::max(r_max, sample);
        r_min = std::min(r_min, sample);
    }
    if (r_max - r_min < static_cast<hw::adc_word>(rows - 1)) {
        r_max += (static_cast<hw::adc_word>(rows) - 1) - (r_max - r_min);
    }
    x_unit = trace.size() / cols;
    r_unit = (r_max - r_min) / (rows - 1);
    for (ssize_t r = static_cast<ssize_t>(rows); r >= 0; --r) {
        std::ostringstream oss;
        hw::adc_word r_top = static_cast<hw::adc_word>((r + 1) * r_unit) + r_min;
        hw::adc_word r_bot = r_top - static_cast<hw::adc_word>(r_unit);
        char dot = ' ';
        oss << std::setw(7) << r_top << " |";
        for (size_t s = 0; s < trace.size(); ++s) {
            if (trace[s] >= r_bot && trace[s] < r_top) {
                dot = 'o';
            }
            if (s != 0 && ((s % static_cast<ssize_t>(x_unit)) == 0)) {
                oss << dot;
                dot = ' ';
            }
        }
        oss << std::endl;
        writer(oss.str());
    }
    std::string dashes(cols, '-');
    std::ostringstream oss;
    oss << std::setw(7) << r_min << " +" << dashes;
    writer(oss.str());
}
};  // namespace plot
};  // namespace acq
};  // namespace pixie
};  // namespace xia
