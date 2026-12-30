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

/** @file controller.hpp
 * @brief Defines the functions and data structures to work with
 *        the acquisition controller.
 */

#ifndef PIXIE_ACQ_CONTROLLER_H
#define PIXIE_ACQ_CONTROLLER_H

#include <atomic>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include <pixie/eeprom.hpp>
#include <pixie/error.hpp>
#include <pixie/log.hpp>
#include <pixie/mib.hpp>
#include <pixie/param.hpp>
#include <pixie/utils/string.hpp>

#include <pixie/acq/adc.hpp>
#include <pixie/acq/channel.hpp>
#include <pixie/acq/listmode.hpp>
#include <pixie/acq/mca.hpp>
#include <pixie/acq/stats.hpp>
#include <pixie/acq/task.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace controller {
/* Forward decl */
class controller;

/**
 * @brief Defines an error structure for acquisition specific errors.
 */
struct error : public pixie::error::error {
    using code = pixie::error::code;
    explicit error(
        const controller& ctrl, const code type,
        const std::ostringstream& what);
    explicit error(
        const int grp, const int num, const code type,
        const std::ostringstream& what);
    explicit error(
        const controller& ctrl, const code type, const std::string& what);
    explicit error(
        const int grp, const int num, const code type, const std::string& what);
    explicit error(
        const controller& ctrl, const code type, const char* what);
    explicit error(
        const int grp, const int num, const code type, const char* what);
    virtual void output(std::ostream& out);

private:
    std::string make_what(const int group, const int num, const char* what);
};

static constexpr int invalid_id = -1;
/**
 * Defines ID structure for controllers
 */
struct id_type {
    using value_type = int;
    value_type group;
    value_type number;

    id_type();
    id_type(value_type group_, value_type number_);
    id_type(const controller& ctrl);
    void set(value_type group_, value_type number_);
    void clear();
    bool valid() { return group >= 0 && number >= 0; }
    value_type first() { return group; }
    value_type second() { return number; }
    bool operator==(const id_type& other) const;
    bool operator==(const controller& ctrl) const;
};

/**
 * @brief Defines a Pixie Acquisition Controller
 *
 * An acquisition controller object is designed to live as a single
 * instance or in a container of controllers. There are limitations on
 * the type of things you can do with an acquisition controller
 * object.
 *
 * The controller's group and number are system level values that must
 * be unique. The device identifier or device id is local to an
 * instance of the controller and is not part of the controllers
 * addressing. The device id can be used locally to manage instances.
 */
class controller {
    /*
     * Controller lock
     */
    using lock_type = std::recursive_mutex;
    using lock_guard = std::lock_guard<lock_type>;

    /*
     * A datastore for persistent controller wide data. This is for
     * internal values. Use wisely.
     *
     * The key is a dot delimited path. Please ask before adding a new
     * path. For example 'fixture.channel.3.adc_swap_disabled'.
     */
    using data_store = std::map<std::string, std::string>;

    /*
     * Construct the MIB once we know the slot. Use a vector to hold them.
     */
    using mib_size_t_nodes = std::vector<mib::read_write<std::atomic_size_t>>;
    using mib_double_nodes = std::vector<mib::read_write<std::atomic<double>>>;

public:
    /**
     * Reader forever timeout value.
     */
    static constexpr size_t forever = 0;

    /**
     * @brief Provides a guard to prevent concurrent controller access.
     */
    class guard {
        lock_type& lock_;
        lock_guard guard_;

    public:
        guard(controller& ctl);
        ~guard() = default;
        void lock();
        void unlock();
    };

    /**
     * Logical controller group. This is defined by the
     * fixture and platform backend
     */
    int group;

    /**
     * Logical controller mapping. This is defined by the
     * fixture and platform backend
     */
    int number;

    /**
     * The device id for systems with multiple acquisition
     * controllers. The value is defined by the fixture and platform
     * backend and may map to physical or logical instances.
     */
    int device_id;

    /**
     * Number of channels
     */
    size_t num_channels;

    /**
     * Maximum number of channels
     */
    size_t max_channels;

    /**
     * Maximum length of histograms
     */
    size_t max_histogram_length;

    /**
     * Maximum length of traces
     */
    size_t max_adc_trace_length;

    /**
     * EEPROM
     */
    eeprom::eeprom eeprom;
    int eeprom_format;

    /**
     * Make the acquisition fixtures. This handler is set when a
     * controller is created.
     */
    fixture::make_assembly make_fixtures;

    /**
     * Acquisition fixtures. There is one fixtures per controller and
     * it contains the subassemblies. It is created when opening the
     * controller by calling the make_fixtures handler
     */
    fixture::assembly_ptr fixtures;

    /*
     * Controller parameters and variables
     */
    param::parameter_set params;

    /*
     * Channel parameters, a set per channel.
     */
    channel::channels channels;

    /*
     * MIB base name
     */
    std::string mib_base;

    /*
     * List Mode run pool, active handle, event buffers and queue.
     */
    list_mode::events_pool list_mode_pool;
    list_mode::events_queue list_mode_events;
    list_mode::statistics list_mode_stats;

    /*
     * Pool of ADC trace buffers
     */
    adc::trace_pool adc_trace_pool;
    adc::trace_queue adc_traces;

    /*
     * Pool of MCA bins buffers
     */
    mca::bins_pool mca_bins_pool;
    mca::bins_queue mca_bins;
    mca::pool_stats mca_pool_stats;

    /*
     * Pool of Run Statistics buffers
     */
    stats::pool run_stats_pool;
    stats::queue run_stats;

    /**
     * Controllers are created by the platform.
     */
    controller(
        size_t group, size_t number, size_t device_id,
        fixture::make_assembly& make_fixtures);
    controller(size_t group, size_t number, size_t device_id);
    virtual ~controller();

    /* No copying or moving */
    controller(const controller& ) = delete;
    controller(controller&& ) = delete;
    controller& operator=(controller& ) = delete;
    controller& operator=(controller&& ) = delete;

    /**
     * The controller id as a string.
     */
    std::string id();

    /**
     * Is the controller present?
     */
    bool present() const;

    /**
     * Does the controller have accessable hardware?
     */
    bool hardware_accessible() const;

    /**
     * Is the controller open?
     */
    bool opened() const;

    /**
     * Is the controller online?
     */
    bool online() const;

    /**
     * Open acquisition controller.
     */
    virtual void open();

    /**
     * Close the controller and release all resources.
     */
    virtual void close();

    /**
     * Set the Id
     */
    virtual void set_id(const int group, const int number);

    /**
     * Force online.
     */
    void force_online();

    /**
     * Force offline.
     */
    void force_offline();

    /**
     * Range check the channel number.
     */
    template<typename T>
    void check_channel_num(T number);

    /**
     * Boot the controller.
     */
    virtual void boot();

    /**
     * Create and destroy the buffer pools.
     */
    virtual void create_pools();
    virtual void destroy_pools();
    virtual void create_list_mode_pool();
    virtual void destroy_list_mode_pool();
    virtual void create_adc_pool();
    virtual void destroy_adc_pool();
    virtual void create_mca_bins_pool();
    virtual void destroy_mca_bins_pool();
    virtual void create_stats_pool();
    virtual void destroy_stats_pool();

    /**
     * Range checking operator to index channels based on various
     * index types.
     */
    template<typename T>
    channel::channel& operator[](T number) {
        size_t number_ = static_cast<size_t>(number);
        channel_check(number_);
        return channels[number_];
    }

    /**
     * Do these controller have the same group and number?
     */
    bool operator==(const controller& other);
    bool operator!=(const controller& other);

    /*
     * Read a controller parameter or variable.
     *
     * `io` true reads the value from the fixture, false returns the
     * controller's copy.
     */
    template<typename T> T read_par(const std::string& par, size_t offset = 0);
    template<typename T> T read_par(const char* par, size_t offset = 0);
    template<typename T> T read_par(const param::id_type& par, size_t offset = 0);
    template<typename T> T read_var(const std::string& var, size_t offset = 0);
    template<typename T> T read_var(const char* var, size_t offset = 0);
    template<typename T> T read_var(const param::id_type& var, size_t offset = 0);
    template<typename T> void write_par(
        T val, const std::string& par, size_t offset = 0);
    template<typename T> void write_par(
        T val, const param::id_type& par, size_t offset = 0);
    template<typename T> void write_var(
        T val, const std::string& var, size_t offset = 0);
    template<typename T> void write_var(
        T val, const param::id_type& var, size_t offset = 0);

    /**
     * Validate parameters.
     */
    void validate_pars();

    /**
     * Initialise channel params
     */
    void channel_params_init();

    /**
     * Synchronize dirty variables with the hardware and then sync the
     * hardware state.
     */
    void sync_vars(const hw::sync_mode sync_mode = hw::sync_mode::to_hw);

    /**
     * Sync the hardware after the variables have been sync'ed with
     * @ref sync_var and the mode sync mode is @ref
     * param::sync_mode::to_hw.
     */
    void sync_hw(
        const bool program_fippi = true, const bool program_dacs = true);

    /*
     * Run task management and status. Wait locks the controller when
     * managing tasks.
     */
    void run_start_count(
        const run::task_type task, const channel::range& range,
        const size_t count, const hw::seconds period = hw::forever);
    void run_start_duration(
        const run::task_type task, const channel::range& range,
        const hw::seconds duration = hw::forever,
        const hw::seconds period = hw::forever);
    bool run_active(const run::task_type task);
    bool run_active();
    bool run_active_local();
    bool run_wait(const run::task_type task, size_t msecs);
    void run_end(const run::task_type task);
    void run_end();
    void run_end_local();

    /*
     * Get the state of a task
     */
    void run_state(
        const run::task_type task, run::task_mode& mode, channel::range& range,
        size_t& count, hw::seconds& duration, hw::seconds& period);
    void run_state_channels(
        const run::task_type task, channel::range& range);

    /*
     * Set or clear a run task event handler
     */
    void run_set_event_handler(
        const run::task_type task, run::task::event_handler handler);
    void run_clear_event_handler(const run::task_type task);

    /*
     * Run the list mode processing task.
     */
    void run_list_mode(
        const std::string& iface, const hw::seconds duration = hw::forever);
    void end_list_mode();

    /*
     * List mode controls
     */
    std::string get_list_mode_iface();
    void clear_list_mode_iface();
    bool check_list_mode_iface(const std::string& ifaces);
    void get_list_mode_ifaces(util::string::strings& ifaces);
    std::string get_list_mode_format();

    /*
     * Get traces
     */
    void get_traces(bool wait = true);
    void get_traces(const channel::range& range, bool wait = true);

    /*
     * Run traces, it requires a period
     */
    void run_traces(const size_t count, const hw::seconds period);
    void run_traces(const hw::seconds duration, const hw::seconds period);
    void run_traces(
        const channel::range& range, const size_t count,
        const hw::seconds period);
    void run_traces(
        const channel::range& range, const hw::seconds duration,
        const hw::seconds period);
    void run_traces_update(const channel::range& range);
    void end_traces();

    /*
     * Read the acquisition's trace data. Calls without a timeout
     * are non-blocking and calls with a timeout are blocking.
     *
     * Timeouts are in milli-seconds.
     */
    size_t read_trace(hw::adc_trace& trace, run::record& record);
    size_t read_trace(
      hw::trace_data_ptr trace, const size_t size, run::record& record,
        int& channel, int& bits, int& msp, int& cps);
    size_t read_trace(
        hw::adc_trace& values, run::record& record, size_t timeout);
    size_t read_trace(
        hw::trace_data_ptr values, const size_t size, run::record& record,
        int& channel, int& bits, int& msp, int& cps, size_t timeout);

    /*
     * Run the histogram processing task. If the period is forever no
     * histograms are queued with the controller.
     */
    void run_histograms(
        const bool clear, const size_t count, const hw::seconds period);
    void run_histograms(
        const bool clear, const hw::seconds duration, const hw::seconds period);
    void run_histograms(
        const channel::range& range, const bool clear,
        const size_t count, const hw::seconds period);
    void run_histograms(
        const channel::range& range, const bool clear, const hw::seconds duration,
        const hw::seconds period);
    void run_histograms_update(const channel::range& range, const bool clear);
    void end_histograms();
    void clear_histograms_stats();

    /*
     * Read the acquisition's list mode data. Calls without a timeout
     * are non-blocking and calls with a timeout are blocking.
     *
     * Timeouts are in milliseconds.
     */
    size_t read_list_mode(hw::list_mode_events& events);
    size_t read_list_mode(
        hw::list_mode_event_data_ptr values, const size_t size);
    size_t read_list_mode(hw::list_mode_events& words, size_t timeout);
    size_t read_list_mode(
        hw::list_mode_event_data_ptr values, const size_t size, size_t timeout);

    /*
     * Queue controls
     */
    void flush_queues();
    void flush_adc_traces_queue();
    void flush_histograms_queue();
    void flush_list_mode_queue();
    void flush_run_stats_queue();

    /**
     * Read auto tau values
     */
    void read_autotau(hw::doubles& taus);

    /*
     * Output the controller details.
     */
    void output(std::ostream& out) const;

    /*
     * Checks, throws errors.
     */
    void online_check() const;
    void channel_check(const size_t channel) const;
    void run_check();

    /*
     * Persistent data access
     */
    bool persistent_has(const std::string& key) const;
    void persistent_set(const std::string& key, const std::string& value);
    const std::string& persistent_get(const std::string& key) const;

    /*
     * Get a full channel range for this controller
     */
    void channel_full_range(channel::range& range);

    /*
     * A label to use for logging.
     */
    const std::string label() const;

    /*
     * Set the MIB base.
     */
    void set_mib_base();

    /*
     * Lock, for use by connector type fixtures
     */
    void lock() { lock_.lock(); }
    void unlock() { lock_.unlock(); }

protected:
    /*
     * Initialise and erase the parameters.
     */
    virtual void erase_parameters();
    virtual void init_parameters();

    /*
     * Initialise and erase the values.
     */
    virtual void erase_values();
    virtual void init_values();

    /*
     * Initialise and erase the channels.
     */
    virtual void erase_channels();
    virtual void init_channels();

    /*
     * MIB control
     */
    virtual void mib_enable();
    virtual void mib_disable();

    /*
     * Controller lock
     */
    lock_type lock_;

    /*
     * List mode lock
     */
    lock_type lock_lm;

    /*
     * Opened in the crate.
     */
    std::atomic_bool opened_;

    /*
     * Online and ready to use.
     */
    std::atomic_bool online_;

    /*
     * Forced offline by the user.
     */
    std::atomic_bool forced_offline_;

    /*
     * Have hardware?
     */
    bool have_hardware;

    /*
     * Vars loaded?
     */
    bool vars_loaded;

    /*
     * List nmode data
     */
    std::string list_mode_iface;

    /*
     * A datastore for persistent acquisition wide data. The boot process
     * erases channels and this store provides a way for channels,
     * fixtures or anything else to hold data that needs to survive a
     * boot.
     */
    data_store persistent;

    /*
     * MIB
     */
    mib_size_t_nodes mibs_size_t_rw;
    mib_double_nodes mibs_double_rw;
    mib::node list_mode_pool_level;
    mib::node adc_trace_pool_level;
    mib::node adc_trace_queue_level;
    mib::node mca_bins_pool_level;
    mib::node mca_bins_queue_level;
    mib::node run_stats_pool_level;
    mib::node run_stats_queue_level;
};

/**
 * @brief Controller sharing
 */
using controller_ptr = std::shared_ptr<controller>;

/**
 * @brief Defines a range as a list of controllers for an operation.
 */
using range = std::vector<size_t>;

/**
 * @brief Defines a vector of pairs as a list of controllers (group/number)
 */
using id_types = std::vector<id_type>;

/**
 * @brief Controller checks
 */
enum struct check {
    present,
    open,
    online,
    none
};

/**
 * Controller lock guard
 */
struct controller_lock_guard {
    controller& ctrl;
    controller_lock_guard(controller& ctrl_) : ctrl(ctrl_) {
        ctrl.lock();
    }
    ~controller_lock_guard() {
        ctrl.unlock();
    }
};

template<typename T> T controller::read_par(
    const std::string& par, size_t offset) {
    return read_par<T>(params.find_par(par), offset);
}

template<typename T> T controller::read_par(
    const char* par, size_t offset) {
    return read_par<T>(params.find_par(par), offset);
}

template<typename T> T controller::read_par(
    const param::id_type& par, size_t offset) {
    return params.par(par).get<T>(offset);
}

template<typename T> T controller::read_var(
    const std::string& var, size_t offset) {
    return read_var<T>(params.find_var(var), offset);
}

template<typename T> T controller::read_var(
    const char* var, size_t offset) {
    return read_var<T>(params.find_var(var), offset);
}

template<typename T> T controller::read_var(
    const param::id_type& var, size_t offset) {
    return params.var(var).get<T>(offset);
}

template<typename T> void controller::write_par(
    T val, const std::string& par, size_t offset) {
    write_par<T>(val, params.find_par(par), offset);
}

template<typename T> void controller::write_par(
    T val, const param::id_type& par, size_t offset) {
    params.par(par).set<T>(val, offset);
}

template<typename T> void controller::write_var(
    T val, const std::string& var, size_t offset) {
     write_var<T>(val, params.find_var(var), offset);
}

template<typename T> void controller::write_var(
    T val, const param::id_type& var, size_t offset) {
    params.var(var).set<T>(val, offset);
}

/**
 * @brief Check the controller against one of the checks.
 */
void check_controller(const controller& controller_, check check_);

/**
 * @brief Controller state.
 */
struct controller_state {
    const bool present;
    const bool open;
    const bool online;

    const size_t num_channels;

    const int group;
    const int number;

    /**
     * @brief Capture the controller state
     */
    controller_state(const controller& ctl);

    /**
     * @brief Report the state
     */
    void output(std::ostream& out) const;
};

/**
 * @brief Controller state container
 */
using controller_states = std::vector<controller_state>;

/**
 * Make a label from the acquisition
 */
std::string label(
    const controller& ctl, const char* label = "controller");
std::string label(const controller& ctl, const std::string& label);

/**
 * A container of controllers.
 */
using controllers = std::vector<controller_ptr>;

/**
 * Make a controller given group, number or device id.
 */
controller_ptr make(
    int group, int number, int device_id,
    fixture::make_assembly make_asm = fixture::make_assembly());
controller_ptr make(
    int number, int device_id,
    fixture::make_assembly make_asm = fixture::make_assembly());
controller_ptr make(
    int device_id,
    fixture::make_assembly make_asm = fixture::make_assembly());
controller_ptr  make(fixture::make_assembly make_asm = fixture::make_assembly());

/**
 * Attach a controller.
 */
void attach(controller_ptr ctrl);

/**
 * Detach a controller.
 */
void detach(controller_ptr ctrl);

/**
 * Clear all attached controllers.
 */
void clear();

/**
 * Get the number of controllers number
 */
size_t num_controllers();

/**
 * Get a controller given an id object
 */
controller_ptr get(id_type id);

/**
 * Get a controller given a group and number
 */
controller_ptr get(int group, int number);

/**
 * Get a controller given a number
 */
controller_ptr get(int number = -1);

template<typename T> controller_ptr get(T number) {
    return get(static_cast<int>(number));
}

/**
 * Get a controller given a device id
 */
controller_ptr get_device(int device_id);

/**
 * Get all controller numbers
 */
range get_full_range();

/**
 * Get all controller ids
 */
id_types get_full_id_range();

/**
 * For each controller call the function. Holds the lock.
 */
using for_each_func = std::function<void(controller_ptr)>;
void for_each(for_each_func f);
void for_each(const id_types& ids, for_each_func f);
}  // namespace controller
}  // namespace acq
}  // namespace pixie
}  // namespace xia

/**
 * @brief Output stream operator for acquisitions
 */
std::ostream& operator<<(
    std::ostream& out,
    const xia::pixie::acq::controller::controller& controller);

#endif  // PIXIE_ACQ_CONTROLLER_H
