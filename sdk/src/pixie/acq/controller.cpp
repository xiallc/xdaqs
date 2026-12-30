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

/** @file controller.cpp
 */

#include <cstdio>
#include <cstring>
#include <iomanip>
#include <regex>

#include <pixie/acq/controller.hpp>
#include <pixie/commands.hpp>
#include <pixie/log.hpp>
#include <pixie/system.hpp>
#include <pixie/utils/io.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace controller {

using ctrls_lock_type = std::mutex;
using ctrls_lock_guard = std::lock_guard<ctrls_lock_type>;

static ctrls_lock_type ctrls_lock;
static controllers ctrls;
static mib::node num_ctrls;
static mib::node ctrls_map;

static std::string label(
    const int grp, const int num, const char* label_ = "controller") {
    const char* delimiter = "";
    const char* end_colon = "";
    std::ostringstream oss;
    oss << label_ << ": ";
    if (grp >= 0) {
        oss << grp;
        delimiter = ".";
        end_colon = ": ";
    }
    if (num >= 0) {
        oss << delimiter << num;
        end_colon = ": ";
    }
    oss << end_colon;
    return oss.str();
}

static void ctrl_number_unprotected() {
    if (num_ctrls.valid()) {
        num_ctrls.unlock_writes();
        num_ctrls = ctrls.size();
        num_ctrls.lock_writes();
    }
}

static void ctrl_map_unprotected() {
    std::string ctrl_map;
    for (auto ctrl_ : ctrls) {
        std::ostringstream oss;
        oss << ctrl_->group << '.' << ctrl_->number << '.' << ctrl_->device_id;
        if (!ctrl_map.empty()) {
            ctrl_map += ',';
        }
        ctrl_map += oss.str();
    }
    ctrls_map.unlock_writes();
    ctrls_map = ctrl_map;
    ctrls_map.unlock_writes();
}

static void ctrl_detach(const controller* ctrl) {
    ctrls_lock_guard guard(ctrls_lock);
    for (auto ci = ctrls.begin(); ci != ctrls.end(); ++ci) {
        auto* dctrl = (*ci).get();
        if (dctrl == ctrl) {
            ctrls.erase(ci);
            break;
        }
    }
    ctrl_number_unprotected();
    ctrl_map_unprotected();
}

std::string label(const controller& ctl, const char* label_) {
    return label(ctl.group, ctl.number, label_);
}

std::string label(const controller& ctl, const std::string& label_) {
    return label(ctl.group, ctl.number, label_.c_str());
}

error::error(
    const controller& ctrl, const code type, const std::ostringstream& what)
    : pixie::error::error(
        type, make_what(ctrl.group, ctrl.number, what.str().c_str())) {
}

error::error(
    const int grp, const int num, const code type,
    const std::ostringstream& what)
    : pixie::error::error(type, make_what(grp, num, what.str().c_str())) {}

error::error(
    const controller& ctrl, const code type, const std::string& what)
    : pixie::error::error(
        type, make_what(ctrl.group, ctrl.number, what.c_str())) {}

error::error(
    const int grp, const int num, const code type, const std::string& what)
    : pixie::error::error(type, make_what(grp, num, what.c_str())) {}

error::error(
    const controller& ctrl, const code type, const char* what)
    : pixie::error::error(
        type, make_what(ctrl.group, ctrl.number, what)) {}

error::error(
    const int grp, const int num, const code type, const char* what)
    : pixie::error::error(type, make_what(grp, num, what)) {}

void error::output(std::ostream& out) {
    util::io::ostream_guard flags(out);
    out << std::setfill(' ')
        << "error: code=" << std::setw(2) << result() << ' ' << what();
}

std::string error::make_what(const int grp, const int num, const char* what) {
    std::ostringstream oss;
    oss << label(grp, num) << what;
    return oss.str();
}

id_type::id_type() : group(invalid_id), number(invalid_id) {};

id_type::id_type(value_type group_, value_type number_)
    : group(group_), number(number_) {};

id_type::id_type(const controller& ctrl)
    : group(ctrl.group), number(ctrl.number) {};

void id_type::set(value_type group_, value_type number_) {
    group = group_;
    number = number_;
}

void id_type::clear() {
    group = invalid_id;
    number = invalid_id;
}

bool id_type::operator==(const id_type& other) const {
    return group == other.group && number == other.number;
}

bool id_type::operator==(const controller& ctrl) const {
    return *this == id_type(ctrl);
}

controller::guard::guard(controller& ctl) : lock_(ctl.lock_), guard_(lock_) {}

void controller::guard::lock() {
    lock_.lock();
}

void controller::guard::unlock() {
    lock_.unlock();
}

controller::controller(
    size_t group_, size_t number_, size_t device_id_,
    fixture::make_assembly& make_fixtures_)
    : group(static_cast<int>(group_)), number(static_cast<int>(number_)),
      device_id(static_cast<int>(device_id_)), num_channels(0),
      max_channels(0), eeprom_format(-1), make_fixtures(make_fixtures_),
      opened_(false), online_(false), forced_offline_(false),
      have_hardware(false), vars_loaded(false) {
}

controller::controller(size_t group_, size_t number_, size_t device_id_)
    : group(static_cast<int>(group_)), number(static_cast<int>(number_)),
      device_id(static_cast<int>(device_id_)), num_channels(0),
      max_channels(0), eeprom_format(-1), opened_(false), online_(false),
      forced_offline_(false), have_hardware(false), vars_loaded(false) {
 }

controller::~controller() {
    /*
     * Catch an error here and log.
     */
    try {
        close();
        ctrl_detach(this);
    } catch (pixie::error::error& e) {
        xia_log(log::error) << e;
    } catch (std::exception& e) {
        xia_log(log::error) << "runtime-error: " << e.what();
    } catch (...) {
    }
}

std::string controller::id() {
    return std::to_string(group) + '.' + std::to_string(number);
}

bool controller::present() const {
    return device_id >= 0;
}

bool controller::hardware_accessible() const {
    return have_hardware;
}

bool controller::opened() const {
    return opened_.load();
}

bool controller::online() const {
    return online_.load() && !forced_offline_.load();
}

void controller::open() {
    xia_log(log::info) << "controller: open: device-id=" << device_id;

    lock_guard guard(lock_);

    if (opened()) {
        throw error(
            *this, error::code::controller_already_open,
            "controller already open");
    }

    if (fixtures) {
        throw error(
            *this, error::code::internal_failure,
            "controller has existing fixtures");
    }

    if (!make_fixtures) {
        throw error(
            *this, error::code::internal_failure,
            "controller has no means to make fixtures");
    }

    fixtures = make_fixtures(*this);

    if (!fixtures) {
        throw error(
            *this, error::code::internal_failure,
            "controller make fixtures failure");
    }


    if (present()) {
        eeprom.read();
        eeprom.process();

        if (eeprom.configs.empty()) {
            throw error(
                *this, error::code::controller_info_failure,
                "no EEPROM configuration found");
        }

        num_channels = eeprom.num_channels;
        max_channels = eeprom.max_channels;
        eeprom_format = eeprom.format;

        max_histogram_length = eeprom.configs[0].max_histogram_length;
        for (auto& config : eeprom.configs) {
            if (max_histogram_length != config.max_histogram_length) {
                throw error(
                    *this, error::code::controller_info_failure,
                    "no EEPROM histogram length found");
            }
        }

        max_adc_trace_length = eeprom.configs[0].max_adc_trace_length;
        for (auto& config : eeprom.configs) {
            if (max_adc_trace_length != config.max_adc_trace_length) {
                throw error(
                        *this, error::code::controller_info_failure,
                        "no EEPROM trace length found");
            }
        }

        opened_ = true;
        try {
            erase_parameters();
            erase_values();
            erase_channels();

            fixtures->init_assemblies();
            fixtures->open();

            set_mib_base();

            create_pools();

            /*
             * Read-only, never disabled
             */
            mib::add_ro_int(mib_base + "num-channels", num_channels);
            mib::add_ro_int(mib_base + "max-channels", max_channels);

            mib::add_ro_int(
                mib_base + "hw.cfg.eeprom.revision.major", eeprom.major_revision);
            mib::add_ro_int(
                mib_base + "hw.cfg.eeprom.revision.minor", eeprom.minor_revision);
            mib::add_ro_int(
                mib_base + "hw.cfg.eeprom.format", eeprom.format);
        } catch(...) {
            opened_ = false;
            throw;
        }
    }
}

void controller::close() {
    lock_guard guard(lock_);

    if (opened()) {
        xia_log(log::info) << label()
                           << "close: device-id=" << device_id;

        if (online()) {
            if (run_active_local()) {
                run_end_local();
            }
        }

        force_offline();

        if (fixtures) {
            try {
                fixtures->close();
                fixtures.reset();
            } catch (std::exception& e) {
                xia_log(log::error) << label()
                                    << "close: fixture: close: " << e.what();
            }
        }

        erase_values();
        erase_channels();

        destroy_pools();

        online_ = false;
        forced_offline_ = false;
        opened_ = false;

        mibs_size_t_rw.clear();
        mibs_double_rw.clear();

        mib::remove_if(mib_base + "hw.cfg.eeprom.format");
        mib::remove_if(mib_base + "hw.cfg.eeprom.revision.minor");
        mib::remove_if(mib_base + "hw.cfg.eeprom.revision.major");

        mib::remove_if(mib_base + "max-channels");
        mib::remove_if(mib_base + "num-channels");
    }
}

void controller::set_id(const int group_, const int number_) {
    lock_guard guard(lock_);
    group = group_;
    number = number_;
    xia_log(log::info) << label() << "set id: " << id();
}

void controller::force_online() {
    xia_log(log::info) << label() << "set online";
    lock_guard guard(lock_);
    if (opened() && !online()) {
        try {
            if (online_) {
                if (fixtures) {
                    fixtures->forced_online();
                }
                mib_enable();
                forced_offline_ = false;
            } else {
                xia_log(log::error) << label()
                                    << "force online: controller needs booting";
            }
        } catch (pixie::error::error& e) {
            xia_log(log::error) << label() << "force online: " << e;
        }
    }
}

void controller::force_offline() {
    xia_log(log::info) << label() << "set offline";
    lock_guard guard(lock_);
    if (opened() && !forced_offline_.load()) {
        try {
            if (fixtures) {
                fixtures->forced_offline();
            }
        } catch (pixie::error::error& e) {
            xia_log(log::error) << "force offline: " << e;
        }
        forced_offline_ = true;
        mib_disable();
    }
}

template<typename T>
void controller::check_channel_num(T num) {
    if (num >= num_channels || (std::is_signed<T>::value && num < 0)) {
        throw error(
            *this, error::code::channel_number_invalid,
            "channel number out of range");
    }
}

void controller::boot() {
    if (!opened()) {
        throw error(
            *this, error::code::controller_offline,
            "controller not open");
    }
    if (fixtures) {
        fixtures->boot();
        online_ = true;
        init_parameters();
        init_channels();
        init_values();
        have_hardware = true;
        fixtures->online();
        sync_hw();
        fixtures->adc_init();
        mib_enable();
    }
}

void controller::create_pools() {
    create_list_mode_pool();
    create_adc_pool();
    create_mca_bins_pool();
    create_stats_pool();
}

void controller::destroy_pools() {
    list_mode_events.flush();
    destroy_list_mode_pool();
    adc_traces.flush();
    destroy_adc_pool();
    destroy_mca_bins_pool();
    run_stats.flush();
    destroy_stats_pool();
}

void controller::create_list_mode_pool() {
    if (fixtures) {
        const size_t buf_number =
            system::config::get("acq.ctrl.list_mode.buffers").get<size_t>();
        list_mode_pool.create(buf_number);
        const size_t max_events =
            system::config::get("acq.ctrl.list_mode.max-events").get<size_t>();
        list_mode::events_queue hold;
        while (!list_mode_pool.empty()) {
            auto events = list_mode_pool.request();
            events->data.resize(max_events);
            hold = events;
        }
        if (!mib::contains("net." + mib_base + "pool.list_mode.number")) {
            mib::add_ro_int(
                "net." + mib_base + "pool.list_mode.number", buf_number);
            mib::add_ro_int(
                "net." + mib_base + "pool.list_mode.max-events", max_events);
            const auto level_name = "net." + mib_base + "pool.list_mode.level";
            mib::add(level_name, mib::type::uinteger);
            list_mode_pool_level = mib::find(level_name);
            mib::event_func handler =
                [this](
                    mib::event evt, mib::type , mib::data_type& data) {
                    if (evt == mib::event::get) {
                        data.set(list_mode_pool.count());
                    }
                };
            list_mode_pool_level.set_event_func(mib::event::get, handler);
        }
    }
}

void controller::destroy_list_mode_pool() {
    mib::remove_if("net." + mib_base + "pool.list_mode.number");
    mib::remove_if("net." + mib_base + "pool.list_mode.max-events");
    list_mode_pool_level.clear_event_func(mib::event::get);
    list_mode_pool_level.remove();
    list_mode_pool.destroy();
}

void controller::create_adc_pool() {
    if (fixtures) {
        const size_t buf_number =
            system::config::get("acq.ctrl.adc.buffers").get<size_t>();
        adc_trace_pool.create(buf_number);
        size_t size =
            system::config::get("acq.ctrl.adc.max-trace-length").get<size_t>();
        adc::trace_queue hold;
        while (!adc_trace_pool.empty()) {
            auto trace = adc_trace_pool.request();
            trace->data.resize(size);
            hold = trace;
        }
        if (!mib::contains("net." + mib_base + "pool.adc.pool.number")) {
            mib::add_ro_int(
                "net." + mib_base + "pool.adc.pool.number", buf_number);
            mib::add_ro_int(
                "net." + mib_base + "pool.adc.pool.size", size);
            auto level_name = "net." + mib_base + "pool.adc.pool.level";
            mib::add(level_name, mib::type::uinteger);
            adc_trace_pool_level = mib::find(level_name);
            mib::event_func handler =
                [&self = *this](
                    mib::event evt, mib::type , mib::data_type& data) {
                    if (evt == mib::event::get) {
                        data.set(self.adc_trace_pool.count());
                    }
                };
            adc_trace_pool_level.set_event_func(mib::event::get, handler);
            level_name = "net." + mib_base + "pool.adc.queue.level";
            mib::add(level_name, mib::type::uinteger);
            adc_trace_queue_level = mib::find(level_name);
            handler =
                [&self = *this](
                    mib::event evt, mib::type , mib::data_type& data) {
                    if (evt == mib::event::get) {
                        data.set(self.adc_traces.count());
                    }
                };
            adc_trace_queue_level.set_event_func(mib::event::get, handler);
        }
    }
}

void controller::destroy_adc_pool() {
    mib::remove_if("net." + mib_base + "pool.adc.pool.number");
    mib::remove_if("net." + mib_base + "pool.adc.pool.size");
    adc_traces.flush();
    adc_trace_pool_level.clear_event_func(mib::event::get);
    adc_trace_pool_level.remove();
    adc_trace_queue_level.clear_event_func(mib::event::get);
    adc_trace_queue_level.remove();
    adc_trace_pool.destroy();
}

void controller::create_mca_bins_pool() {
    if (fixtures) {
        const size_t buf_number =
            system::config::get("acq.ctrl.mca.buffers").get<size_t>();
        mca_bins_pool.create(buf_number);
        const size_t max_bins =
            system::config::get("acq.ctrl.mca.max-bins").get<size_t>();
        mca::bins_queue hold;
        while (!mca_bins_pool.empty()) {
            auto bins = mca_bins_pool.request();
            bins->data.resize(max_bins);
            hold = bins;
        }
        if (!mib::contains("net." + mib_base + "pool.mca.number")) {
            mib::add_ro_int(
                "net." + mib_base + "pool.mca.number", buf_number);
            mib::add_ro_int(
                "net." + mib_base + "pool.mca.max-bins", max_bins);
            mibs_size_t_rw.emplace_back(
                "net." + mib_base + "mca.bins_overflow", mca_pool_stats.bins_overflow);
            mibs_size_t_rw.emplace_back(
                "net." + mib_base + "mca.bins_requests", mca_pool_stats.bins_requests);
            mibs_size_t_rw.emplace_back(
                "net." + mib_base + "mca.bins_empty", mca_pool_stats.bins_empty);
            auto level_name = "net." + mib_base + "pool.mca.level";
            mib::add(level_name, mib::type::uinteger);
            mca_bins_pool_level = mib::find(level_name);
            mib::event_func handler =
                [&self = *this](
                    mib::event evt, mib::type , mib::data_type& data) {
                    if (evt == mib::event::get) {
                        data.set(self.mca_bins_pool.count());
                    }
                };
            mca_bins_pool_level.set_event_func(mib::event::get, handler);
            level_name = "net." + mib_base + "pool.mca.queue.level";
            mib::add(level_name, mib::type::uinteger);
            mca_bins_queue_level = mib::find(level_name);
            handler =
                [&self = *this](
                    mib::event evt, mib::type , mib::data_type& data) {
                    if (evt == mib::event::get) {
                        data.set(self.mca_bins.count());
                    }
                };
            mca_bins_queue_level.set_event_func(mib::event::get, handler);
        }
    }
}

void controller::destroy_mca_bins_pool() {
    mib::remove_if("net." + mib_base + "pool.mca.number");
    mib::remove_if("net." + mib_base + "pool.mca.max-bins");
    mib::remove_if("net." + mib_base + "pool.mca.overflow");
    mib::remove_if("net." + mib_base + "pool.mca.bins_requests");
    mib::remove_if("net." + mib_base + "pool.mca.bins_empty");
    mca_bins.flush();
    mca_bins_pool_level.clear_event_func(mib::event::get);
    mca_bins_pool_level.remove();
    mca_bins_queue_level.clear_event_func(mib::event::get);
    mca_bins_queue_level.remove();
    mca_bins_pool.destroy();
}

void controller::create_stats_pool() {
    if (fixtures) {
        const size_t buf_number =
            system::config::get("acq.ctrl.stats.buffers").get<size_t>();
        run_stats_pool.create(buf_number);
        if (!mib::contains("net." + mib_base + "pool.stats.pool.number")) {
            mib::add_ro_int(
                "net." + mib_base + "pool.stats.pool.number", buf_number);
            auto level_name = "net." + mib_base + "pool.stats.pool.level";
            mib::add(level_name, mib::type::uinteger);
            run_stats_pool_level = mib::find(level_name);
            mib::event_func handler =
                [&self = *this](
                    mib::event evt, mib::type , mib::data_type& data) {
                    if (evt == mib::event::get) {
                        data.set(self.run_stats_pool.count());
                    }
                };
            run_stats_pool_level.set_event_func(mib::event::get, handler);
            level_name = "net." + mib_base + "pool.stats.queue.level";
            mib::add(level_name, mib::type::uinteger);
            run_stats_queue_level = mib::find(level_name);
            handler =
                [&self = *this](
                    mib::event evt, mib::type , mib::data_type& data) {
                    if (evt == mib::event::get) {
                        data.set(self.run_stats.count());
                    }
                };
            run_stats_queue_level.set_event_func(mib::event::get, handler);
        }
    }
}

void controller::destroy_stats_pool() {
    mib::remove_if("net." + mib_base + "pool.stats.pool.number");
    mib::remove_if("net." + mib_base + "pool.stats.pool.size");
    run_stats.flush();
    run_stats_pool_level.clear_event_func(mib::event::get);
    run_stats_pool_level.remove();
    run_stats_queue_level.clear_event_func(mib::event::get);
    run_stats_queue_level.remove();
    run_stats_pool.destroy();
}

bool controller::operator==(const controller& other) {
    return group == other.group && number == other.number;
}

bool controller::operator!=(const controller& other) {
    return group != other.group || number != other.number;
}

void controller::validate_pars() {
    online_check();
    lock_guard guard(lock_);
    if (fixtures) {
        fixtures->validate_pars();
    }
}

void controller::channel_params_init() {
    if (num_channels == 0) {
        throw error(
            *this, error::code::controller_number_invalid,
            "no channels for channel params init");
    }
    if (num_channels != channels.size()) {
        throw error(
            *this, error::code::controller_number_invalid,
            "number of channels and channel do not match");
    }
    if (num_channels != params.num_channels()) {
        throw error(
            *this, error::code::controller_number_invalid,
            "number of channels and channel params do not match");
    }
    for (size_t chan = 0; chan < num_channels; ++chan) {
        channels[chan].params = params.get_channel(chan);
    }
}

void controller::sync_vars(const hw::sync_mode sync_mode) {
    online_check();
    const char* sync_mode_label =
        (char*) (sync_mode == hw::sync_mode::to_hw ?
                 "to hardware" : "from hardware");
    xia_log(log::info) << label() << "sync variables: mode: "
                       << sync_mode_label;
    lock_guard guard(lock_);
    if (sync_mode == hw::sync_mode::to_hw) {
        validate_pars();
    }
    if (fixtures) {
        fixtures->sync_vars(sync_mode);
    }
    if (sync_mode == hw::sync_mode::from_hw) {
        validate_pars();
    }
}

void controller::sync_hw(const bool program_fippi, const bool program_dacs) {
    online_check();
    xia_log(log::info) << label()
                       << std::boolalpha << "sync hardware: program-fippi="
                       << program_fippi << " program-dacs=" << program_dacs;
    lock_guard guard(lock_);
    validate_pars();
    if (fixtures) {
        fixtures->sync_hw();
        fixtures->set_dacs();
    }
}

void controller::run_start_count(
    const run::task_type task, const channel::range& range, const size_t count,
    const hw::seconds period) {
    online_check();
    xia_log(log::info) << label()
                       << "run:: start_count: " << run::task_label(task)
                       << " count=" << count
                       << " period=" << hw::seconds_str(period);
    lock_guard guard(lock_);
    validate_pars();
    if (fixtures) {
        fixtures->run_start_count(task, range, count, period);
    }
}

void controller::run_start_duration(
    const run::task_type task, const channel::range& range,
    const hw::seconds duration, const hw::seconds period) {
    online_check();
    xia_log(log::info) << label()
                       << "run:: start_duration: " << run::task_label(task)
                       << " duration=" << hw::seconds_str(duration)
                       << " period=" << hw::seconds_str(period);
    lock_guard guard(lock_);
    validate_pars();
    if (fixtures) {
        fixtures->run_start_duration(task, range, duration, period);
    }
}

bool controller::run_active(const run::task_type task) {
    if (!online()) {
        return false;
    }
    lock_guard guard(lock_);
    if (fixtures) {
        return fixtures->run_active(task);
    }
    return false;
}

bool controller::run_active() {
    if (!online()) {
        return false;
    }
    lock_guard guard(lock_);
    if (fixtures) {
        return fixtures->run_active();
    }
    return false;
}

bool controller::run_active_local() {
    if (!online()) {
        return false;
    }
    lock_guard guard(lock_);
    if (fixtures) {
        return fixtures->run_active_local();
    }
    return false;
}

bool controller::run_wait(const run::task_type task, size_t msecs) {
    online_check();
    xia_log(log::info) << label() << "run_wait: wait for task: "
                       << run::task_label(task) << " wait=" << msecs;
    lock_guard guard(lock_);
    if (fixtures) {
        return fixtures->run_wait(task, msecs);
    }
    return true;
}

void controller::run_end(const run::task_type task) {
    online_check();
    xia_log(log::info) << label()
                       << "run_end: stopping task:" << run::task_label(task);
    lock_guard guard(lock_);
    if (fixtures) {
        fixtures->run_end(task);
    }
}

void controller::run_end() {
    online_check();
    xia_log(log::info) << label()
                       << "run_end: stopping all tasks";
    lock_guard guard(lock_);
    if (fixtures) {
        fixtures->run_end();
    }
}

void controller::run_end_local() {
    online_check();
    xia_log(log::info) << label()
                       << "run_end_local: stopping all local tasks";
    lock_guard guard(lock_);
    if (fixtures) {
        fixtures->run_end_local();
    }
}

void controller::run_state(
    const run::task_type task, run::task_mode& mode, channel::range& range,
    size_t& count, hw::seconds& duration, hw::seconds& period) {
    mode = run::task_mode::off;
    range.clear();
    count = 0;
    duration = hw::forever;
    period = hw::forever;
    lock_guard guard(lock_);
    if (online() && fixtures) {
        fixtures->run_state(task, mode, range, count, duration, period);
    }
}

void controller::run_state_channels(
    const run::task_type task, channel::range& range) {
    for (auto& channel : channels) {
        switch (task) {
            case run::adc_traces:
                if (channel.adc_active) {
                    range.push_back(channel.number);
                }
                break;
            case run::histograms:
                if (channel.mca_active) {
                    range.push_back(channel.number);
                }
                break;
            default:
                break;
        }
    }
}

void controller::run_set_event_handler(
    run::task_type task, run::task::event_handler handler) {
    online_check();
    lock_guard guard(lock_);
    if (fixtures) {
        fixtures->run_set_event_handler(task, handler);
    }
}

void controller::run_clear_event_handler(run::task_type task) {
    lock_guard guard(lock_);
    if (fixtures) {
        fixtures->run_clear_event_handler(task);
    }
}

void controller::run_list_mode(const std::string& iface, const hw::seconds duration) {
    lock_guard guard(lock_);
    if (run_active(run::list_mode)) {
        throw error(
            *this,
            error::code::controller_run_active, "List mode run task active");
    }
    /* Lock list mode by setting iface */
    if (!check_list_mode_iface(iface)) {
        throw error(
            *this, error::code::invalid_value,
            "Invalid list mode interface: " + iface);
    }
    {
        lock_guard lm_guard(lock_lm);
        if (!list_mode_iface.empty()) {
            throw error(
                *this, error::code::controller_run_active,
                "List Mode run task active");
        }
        list_mode_iface = iface;
    }
    /*
     * Check the interface modes to see for channels selection?
     */
    channel::range range;
    channel_full_range(range);
    try {
        run_start_duration(run::list_mode, range, duration);
    } catch (...) {
        list_mode_iface.clear();
        throw;
    }
}

void controller::end_list_mode() {
    lock_guard guard(lock_);
    if (run_active(run::list_mode)) {
        run_end(run::list_mode);
    }
}

std::string controller::get_list_mode_iface() {
    lock_guard lm_guard(lock_lm);
    return list_mode_iface;
}

void controller::clear_list_mode_iface() {
    lock_guard lm_guard(lock_lm);
    list_mode_iface.clear();
}

bool controller::check_list_mode_iface(const std::string& iface) {
    auto& ifaces = system::config::gets("acq.ctrl.list_mode.ifaces");
    for (auto& i : ifaces) {
        if (iface.starts_with(i.get<std::string>())) {
            return true;
        }
    }
    return false;
}

void controller::get_list_mode_ifaces(util::string::strings& ifaces) {
    auto& sc_ifaces = system::config::gets("acq.ctrl.list_mode.ifaces");
    ifaces.clear();
    for (auto& iface : sc_ifaces) {
        ifaces.push_back(iface.get<std::string>());
    }
}

std::string controller::get_list_mode_format() {
    return system::config::get(
        "acq.ctrl.list_mode.format").get<std::string>();
}

void controller::get_traces(bool wait) {
    channel::range range;
    channel_full_range(range);
    get_traces(range, wait);
}

void controller::get_traces(const channel::range& range, bool wait) {
    if (run_active(run::adc_traces)) {
        throw error(
            *this, error::code::controller_run_active,
            "adc trace run task active");
    }
    adc_traces.flush();
    for (auto chan : range) {
        check_channel_num(chan);
        channels[chan].adc_active = true;
    }
    run_start_count(run::adc_traces, range, 1);
    if (wait) {
        run_wait(run::adc_traces, 1000);
    }
}

void controller::run_traces(const size_t count, const hw::seconds period) {
    channel::range range;
    channel_full_range(range);
    run_traces(range, count, period);
}

void controller::run_traces(
    const hw::seconds duration, const hw::seconds period) {
    channel::range range;
    channel_full_range(range);
    run_traces(range, duration, period);
}

void controller::run_traces(
    const channel::range& range, const size_t count, const hw::seconds period) {
    lock_guard guard(lock_);
    if (run_active(run::adc_traces)) {
        throw error(
            *this, error::code::controller_run_active,
            "adc traces run task active");
    }
    adc_traces.flush();
    if (!range.empty()) {
        for (auto chan : range) {
            check_channel_num(chan);
            channels[chan].adc_active = true;
        }
        run_start_count(run::adc_traces, range, count, period);
    }
}

void controller::run_traces(
    const channel::range& range, const hw::seconds duration,
    const hw::seconds period) {
    lock_guard guard(lock_);
    if (run_active(run::adc_traces)) {
        throw error(
            *this, error::code::controller_run_active,
            "adc traces run task active");
    }
    adc_traces.flush();
    if (!range.empty()) {
        for (auto chan : range) {
            check_channel_num(chan);
            channels[chan].adc_active = true;
        }
        run_start_duration(run::adc_traces, range, duration, period);
    }
}

void controller::run_traces_update(const channel::range& range) {
    lock_guard guard(lock_);
    if (!run_active(run::adc_traces)) {
        throw error(
            *this, error::code::controller_run_active,
            "adc traces run task not active");
    }
    for (auto chan : range) {
        check_channel_num(chan);
        channels[chan].adc_active = true;
    }
}

void controller::end_traces() {
    lock_guard guard(lock_);
    if (run_active(run::adc_traces)) {
        run_end(run::adc_traces);
    }
}

size_t controller::read_trace(hw::adc_trace& trace, run::record& record) {
    trace.clear();
    auto rtrace = adc_traces.pop();
    if (!rtrace) {
        return 0;
    }
    record = rtrace->record;
    trace = rtrace->data;
    return trace.size();
}

size_t controller::read_trace(
    hw::trace_data_ptr values, const size_t size, run::record& record,
    int& channel, int& bits, int& msp, int& cps) {
    auto rtrace = adc_traces.pop();
    if (!rtrace) {
        return 0;
    }
    record = rtrace->record;
    channel = rtrace->channel;
    bits = rtrace->bits;
    msp = rtrace->msp;
    cps = rtrace->cps;
    const size_t count =
        std::min(rtrace->data.size() * sizeof(hw::adc_word), size);
    std::memcpy(values, rtrace->data.data(), count);
    return count;
}

size_t controller::read_trace(
    hw::adc_trace& trace, run::record& record, size_t timeout) {
    trace.clear();
    auto rtrace = adc_traces.pop(timeout);
    if (!rtrace) {
        return 0;
    }
    record = rtrace->record;
    trace = rtrace->data;
    return trace.size();
}

size_t controller::read_trace(
    hw::trace_data_ptr values, const size_t size, run::record& record, int& channel,
    int& bits, int& msp, int& cps, size_t timeout) {
    auto rtrace = adc_traces.pop(timeout);
    if (!rtrace) {
        return 0;
    }
    record = rtrace->record;
    channel = rtrace->channel;
    bits = rtrace->bits;
    msp = rtrace->msp;
    cps = rtrace->cps;
    const size_t count =
        std::min(rtrace->data.size() * sizeof(hw::adc_word), size);
    std::memcpy(values, rtrace->data.data(), count);
    return count;
}

void controller::run_histograms(
    const bool clear, const size_t count, const hw::seconds period) {
    channel::range range;
    channel_full_range(range);
    run_histograms(range, clear, count, period);
}

void controller::run_histograms(
    const bool clear, const hw::seconds duration, const hw::seconds period) {
    channel::range range;
    channel_full_range(range);
    run_histograms(range, clear, duration, period);
}

void controller::run_histograms(
    const channel::range& range, const bool clear, const size_t count,
    const hw::seconds period) {
    lock_guard guard(lock_);
    if (run_active(run::histograms)) {
        throw error(
            *this, error::code::controller_run_active,
            "histogram run task active");
    }
    for (auto chan : range) {
        check_channel_num(chan);
        channels[chan].mca_active = true;
        channels[chan].mca_clear = clear;
    }
    run_start_count(run::histograms, range, count, period);
}

void controller::run_histograms(
    const channel::range& range, const bool clear, const hw::seconds duration,
    const hw::seconds period) {
    lock_guard guard(lock_);
    if (run_active(run::histograms)) {
        throw error(
            *this, error::code::controller_run_active,
            "histogram run task active");
    }
    for (auto chan : range) {
        check_channel_num(chan);
        channels[chan].mca_active = true;
        channels[chan].mca_clear = clear;
    }
    run_start_duration(run::histograms, range, duration, period);
}

void controller::run_histograms_update(
    const channel::range& range, const bool clear) {
    lock_guard guard(lock_);
    if (!run_active(run::histograms)) {
        throw error(
            *this, error::code::controller_run_active,
            "histograms run task not active");
    }
    for (auto chan : range) {
        check_channel_num(chan);
        if (channels[chan].mca_active) {
            if (channels[chan].mca_clear != clear) {
                throw error(
                    *this,
                    error::code::invalid_value,
                    "histograms run task active with different clear state");
            }
        } else {
            channels[chan].mca_active = true;
            channels[chan].mca_clear = clear;
        }
    }
}

void controller::end_histograms() {
    lock_guard guard(lock_);
    if (run_active(run::histograms)) {
        run_end(run::histograms);
    }
}

void controller::clear_histograms_stats() {
    lock_guard guard(lock_);
    for (auto& channel : channels) {
        channel.clear_mca_stats();
    }
}

size_t controller::read_list_mode(hw::list_mode_events& events) {
    return read_list_mode(events.data(), events.size());
}

size_t controller::read_list_mode(
    hw::list_mode_event_data_ptr events, const size_t size) {
    size_t remaining = size;
    size_t count = 0;
    auto* in = events;
    while (remaining > 0) {
        auto revents = list_mode_events.pop();
        if (!revents) {
            break;
        }
        auto move_size = revents->move(in, remaining);
        remaining -= move_size;
        count += move_size;
        in += move_size;
        if (move_size != 0) {
            list_mode_events.push_front(revents);
        }
    }
    return count;
}

size_t controller::read_list_mode(hw::list_mode_events& events, size_t timeout) {
    return read_list_mode(events.data(), events.size(), timeout);
}

size_t controller::read_list_mode(
    hw::list_mode_event_data_ptr events, const size_t size, size_t timeout) {
    size_t count = 0;
    size_t remaining = size;
    auto* in = events;
    while (remaining > 0) {
        auto revents = list_mode_events.pop(timeout);
        if (!revents) {
            break;
        }
        auto move_size = revents->move(in, remaining);
        remaining -= move_size;
        count += move_size;
        in += move_size;
        if (move_size != 0) {
            list_mode_events.push_front(revents);
        }
    }
    return count;
}

void controller::flush_queues() {
    lock_guard guard(lock_);
    list_mode_events.flush();
    adc_traces.flush();
    mca_bins.flush();
    run_stats.flush();
}

void controller::flush_adc_traces_queue() {
    lock_guard guard(lock_);
    adc_traces.flush();
}

void controller::flush_histograms_queue() {
    lock_guard guard(lock_);
    mca_bins.flush();
}

void controller::flush_list_mode_queue() {
    lock_guard guard(lock_);
    list_mode_events.flush();
}

void controller::flush_run_stats_queue() {
    lock_guard guard(lock_);
    run_stats.flush();
}

void controller::read_autotau(hw::doubles& ) {
    throw error(
        *this,
        error::code::invalid_value,
        "reading autotau is not implemented");
}

void controller::output(std::ostream& out) const {
    util::io::ostream_guard flags(out);
    if (present()) {
      out << std::boolalpha
          << " number: ";
        if (number >= 0) {
            out << std::setw(5) << label() << ' '
                << " open:" << opened_.load() << " online:" << online_.load()
                << " forced-offline:" << forced_offline_.load()
                << " max-channels: " << max_channels
                << " num-channels: " << num_channels;
        } else {
            out << "invalid device";
        }
    } else {
        out << "not-present";
    }
}

void controller::online_check() const {
    if (forced_offline_.load()) {
        throw error(
            *this, error::code::controller_offline,
            "controller is forced offline");
    }
    if (!online()) {
        throw error(
            *this, error::code::controller_offline,
            "controller is not online");
    }
}

void controller::channel_check(const size_t channel) const {
    if (channel >= num_channels) {
        throw error(
            *this, error::code::channel_number_invalid,
            "invalid channel number: " + std::to_string(number));
    }
}

void controller::run_check() {
    if (!forced_offline_.load() && online() && run_active()) {
        throw error(
            *this, error::code::controller_run_active,
            "invalid action while run tasks active");
    }
}

void controller::erase_parameters() {
    if (fixtures) {
        fixtures->erase_parameters(params);
    }
    params.clear();
}

void controller::init_parameters() {
    if (fixtures) {
        fixtures->init_parameters(params);
    }
}

void controller::erase_values() {
    if (!params.empty()) {
        if (fixtures) {
            fixtures->erase_values();
        }
    }
}

void controller::erase_channels() {
    if (!channels.empty()) {
        if (fixtures) {
            fixtures->erase_channels();
        }
        channels.clear();
    }
}

void controller::init_values() {
    if (num_channels == 0) {
        throw error(
            *this, error::code::internal_failure,
            "number of channels is 0");
    }
    if (eeprom.configs.size() != num_channels) {
        throw error(
            *this, error::code::internal_failure,
            "invalid number of channels configurations");
    }
    if (fixtures) {
        fixtures->init_values();
    }
}

void controller::init_channels() {
    if (num_channels == 0) {
        throw error(
            *this, error::code::internal_failure,
            "number of channels is 0");
    }
    if (eeprom.configs.size() != num_channels) {
        throw error(
            group, number, error::code::internal_failure,
            "invalid number of channels configurations");
    }
    erase_channels();
    for (int channel = 0; channel < static_cast<int>(num_channels); ++channel) {
        channels.emplace_back(channel::channel(*this, channel));
    }
    if (fixtures) {
        fixtures->init_channels();
    }
}

void controller::mib_enable() {
    for (auto& m : mibs_size_t_rw) {
        m->enable();
    }
    for (auto& m : mibs_double_rw) {
        m->enable();
    }
    for (auto& chan : channels) {
        chan.mib_enable();
    }
}

void controller::mib_disable() {
    for (auto& m : mibs_size_t_rw) {
        m->disable();
    }
    for (auto& m : mibs_double_rw) {
        m->disable();
    }
    for (auto& chan : channels) {
        chan.mib_disable();
    }
}

bool controller::persistent_has(const std::string& key) const {
    return persistent.find(key) != persistent.end();
}

void controller::persistent_set(const std::string& key, const std::string& value) {
    persistent[key] = value;
}

const std::string& controller::persistent_get(const std::string& key) const {
    auto val = persistent.find(key);
    if (val == persistent.end()) {
        throw error(
            group, number, error::code::internal_failure,
            "persistent key not found: " + key);
    }
    return val->second;
}

void controller::channel_full_range(channel::range& range) {
    range.clear();
    for (auto& channel : channels) {
        range.push_back(channel.number);
    }
}

const std::string controller::label() const {
    return acq::controller::label(*this);
}

void controller::set_mib_base() {
    mib_base =
        std::string("acq.ctrl") + mib::mibsep + std::to_string(number) +
        mib::mibsep;
}

void check_controller(const controller& controller_, check check_) {
    switch (check_) {
    case check::none:
        return;
    case check::present:
        if (!controller_.present()) {
            throw error(
                controller_.group, controller_.number,
                error::code::controller_offline,
                "controller: check: controller not present");
        }
        break;
    case check::open:
        if (!controller_.opened()) {
            throw error(
                controller_.group, controller_.number,
                error::code::controller_offline,
                "controller: check: controller not open");
        }
        break;
    case check::online:
        if (!controller_.online()) {
            throw error(
                controller_.group, controller_.number,
                error::code::controller_offline,
                "controller: check: controller not online");
        }
        break;
    default:
        throw error(
            controller_.group, controller_.number,
            error::code::internal_failure,
            "controller: check: bad check value");
        break;
    }
}

controller_state::controller_state(const controller& m)
    : present(m.present()), open(m.opened()), online(m.online()),
      num_channels(m.num_channels), group(m.group), number(m.number) {
}

void controller_state::output(std::ostream& out) const {
    out << std::boolalpha
        << "present=" << present
        << " open=" << open
        << " online=" << online
        << " num-channels=" << num_channels
        << " group=" << group
        << " number=" << number;
}

controller_ptr make(
  int group, int number, int device_id,  fixture::make_assembly make_asm) {
    ctrls_lock_guard guard(ctrls_lock);
    return std::make_shared<controller>(group, number, device_id, make_asm);
}

controller_ptr make(
    int number, int device_id, fixture::make_assembly make_asm) {
    return make(0, number, device_id, make_asm);
}

controller_ptr make(int device_id, fixture::make_assembly make_asm) {
    return make(0, 0, device_id, make_asm);
}

void attach(controller_ptr ctrl) {
    if (!ctrl) {
        throw std::runtime_error("controller: attach: null controller");
    }
    ctrls_lock_guard guard(ctrls_lock);
    /* First time? */
    if (!mib::exists("acq.ctrl.number")) {
        constexpr const char* nc = "acq.ctrl.number";
        constexpr const char* cm = "acq.ctrl.map";
        mib::add(nc, mib::type::uinteger);
        num_ctrls = mib::find(nc);
        num_ctrls = 0;
        num_ctrls.lock_writes();
        mib::add(cm, mib::type::string);
        ctrls_map = mib::find(cm);
        ctrls_map = "";
        ctrls_map.lock_writes();
    }
    /* Duplicates? */
    for (auto existing : ctrls) {
        if (existing == ctrl || *existing == *ctrl) {
            throw error(
                ctrl->group, ctrl->number,
                error::code::controller_number_invalid,
                "controller: attach: duplicate controller: " + ctrl->label());
        }
    }
    /* Add */
    ctrls.push_back(ctrl);
    /* Sort */
    std::sort(
        std::begin(ctrls), std::end(ctrls),
        [](const auto a, const auto b) {
            return a->group < b->group ||
                ((a->group == b->group) && (a->number < b->number));
        });
    /* MIBs */
    ctrl_number_unprotected();
    ctrl_map_unprotected();
}

void detach(controller_ptr ctrl) {
    ctrl_detach(ctrl.get());
}

void clear() {
    ctrls_lock_guard guard(ctrls_lock);
    ctrls.clear();
    ctrl_number_unprotected();
}

size_t num_controllers() {
    ctrls_lock_guard guard(ctrls_lock);
    return ctrls.size();
}

controller_ptr get(id_type id) {
    ctrls_lock_guard guard(ctrls_lock);
    for (auto ctrl : ctrls) {
        if (id == *ctrl) {
            return ctrl;
        }
    }
    throw error(
        id.group, id.number, error::code::controller_number_invalid,
        std::string("controller: get: id not found: ") +
        std::to_string(id.group) + '.' + std::to_string(id.number));
}

controller_ptr get(int group, int number) {
    ctrls_lock_guard guard(ctrls_lock);
    for (auto ctrl : ctrls) {
        if (ctrl->group == group && ctrl->number == number) {
            return ctrl;
        }
    }
    throw error(
        group, number, error::code::controller_number_invalid,
        std::string("get: number not found: ") +
        std::to_string(group) + '.' + std::to_string(number));
}

controller_ptr get(int number) {
    ctrls_lock_guard guard(ctrls_lock);
    if (number < 0 && !ctrls.empty()) {
        return ctrls[0];
    }
    for (auto ctrl : ctrls) {
        if (ctrl->number == number) {
            return ctrl;
        }
    }
    throw error(
        -1, number, error::code::controller_number_invalid,
        std::string("get: number not found: ") +
        std::to_string(number));
}

controller_ptr get_device(int device_id) {
    ctrls_lock_guard guard(ctrls_lock);
    for (auto ctrl : ctrls) {
        if (ctrl->device_id == device_id) {
            return ctrl;
        }
    }
    throw error(
        -1, -1, error::code::controller_number_invalid,
        std::string("get device: device id not found: ") +
        std::to_string(device_id));
}

range get_full_range() {
    range r;
    ctrls_lock_guard guard(ctrls_lock);
    for (auto ctrl : ctrls) {
        r.push_back(ctrl->number);
    }
    return r;
}

id_types get_full_id_range() {
    id_types i;
    ctrls_lock_guard guard(ctrls_lock);
    for (auto ctrl : ctrls) {
        i.push_back(id_type(*ctrl));
    }
    return i;
}

void for_each(for_each_func f) {
    ctrls_lock_guard guard(ctrls_lock);
    std::for_each(std::begin(ctrls), std::end(ctrls), f);
}

void for_each(const id_types& ids, for_each_func f) {
    if (ids.empty()) {
        for_each(f);
    } else {
        std::for_each(std::begin(ids), std::end(ids), [&f](id_type i){
            auto ctrl = get(i);
            ctrls_lock_guard guard(ctrls_lock);
            f(ctrl);
        });
    }
}
};  // namespace controller
};  // namespace acq
};  // namespace pixie
};  // namespace xia

std::ostream& operator<<(
    std::ostream& out, const xia::pixie::acq::controller::controller& controller) {
    controller.output(out);
    return out;
}

std::ostream& operator<<(
    std::ostream& out, const xia::pixie::acq::controller::controller_state& state) {
    state.output(out);
    return out;
}
