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

/** @file run.cpp
 * @brief Implements functions and data structures related to run task
 * support.
 */

#include <pixie/error.hpp>
#include <pixie/hw.hpp>
#include <pixie/log.hpp>
#include <pixie/run.hpp>

namespace xia {
namespace pixie {
namespace run {

static std::atomic<id_type> run_id{0};

static size_t type_index(const task_type type) {
    switch (type) {
        case task_type::adc_traces:
            return 0;
        case task_type::histograms:
            return 1;
        case task_type::list_mode:
            return 2;
        default:
            break;
    }
    throw std::runtime_error("run: type index: invalid type");
}

task_record::task_record() : id(0), flags(0), index(0) {
}

task_record::task_record(
    const id_type id_, const flags_type flags_, const size_t index_)
    : id(id_), flags(flags_), index(index_) {
}

task_record::task_record(task_record& other) {
    *this = other;
}

void task_record::start(const id_type id_) {
    lock_guard guard(lock);
    if (id_ == 0) {
        id = ++run_id;
    } else {
        id = id_;
    }
    set_flags(run_flag_active | run_flag_start);
    index = 0;
}

void task_record::end() {
    lock_guard guard(lock);
    set_flags(run_flag_end);
}

record task_record::next() {
    lock_guard guard(lock);
    const bool starting = (flags & run_flag_start) != 0;
    const bool ending = (flags & run_flag_end) != 0;
    if (flags == 0) {
        return record();
    }
    record rec(id, flags, index);
    if (starting) {
        clear_flags(run_flag_start);
    }
    ++index;
    if (ending) {
        id = 0;
        flags = 0;
        index = 0;
    }
    return rec;
}

task_record task_record::operator=(task_record& other) {
    lock_guard guard(lock);
    lock_guard oguard(other.lock);
    id = other.id;
    flags = other.flags;
    index = other.index;
    return task_record(id, flags, index);
}

void task_record::reset() {
    lock_guard guard(lock);
    id = 0;
    flags = 0;
    index = 0;
}

state::state() : active_count(0) {
    for (size_t t = 0; t < num_run_task_types; ++t) {
        mode[t] = task_mode::off;
        count[t] = 0;
        duration[t] = timer_forever;
        period[t] = timer_disabled;
    }
}

void state::start_count(
    const task_type type, const size_t count_, const hw::seconds period_) {
    const size_t t = type_index(type);
    lock_guard guard(lock);
    if (mode[t] == task_mode::off) {
        active_count++;
    }
    mode[t] = task_mode::count;
    count[t] = count_;
    duration[t] = timer_disabled;
    period[t] = period_;
}

void state::start_duration(
    const task_type type, const hw::seconds duration_, const hw::seconds period_) {
    const size_t t = type_index(type);
    lock_guard guard(lock);
    if (mode[t] == task_mode::off) {
        active_count++;
    }
    mode[t] = task_mode::duration;
    count[t] = 0;
    duration[t] = duration_;
    period[t] = period_;
}

void state::end(const task_type type) {
    const size_t t = type_index(type);
    lock_guard guard(lock);
    if (mode[t] != task_mode::off) {
        --active_count;
    }
    mode[t] = task_mode::off;
    count[t] = 0;
    duration[t] = timer_forever;
    period[t] = timer_disabled;
}

bool state::active(const task_type type) {
    const size_t t = type_index(type);
    lock_guard guard(lock);
    return mode[t] != task_mode::off;
}

void state::set(
    const task_type type, task_mode& mode_, const size_t count_,
    const hw::seconds duration_, const hw::seconds period_) {
    const size_t t = type_index(type);
    lock_guard guard(lock);
    if (mode[t] == task_mode::off && mode_ != task_mode::off) {
        active_count++;
    }
    mode[t] = mode_;
    count[t] = count_;
    duration[t] = duration_;
    period[t] = period_;
}

void state::get(
    const task_type type, task_mode& mode_, size_t& count_,
    hw::seconds& duration_, hw::seconds& period_) {
    const size_t t = type_index(type);
    lock_guard guard(lock);
    mode_ = mode[t];
    count_ = count[t];
    duration_ = duration[t];
    period_ = period[t];
}

task::task(const char* name_, const task_type type_)
    : name(name_), type(type_), mode(task_mode::off), count(0), duration(0),
      period(0), wait_period(0), task_start(false), task_end(false),
      worker_running(false), worker_active(false), worker_paused(false),
      watch_waiter(lock), work_waiter(lock), future(promise.get_future()),
      timer_event(false) {
}

task::~task() {
    destroy();
}

void task::create(size_t priority, size_t stack_size) {
    lock_guard guard(lock);
    if (thread.joinable()) {
        throw std::runtime_error("run: create: " + name + ": already running");
    }
    pixie::thread::attributes attr;
    attr.set_name("acq." + name);
    attr.set_scheduler_policy(pixie::thread::attributes::sched_roundrobin);
    attr.set_rtems_priority(priority);
    attr.set_stack_size(stack_size);
    task_start = false;
    task_end = false;
    worker_running = true;
    worker_active = false;
    worker_paused = false;
    event_timer.handler = [&self = *this]() {
        self.timer_event_trigger();
    };
    thread = pixie::thread::thread(attr, &task::main_loop, this);
}

void task::destroy() {
    {
        lock_guard guard(lock);
        if (!worker_running) {
            return;
        }
        worker_running = false;
        event_timer.stop();
        run_time.end();
        work_waiter.notify();
    }
    thread.join();
    if (future.valid()) {
        future.wait();
        int e = future.get();
        if (e != 0) {
            xia_log(log::error) << "run: worker: destroy: " << name
                                << " error: " << e;
        }
    }
}

void task::start_count(
    const size_t count_, const hw::seconds period_) {
    lock_guard guard(lock);
    start_check(period_);
    mode = task_mode::count;
    count = count_;
    duration = timer_disabled;
    counter = 0;
    period = period_;
    run_time.restart();
    task_start = true;
    if (events) {
        events(event::start, *this);
    }
    auto event_period = hw::seconds_to_usecs(period);
    if (period != timer_disabled && event_period != 0) {
        event_timer.start(event_period);
    }
    work_waiter.notify();
}

void task::start_duration(
    const hw::seconds duration_, const hw::seconds period_) {
    lock_guard guard(lock);
    start_check(period_);
    if (duration_ < 0) {
        throw pixie::error::error(
            error::code::controller_initialize_failure,
            "run: task duration is negative: " + name);
    }
    mode = task_mode::duration;
    duration = duration_;
    period = period_;
    if (duration == timer_forever) {
        count = 0;
    } else {
        count =
            std::max<size_t>(1, hw::seconds_to_count_seconds(duration, period));
    }
    counter = 0;
    run_time.restart();
    size_t event_period = 0;
    if (period != timer_disabled) {
        event_period = hw::seconds_to_usecs(period);
    } else if (duration != timer_forever) {
        event_period = hw::seconds_to_usecs(duration);
    }
    task_start = true;
    if (events) {
        events(event::start, *this);
    }
    if (event_period != 0) {
        event_timer.start(event_period);
    }
    work_waiter.notify();
}

bool task::end(size_t period_ms) {
    lock_guard guard(lock);
    if (running() && active()) {
        task_end = true;
        if (!active_task()) {
            work_waiter.notify();
        }
        if (period_ms != 0) {
            auto timed_out = watch_waiter.wait(period_ms);
            return timed_out;
        }
    }
    return false;
}

void task::state(
    task_mode& mode_, size_t& count_, hw::seconds& duration_,
    hw::seconds& period_) {
    lock_guard guard(lock);
    mode_ = mode;
    count_ = count;
    duration_ = duration;
    period_ = period;
}

bool task::wait(size_t period_ms) {
    lock_guard guard(lock);
    if (running() && active()) {
        if (!active_task()) {
            work_waiter.notify();
        }
        return watch_waiter.wait(period_ms);
    }
    return false;
}

void task::set_wait_period(const size_t wait_period_) {
    lock_guard guard(lock);
    if (active()) {
        throw pixie::error::error(
            error::code::controller_initialize_failure,
            "run: set-poll-wait: " + name + ": task active");
    }
    wait_period = wait_period_;
}

void task::start_check(const hw::seconds period_) {
    if (!body) {
        throw pixie::error::error(
            error::code::controller_initialize_failure,
            "run: no body: " + name);
    }
    if (!running()) {
        throw pixie::error::error(
            error::code::controller_initialize_failure,
            "run: worker not running: " + name);
    }
    if (active()) {
        throw pixie::error::error(
            error::code::controller_run_active,
            "run: task active: " + name);
    }
    if (period_ < 0) {
        throw pixie::error::error(
            error::code::controller_initialize_failure,
            "run: task period is negative: " + name);
    }
}

void task::end_task() {
    if (events) {
        events(event::end, *this);
    }
    run_time.stop();
    event_timer.stop();
    timer_event = false;
    task_start = false;
    task_end = false;
    mode = task_mode::off;
    count = 0;
    period = timer_disabled;
    duration = timer_disabled;
    counter = 0;
}

void task::main_loop() {
    try {
        lock_guard guard(lock);
        while (running()) {
            work_waiter.uwait(worker_paused ? 0 : wait_period);
            if (!running()) {
                break;
            }
            if (active()) {
                const event evt =
                    timer_event.exchange(false) ? event::timer :
                    task_start ? event::start : event::wake;
                task_start = false;
                worker_active = true;
                signal sig = signal::cont;
                {
                    unlock_guard uguard(lock);
                    try {
                        sig = body(evt);
                    } catch (...) {
                        throw;
                    }
                }
                worker_active = false;
                if (!running()) {
                    break;
                }
                bool notify_watcher = false;
                switch (sig) {
                    case signal::cont:
                        break;
                    case signal::notify:
                        notify_watcher = true;
                        break;
                    case signal::pause:
                        worker_paused = true;
                        event_timer.stop();
                        break;
                    case signal::end:
                        task_end = true;
                        break;
                    default:
                        break;
                }
                if (task_end) {
                    worker_active = true;
                    {
                        unlock_guard uguard(lock);
                        try {
                            body(event::end);
                        } catch (...) {
                            throw;
                        }
                    }
                    end_task();
                    worker_active = false;
                    notify_watcher = true;
                }
                if (notify_watcher) {
                    watch_waiter.notify();
                }
            }
        }
        promise.set_value(0);
    } catch (std::exception& e) {
        xia_log(log::error) << "acq: run: worker: " + name +
            ": " + e.what();
        promise.set_value(1);
    } catch (...) {
        xia_log(log::error) << "acq: run: worker: " + name +
            ": unhandled exception";
        promise.set_value(1);
    }
    lock_guard guard(lock);
    worker_paused = false;
    worker_active = false;
    worker_running = false;
    end_task();
    watch_waiter.notify();
}

void task::timer_event_trigger() {
    timer_event = true;
    work_waiter.notify();
}

task_type get_task_type(const std::string& label) {
    if (label == "none") {
        return task_type::none;
    } else if (label == "adc_traces") {
        return task_type::adc_traces;
    } else if (label == "histograms") {
        return task_type::histograms;
    } else if (label == "list_mode") {
        return task_type::list_mode;
    } else if (label == "service") {
        return task_type::service;
    }
    throw std::runtime_error("acq: run: invalid task type: " + label);
}

task_mode get_task_mode(const std::string& label) {
    if (label == "off") {
        return task_mode::off;
    } else if (label == "count") {
        return task_mode::count;
    } else if (label == "duration") {
        return task_mode::duration;
    }
    throw std::runtime_error("acq: run: invalid task mode: " + label);
}

std::string task_label(task_type tsk) {
    switch (tsk) {
        case task_type::none:
            return "none";
        case task_type::adc_traces:
            return "adc_traces";
        case task_type::histograms:
            return "histograms";
        case task_type::list_mode:
            return "list_mode";
        case task_type::service:
            return "service";
        default:
            break;
    }
    return "invalid";
}

std::string task_mode_label(task_mode mode) {
    switch (mode) {
        case task_mode::off:
            return "off";
        case task_mode::count:
            return "count";
        case task_mode::duration:
            return "duration";
        default:
            break;
    }
    return "invalid";
}
}  // namespace run
}  // namespace pixie
}  // namespace xia
