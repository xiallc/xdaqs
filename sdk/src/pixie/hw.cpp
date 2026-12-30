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

/** @file hw.cpp
 * @brief Implements hardware support the SDK.
 */


#include <cmath>
#include <iomanip>
#include <sstream>

#include <pixie/hw.hpp>

namespace xia {
namespace pixie {
namespace hw {
size_t seconds_to_count_seconds(hw::seconds time, hw::seconds period) {
  if (time == hw::forever || period == 0.0) {
        return 0;
  }
  return static_cast<size_t>(std::ceil((time * 1e6) / (period * 1e6)));
}

size_t seconds_to_count_usecs(hw::seconds time, size_t period) {
  if (time == hw::forever || period == 0) {
        return 0;
  }
  return static_cast<size_t>(std::ceil((time * 1e6) / (period * 1.0)));
}

std::string seconds_str(seconds secs) {
    std::ostringstream oss;
    if (secs == forever) {
        oss << "forever";
    } else {
        oss << std::fixed << std::setprecision(3) << secs;
    }
    return oss.str();
}
}  // namespace hw
}  // namespace pixie
}  // namespace xia
