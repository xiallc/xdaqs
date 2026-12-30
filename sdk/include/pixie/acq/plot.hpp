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

/** @file plot.hpp
 * @brief Plots data as an ASCII graph. Useful for simple checks of
 * signals.
 */

#ifndef PIXIE_ACQ_PLOT_H
#define PIXIE_ACQ_PLOT_H

#include <functional>

#include <pixie/hw.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace plot {

using write_string_func = std::function<void(const std::string& out)>;

/**
 * @brief ASCII Plot
 */
void ascii(
    const hw::adc_trace& trace, write_string_func writer,
    size_t cols = 70, size_t rows = 40);
}  // namespace plot
}  // namespace acq
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_ACQ_PLOT_H
