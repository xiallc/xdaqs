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

#include <stdexcept>

#include <cs/timer.hpp>

#if __rtems__
#include <rtems.h>
#endif /* __rtems__ */

namespace cs {
namespace timer {

#if __rtems__
static rtems_id get_rtems_id(const uintptr_t id) {
    return static_cast<rtems_id>(id);
}

static rtems_timer_service_routine periodic_timer_handler(rtems_id id, void* data) {
    /* pass to the static routing in the class to get access to the private members */
    periodic* ptimer = reinterpret_cast<periodic*>(data);
    if (ptimer->active() && get_rtems_id(ptimer->id) == id && ptimer->handler) {
        rtems_timer_reset(id);
        ptimer->handler();
    }
}
#endif /* __rtems__ */

periodic::periodic()
    : id(0), active_(false) {
#if __rtems__
    rtems_id rid;
    auto sc = rtems_timer_create(rtems_build_name('C', 'S', 't', 'r'), &rid);
    if (sc != RTEMS_SUCCESSFUL) {
        std::string error = "cs: timer: periodic: create: ";
        throw std::runtime_error(error + rtems_status_text(sc));
    }
    id = static_cast<uintptr_t>(rid);
#endif /* __rtems__ */
}

periodic::periodic(periodic&& from)
    : id(from.id) {
    active_.store(from.active_.exchange(false));
    from.id = 0;
}

periodic::~periodic() {
    if (id != 0) {
        active_.store(false);
#if __rtems__
        rtems_timer_cancel(get_rtems_id(id));
        rtems_timer_delete(get_rtems_id(id));
#endif /* __rtems__ */
    }
}

bool periodic::start(size_t period_usec) {
    bool was_active = active_.exchange(true);
    if (was_active) {
        return false;
    }
    if (!handler) {
        active_.store(false);
        return false;
    }
#if __rtems__
    auto ticks = RTEMS_MICROSECONDS_TO_TICKS(period_usec);
    if (period_usec != 0 && ticks == 0) {
        ticks = 1;
    }
    auto sc =
        rtems_timer_server_fire_after(
            get_rtems_id(id), ticks, periodic_timer_handler, this);
    if (sc != RTEMS_SUCCESSFUL) {
        active_.store(false);
        std::string error = "cs: timer: periodic: start: ";
        throw std::runtime_error(error + rtems_status_text(sc));
    }
    return true;
#else /* __rtems__ */
    (void) period_usec;
    return false;
#endif /* __rtems__ */
}

void periodic::stop() {
    bool was_active = active_.exchange(false);
    if (was_active) {
#if __rtems__
        auto sc = rtems_timer_cancel(get_rtems_id(id));
        if (sc != RTEMS_SUCCESSFUL) {
            std::string error = "cs: timer: periodic: stop: ";
            throw std::runtime_error(error + rtems_status_text(sc));
        }
#endif /* __rtems__ */
    }
}

bool periodic::restart() {
    bool was_active = active_.exchange(true);
    if (was_active) {
        return false;
    }
    if (!handler) {
        active_.store(false);
        return false;
    }
#if __rtems__
    auto sc = rtems_timer_reset(get_rtems_id(id));
    if (sc != RTEMS_SUCCESSFUL) {
        active_.store(false);
        return false;
    }
    return true;
#else /* __rtems__ */
    return false;
#endif /* __rtems__ */
}

periodic& periodic::operator=(periodic&& from) {
    id = from.id;
    active_.store(from.active_.exchange(false));
    from.id = 0;
    return *this;
}
}  // namespace timer
}  // namespace cs
