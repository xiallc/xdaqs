/*
 * Copyright (C) 2025 Contemporary Software Pty Ltd
 * All rights reserved.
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

#ifndef CS_TIMER_HPP
#define CS_TIMER_HPP

#include <atomic>
#include <functional>

namespace cs {
namespace timer {
/**
 * @brief A periodic timer based on the timer server
 */
struct periodic {
    using handler_type = std::function<void()>;

    uintptr_t id;

    /**
     * The handler is called on the timer server thread. Use it to
     * trigger another thread.
     */
    handler_type handler;

    periodic();
    periodic(const periodic& ) = delete;
    periodic(periodic&& from);
    ~periodic();
    /**
     * Start the timer with a period.
     * @param period The time in usecs
     * @retval true The timer was started
     * @retval false The timer was already active
     */
    bool start(size_t period_usec);
    /**
     * Stop the timer if running
     */
    void stop();
    /**
     * Restart the timer.
     */
    bool restart();
    /**
     * The timer is active
     * @retval true The timer is active
     * @retval false The timer is not active
     */
    inline bool active() const {
        return active_.load();
    }

    periodic& operator=(const periodic& ) = delete;
    periodic& operator=(periodic&& from);

private:
    std::atomic_bool active_;
};
}  // namespace timer
}  // namespace cs

#endif /* CS_TIMER_HPP */
