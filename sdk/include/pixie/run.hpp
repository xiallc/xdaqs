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
 * @brief Implements functions and data structures related to the
 * Run tasks management.
 */

#ifndef PIXIE_RUN_H
#define PIXIE_RUN_H

#include <atomic>
#include <future>
#include <mutex>

#include <pixie/hw.hpp>
#include <pixie/sync.hpp>
#include <pixie/thread.hpp>
#include <pixie/timer.hpp>
#include <pixie/unlock.hpp>
#include <pixie/utils/time.hpp>

namespace xia {
namespace pixie {
namespace run {
enum task_type {
    none,
    adc_traces,
    histograms,
    list_mode,
    service,
};

enum struct task_mode {
    off,        /* Run is off and waitng to be notified */
    count,      /* Running a counter number of times */
    duration    /* Running for a period of time or forever */
};

enum struct event {
    start,
    end,
    wake,
    timer
};

enum struct signal {
    cont,
    notify,
    pause,
    end
};

using id_type = uint32_t;

/*
 * Run pipeline flags
 */
using flags_type = uint32_t;
static constexpr flags_type run_flag_active = 1U << 0;
static constexpr flags_type run_flag_start = 1U << 1;
static constexpr flags_type run_flag_end = 1U << 2;

/*
 * Task record serves records for a task. This class is concurrent.
 */
struct record;
struct task_record {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;

    lock_type lock;
    id_type id;
    flags_type flags;
    size_t index;
    task_record();
    task_record(
        const id_type id_, const flags_type flags_, const size_t index_);
    task_record(task_record& other);
    void start(const id_type id = 0);
    void end();
    record next();
    task_record operator=(task_record& other);
    void reset();

private:
    void set_flags(const flags_type mask) { flags |= mask; }
    void clear_flags(const flags_type mask) { flags &= ~mask; }
};

/*
 * A task record captured from a task record server. This class is
 * sequential..
 */
struct record {
    id_type id;
    flags_type flags;
    size_t index;
    inline record();
    inline record(
        const id_type id_, const flags_type flags_, const size_t index_);
    inline record(const record& other);
    inline record(task_record& task_rec);
    inline void reset();
    inline record operator=(const record& other);
};

/*
 * Specialized defaults for starting
 */
static constexpr auto timer_forever = hw::forever;
static constexpr auto timer_disabled = hw::forever;

struct state {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;

    static constexpr size_t num_run_task_types = 3;

    lock_type lock;

    std::atomic_int active_count;
    task_mode mode[num_run_task_types];
    size_t count[num_run_task_types];
    hw::seconds duration[num_run_task_types];
    hw::seconds period[num_run_task_types];

    state();

    void start_count(
        const task_type type, const size_t count,
        const hw::seconds period = timer_disabled);
    void start_duration(
        const task_type type,
        const hw::seconds duration = timer_forever,
        const hw::seconds period = timer_disabled);
    void end(const task_type type);

    bool active() { return active_count.load() != 0; }
    bool active(const task_type type);

    void set(
        const task_type type, task_mode& mode, const size_t count,
        const hw::seconds duration, const hw::seconds period);
    void get(
        const task_type type, task_mode& mode, size_t& count,
        hw::seconds& duration, hw::seconds& period);
};

struct task {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;
    using unlock_guard = thread::unlock_guard<lock_type>;
    using promise_error = std::promise<int>;
    using future_error = std::future<int>;

    /*
     * A task body is passed true if the task run is the result of a
     * timeout and it returns true to continue running.
     */
    using task_body = std::function<signal(event)>;

    /*
     * Get events.
     */
    using event_handler = std::function<void(event,const task&)>;

    const std::string name;
    const task_type type;

    /*
     * Assign the body the worker runs when it wakes.
     */
    task_body body;

    /*
     * Assign the event handler.
     */
    event_handler events;

    /*
     * Set these values, do not directly assign. You can read them as
     * needed.
     */
    std::atomic<task_mode> mode;

    /*
     * Run time of the task
     */
    util::time::timepoint run_time;

    /*
     * Run task record server
     */
    task_record records;

    task(const char* name, const task_type type);
    task(const task& ) = delete;
    task(const task&& ) = delete;
    virtual ~task();

    inline bool active() const;
    inline bool running() const;
    inline bool forever() const;

    inline size_t get_count() const;
    inline hw::seconds get_duration() const;
    inline hw::seconds get_period() const;

    inline size_t get_counter() const;

    virtual void create(size_t priority, size_t stack_size);
    virtual void destroy();

    /*
     * Task control
     *
     * Mode: count
     *  Run the tasks a count number of times. By default (period =
     *  forever) the hardware will generate the events. If there is no
     *  hardware generated events the period (factional seconds) is
     *  the event period.
     *
     * Mode: duration
     *  Run the task for the duration (fractional seconds). If the
     *  duration is forever the run continues until end is called. By
     *  default (period = forever) the hardware will generate the
     *  events. If there is no hardware generated events the period
     *  (factional seconds) is the event period.
     */
    virtual void start_count(
        const size_t count, const hw::seconds period = timer_disabled);
    virtual void start_duration(
        const hw::seconds duration = timer_forever,
        const hw::seconds period = timer_disabled);
    virtual bool end(size_t period_ms);

    /*
     * Get the state of the task
     */
    virtual void state(
        task_mode& mode, size_t& count, hw::seconds& duration,
        hw::seconds& period);

    /*
     * Wait with a timeout, returns `true` if a timeout.
     */
    virtual bool wait(size_t period_ms);

    /*
     * Wake if not active, could be paused
     */
    inline void wake();

    /*
     * The task body is active
     */
    inline bool active_task() const;

    /*
     * Next task to do or finished?
     */
    inline void next();

    /*
     * Is the task off or ending?
     */
    inline bool ending() const;

    /*
     * Set the wait period in microseconds
     */
    void set_wait_period(const size_t wait_period);

protected:
    /*
     * Worker variables
     */
    lock_type lock;

    size_t count;
    size_t counter;

    hw::seconds duration;

    hw::seconds period;

    size_t wait_period;  /* usec */

    std::atomic_bool task_start;
    std::atomic_bool task_end;

    std::atomic_bool worker_running;
    std::atomic_bool worker_active;
    std::atomic_bool worker_paused;
    pixie::sync::variable watch_waiter;
    pixie::sync::variable work_waiter;

    promise_error promise;
    future_error future;
    pixie::thread::thread thread;

    std::atomic_bool timer_event;
    pixie::timer::periodic event_timer;

    void start_check(const hw::seconds period);

    /*
     * End an active task
     */
    void end_task();

    /*
     * Worker's main loop
     */
    virtual void main_loop();

    /*
     * Event timer handler
     */
    void timer_event_trigger();

    task& operator=(const task& ) = delete;
    task& operator=(const task&& ) = delete;
};

record::record() : id(0), flags(0), index(0) {
}

record::record(const id_type id_, const flags_type flags_, const size_t index_)
    : id(id_), flags(flags_), index(index_) {
}

record::record(const record& other)
    : id(other.id), flags(other.flags), index(other.index) {
}

record::record(task_record& task_rec) {
    task_record rec = task_rec;
    id = rec.id;
    flags = rec.flags;
    index = rec.index;
}

void record::reset() {
    id = 0;
    flags = 0;
    index = 0;
}

record record::operator=(const record& other) {
    id = other.id;
    flags = other.flags;
    index = other.index;
    return *this;
}

bool task::active() const {
    return mode.load() != task_mode::off;
}

bool task::running() const {
    return worker_running.load();
}

bool task::forever() const {
    return mode.load() == task_mode::duration && duration == timer_forever;
}

size_t task::get_count() const {
    return count;
}

hw::seconds task::get_period() const {
    return period;
}

hw::seconds task::get_duration() const {
    return duration;
}

size_t task::get_counter() const {
    return counter;
}

void task::wake() {
    lock_guard guard(lock);
    bool was_paused = worker_paused.exchange(false);
    if (running() && was_paused) {
        if (period != timer_disabled) {
            event_timer.restart();
        }
        work_waiter.notify();
    }
}

bool task::active_task() const {
    return worker_active;
}

void task::next() {
    if (count > 0) {
        ++counter;
        if (counter >= count) {
            task_end = true;
        }
    }
}

bool task::ending() const {
    return mode.load() == task_mode::off || task_end.load();
}

task_type get_task_type(const std::string& label);
task_mode get_task_mode(const std::string& label);

std::string task_label(task_type tsk);
std::string task_mode_label(task_mode mode);
}  // namespace run
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_RUN_H
