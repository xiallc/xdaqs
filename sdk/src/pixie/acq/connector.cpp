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

/** @file connector.cpp
 * @brief Implements the ACQ connector protocol to remote devices
 */

#include <algorithm>
#include <cstring>

#include <pixie/os_compat.h>

#include <pixie/acq/connector.hpp>
#include <pixie/acq/controller.hpp>
#include <pixie/acq/stats.hpp>
#include <pixie/system.hpp>
#include <pixie/unlock.hpp>
#include <pixie/utils/error.hpp>
#include <pixie/utils/io.hpp>
#include <pixie/utils/time.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace connector {
using error = xia::pixie::error::error;

constexpr bool trace_tcp_sock_tx = false;
constexpr bool trace_tcp_sock_rx = false;
constexpr bool trace_tcp_input = false;

static void dump_mem(const void* addr, const size_t len, std::string label = "") {
    if (!label.empty()) {
        std::cout << label << ": len=" << len << std::endl;
    }
    util::io::memdump(
        addr, len, [](std::string s) { std::cout << s <<std::endl; });
}

static void dump_buf(handle buf, std::string label = "") {
    dump_mem(buf->at(0), buf->level, label);
}

static void make_mib_values(
    mib_values& mibs, const format::json& data, const std::string path = "") {
    for (auto node = data.begin(); node != data.end(); ++node) {
        const std::string node_path =
            path.empty() ? node.key() : path + '.' + node.key();
        if (node.value().is_object()) {
            make_mib_values(mibs, node.value(), node_path);
        } else if (node.value().is_array()) {
            /* Not sure if this is needed */
        } else {
            mibs.push_back(
                std::make_pair(node_path, node.value().get<std::string>()));
        }
    }
}

static void make_par_req(format::json& req, param::variable& par) {
    param::variable_lock_guard vguard(par);
    for (size_t offset = 0; offset < par.value.size(); ++offset) {
        auto& val = par.value[offset];
        if (val.dirty) {
            format::json jval = {
                { "controller", par.controller },
                { "channel", par.channel },
                { "id", par.id.str() },
                { "index", par.id.index() },
                { "offset", offset }
            };
            if (par.desc.data.type == param::word_format::word_unsigned ||
                par.desc.data.type == param::word_format::word_network) {
                auto value = val.value.get<uint64_t>();
                jval["value"] = value;
            } else if (par.desc.data.type == param::word_format::word_signed) {
                auto value = val.value.get<int64_t>();
                jval["value"] = value;
            } else if (par.desc.data.type == param::word_format::word_float) {
                auto value = val.value.get<double>();
                jval["value"] = value;
            } else {
                util::data::hint hints;
                hints.set(util::data::hint::fmt_no_quotes);
                auto value = val.value.get(hints);
                jval["value"] = value;
            }
            val.dirty = false;
            req["param"].push_back(jval);
        }
    }
}

stats_type::stats_type() {
    reset();
}

void stats_type::reset() {
    reset_in();
    reset_lm();
}

void stats_type::reset_in() {
    in_in = 0;
    in_cmd = 0;
    in_announce = 0;
    in_adc = 0;
    in_mca = 0;
    in_dropped = 0;
}

void stats_type::reset_lm() {
    lm_in_bytes = 0;
    lm_in_packets = 0;
    lm_out_bytes = 0;
    lm_out_buffers = 0;
    lm_overrun_bytes = 0;
    lm_overrun_buffers = 0;
}

command_response::command_response(format::json& resp_)
    : resp(resp_), has_data(false) {
    bool ok =
        resp.contains("response") &&
        resp["response"].contains("version") &&
        resp["response"].contains("status") &&
        resp["response"].contains("tid") &&
        resp["response"].contains("cmd") &&
        resp["response"].contains("timestamp") &&
        resp["response"].contains("eventid");
    if (!ok) {
        throw std::runtime_error("acq: connector: invalid response");
    }
    has_data = resp["response"].contains(cmd());
}

bool command_response::successful() const {
    return status() == "success";;
}

size_t command_response::version() const {
    return resp["response"]["version"];
}

std::string command_response::status() const {
    return resp["response"]["status"];
}

size_t command_response::tid() const {
    return resp["response"]["tid"];
}

std::string command_response::cmd() const {
    return resp["response"]["cmd"];
}

uint64_t command_response::timestamp() const {
    return resp["response"]["timestamp"];
}

size_t command_response::eventid() const {
    return resp["response"]["eventid"];
}

const format::json& command_response::data() const {
    return resp["response"][cmd()];
}

std::string command_response::what() const {
    if (resp["response"].contains("what")) {
        return resp["response"]["what"];
    }
    return "success";
}

connector::connector(
    net::address caddr_, net::address laddr_,
    acq_controller& controller_, std::string label_)
    : assembly(controller_, label_, fixture::fixture_type::connector),
      caddr(caddr_), csock("ctrl:0.0.0.0"), laddr(laddr_), lsock("lm:0.0.0.0"),
      in(buffers), announce_in("announce", 128 * 1024),
      cmd_in("cmd", 128 * 1024), cmd_tid(0), adc_in("adc", 128 * 1024),
      mca_in("mca", 128 * 1024), lm_running(false), lm_finished(false),
      once_a_sec_running(false), conn_stats_mib(conn_stats),
      cmd_stats_mib(cmd_stats), announce_stats_mib(announce_stats),
      adc_stats_mib(adc_stats), mca_stats_mib(mca_stats),
      lm_stats_mib(lm_stats), lm_bytes_stats_mib(lm_bytes_stats),
      lm_overrun_stats_mib(lm_overrun_stats),
      lm_overrun_bytes_stats_mib(lm_overrun_bytes_stats),
      run_stats_stats_mib(run_stats_stats), lm_psec_stats_mib(lm_psec_stats),
      lm_bytes_psec_stats_mib(lm_bytes_psec_stats) {
    if (caddr.has_port()) {
        throw std::runtime_error(
            "acq: connector: client address as port set");
    }
    create_pool();
    caddr.set_port(
        pixie::system::config::get("acq.net.protocol.tcp.port").get<int>());
    cmd_port =
        pixie::system::config::get("acq.net.port.command.number").get<size_t>();
    announce_port =
        pixie::system::config::get("acq.net.port.announce.number").get<size_t>();
    adc_port =
        pixie::system::config::get("acq.net.port.adc.number").get<size_t>();
    mca_port =
        pixie::system::config::get("acq.net.port.mca.number").get<size_t>();
    controller.eeprom.reader = [this](eeprom::eeprom& eeprom) {
        eeprom_reader(eeprom);
    };
    controller.eeprom.parser = [this](eeprom::eeprom& eeprom, bool) {
        eeprom_parser(eeprom);
    };
    connect_tcp();
    config_mib_open();
    controller.set_mib_base();
    xia_log(log::info) << "acq: controller: connect: " << caddr
                       << ": " << controller.label();
}

connector::~connector() {
    try {
        close();
    } catch (...) {
    }
}

void connector::open() {
    lock_guard guard(lock);
    xia_log(log::info) << "acq: connector: open: " << controller.label()
                       << " address=" << caddr;
    try {
        fixture::assembly::open();
        config_mib_hw_cfg();
        attach_stats_mibs();
        pixie::thread::attributes attr;
        attr.set_name("acq.ctor.oas." + caddr.get());
        attr.set_rtems_priority(201);
        attr.set_stack_size(16 * 1024);
        once_a_sec_running = true;
        once_a_sec =
            pixie::thread::thread(
                attr, &connector::once_a_sec_processor, this);
    } catch (...) {
        detach_stats_mibs();
        clear_ro_mibs();
        throw;
    }
}

void connector::close() {
    xia_log(log::info) << "acq: connector: close: " << controller.label();
    once_a_sec_running = false;
    if (once_a_sec.joinable()) {
        once_a_sec.join();
    }
    disconnect();
    detach_stats_mibs();
    clear_ro_mibs();
}

void connector::initialize() {
}

void connector::online() {
}

void connector::forced_online() {
}

void connector::forced_offline() {
    run_end_local();
}

void connector::boot() {
    xia_log(log::info) << "acq: connector: boot: " << controller.label();
    config_mib_boot();
    run_state_boot();
}

void connector::erase_parameters(param::parameter_set& params) {
    params.clear();
}

void connector::erase_values() {
}

void connector::erase_channels() {
}

void connector::init_parameters(param::parameter_set& params) {
    connected_check();
    lock_guard guard(cmd_lock);
    format::json req = { { "query_type", "feature-sets" } };
    auto tid = command_req("param", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: params: response timeout: feature-set");
    }
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "param") {
        throw std::runtime_error(
            "acq: connector: params: invalid response: feature-set");
    }
    auto fset_append = [](auto& str, auto& fset) {
        if (!str.empty()) {
            str += ',';
        }
        str += fset;
    };
    feature_sets.clear();
    std::string fetch_fsets;
    for (auto fset : resp["param"]) {
        fset_append(feature_sets, fset);
        if (!param::have_feature_set(fset)) {
            fset_append(fetch_fsets, fset);
        }
    }
    xia_log(log::info) << "acq: connector: feature-sets: " << feature_sets;
    xia_log(log::debug) << "init_parameters: feature-sets: fetch: " << fetch_fsets;
    if (!fetch_fsets.empty()) {
        format::json descs;
        for (auto& what : { "par", "var" }) {
            req = { { "query_type", "descriptors" }, { "type", what } };
            tid = command_req("param", req);
            tmo = connector::command_resp(resp);
            if (!tmo) {
                throw std::runtime_error(
                    std::string("acq: connector: params: response timeout: ") +
                    what);
            }
            command_response pvcresp(resp);
            if (cresp.tid() != tid || cresp.cmd() != "param") {
                throw std::runtime_error(
                    std::string("acq: connector: params: invalid response: ") +
                    what);
            }
            descs[what] = resp["param"][what];
        }
        param::load(fetch_fsets, descs);
    }
    params.insert(feature_sets, controller.number, true);
    int num_channels = static_cast<int>(controller.num_channels);
    for (int channel = 0; channel < num_channels; ++channel) {
        params.insert(feature_sets, controller.number, channel, true);
    }
}

void connector::init_values() {
    connected_check();
    lock_guard guard(cmd_lock);
    auto ctrl_params = controller.params.get_controller();
    for (auto& par : ctrl_params->pars) {
        fetch_value(par.desc.name, par.desc.which);
        par.insert(
            [this](const param::variable& var, size_t offset) {
                var_change_event(var, offset);
            });
    }
    /*
     * Get pars for channel 0, always present as the fetch gets all
     * channels in a single request
     */
    auto chan_params = controller.params.get_channel(0);
    for (auto& par : chan_params->pars) {
        fetch_value(par.desc.name, par.desc.which);
    }
    controller.params.for_each([this](auto chan_params) {
        for (auto& par : chan_params->pars) {
            par.insert(
                [this](const param::variable& var, size_t offset) {
                    var_change_event(var, offset);
                });
        }
    });
}

void connector::init_assemblies() {
}

void connector::init_channels() {
}

void connector::validate_pars() {
}

void connector::sync_hw() {
    connected_check();
    xia_log(log::debug) << "connector: sync_hw";
    format::json req = {
        { "query_type", "set" }
    };
    const auto params = controller.params.get_controller();
    for (auto& par : params->pars) {
        make_par_req(req, par);
    }
    controller.params.for_each([&req](auto chan_params) {
        for (auto& par : chan_params->pars) {
            make_par_req(req, par);
        }
    });
    lock_guard guard(cmd_lock);
    auto tid = command_req("param", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: params: response timeout: sync_hw");
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "param") {
        throw std::runtime_error(
            "acq: connector: params: invalid response: sync_hw");
    }
}

void connector::sync_vars(const hw::sync_mode ) {
    connected_check();
    lock_guard guard(cmd_lock);
    format::json params;
    auto ctrl_params = controller.params.get_controller();
    for (auto& par : ctrl_params->pars) {
        get_value(par, params);
    }
    format::json req = { { "query_type", "set" }, { "param", params } };
    auto tid = command_req("param", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: params: response timeout: sync: set");
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "param") {
        throw std::runtime_error(
            "acq: connector: params: invalid response: sync: set");
    }
    /* The response contains the result of each param set */
    if (resp["param"].contains("success") && resp["param"]["success"]) {
        if (resp["param"].contains("param")) {
            auto& param_params = resp["param"]["param"];
            for (auto& param : param_params) {
                if (param.contains("success") && param["success"]) {
                    set_value(param);
                }
            }
        }
    }
}

void connector::run_start_count(
    const run::task_type task, const acq::channel::range& range, const size_t count,
    const hw::seconds period) {
    connected_check();
    lock_guard guard(cmd_lock);
    format::json req = {
        { "command", "set" },
        { "task_type", run::task_label(task) },
        { "task_mode", "count" },
        { "count", count },
        { "duration", 0.0 },
        { "period", period },
        { "channels", {} }
    };
    for (auto channel : range) {
        req["channels"].push_back(channel);
    }
    auto tid = command_req("run", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: run: response timeout: set: count");
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "run") {
        throw std::runtime_error(
            "acq: connector: run: invalid response: set: count");
    }
    if (!cresp.successful()) {
        throw std::runtime_error(cresp.what());
    }
}

void connector::run_start_duration(
    const run::task_type task, const acq::channel::range& range,
    const hw::seconds duration, const hw::seconds period) {
    connected_check();
    format::json req = {
        { "command", "set" },
        { "task_type", run::task_label(task) },
        { "task_mode", "duration" },
        { "count", 0 },
        { "duration", duration },
        { "period", period },
        { "channels", {} }
    };
    lock_guard guard(cmd_lock);
    if (task == run::task_type::list_mode) {
        lm_start(req);
    }
    for (auto channel : range) {
        req["channels"].push_back(channel);
    }
    auto tid = command_req("run", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: run: response timeout: set: duration");
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "run") {
        throw std::runtime_error(
            "acq: connector: run: invalid response: set: duration");
    }
    if (!cresp.successful()) {
        throw std::runtime_error(cresp.what());
    }
}

bool connector::run_active(const run::task_type task) {
    return run_state_cache.active(task);
}

bool connector::run_active() {
    return run_state_cache.active();
}

bool connector::run_active_remote(const run::task_type task) {
    connected_check();
    lock_guard guard(cmd_lock);
    format::json req = {
        { "command", "active" },
        { "task_type", run::task_label(task) },
    };
    auto tid = command_req("run", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: run: response timeout: active");
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "run") {
        throw std::runtime_error(
            "acq: connector: run: invalid response: active");
    }
    if (!cresp.successful()) {
        throw std::runtime_error(cresp.what());
    }
    bool is_active = false;
    if (resp["run"].contains("active")) {
        is_active = resp["run"]["active"].get<bool>();
    }
    return is_active;
}

bool connector::run_active_remote() {
    return run_active(run::task_type::service);
}

bool connector::run_active_local() {
    return lm_running.load();
}

bool connector::run_wait(const run::task_type task, size_t msecs) {
    /*
     * If the wait is longer that 500 msec break the wait down into
     * 500msec waits on the target. The issue is the round-trip time
     * being a factor.
     */
    size_t req_msecs = 500;
    while (msecs != 0) {
        if (req_msecs < msecs) {
            msecs -= req_msecs;
        } else {
            req_msecs = msecs;
            msecs = 0;
        }
        connected_check();
        lock_guard guard(cmd_lock);
        format::json req = {
            { "command", "wait" },
            { "task_type", run::task_label(task) },
            { "period", req_msecs },
        };
        auto tid = command_req("run", req);
        format::json resp;
        auto tmo = connector::command_resp(resp);
        if (!tmo) {
            throw std::runtime_error(
                "acq: connector: run: response timeout: wait");
        };
        command_response cresp(resp);
        if (cresp.tid() != tid || cresp.cmd() != "run") {
            throw std::runtime_error(
                "acq: connector: run: invalid response: wait");
        }
        if (!cresp.successful()) {
            throw std::runtime_error(cresp.what());
        }
        if (resp["run"].contains("result")) {
            bool result = resp["run"]["result"].get<bool>();
            if (!result) {
                return false;
            }
        }
    }
    /* the wait timed out */
    return true;
}

void connector::run_end(const run::task_type task) {
    connected_check();
    lock_guard guard(cmd_lock);
    format::json req = {
        { "command", "set" },
        { "task_type", run::task_label(task) },
        { "task_mode", "off" }
    };
    auto tid = command_req("run", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: run: response timeout: end");
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "run") {
        throw std::runtime_error(
            "acq: connector: run: invalid response: end");
    }
    if (!cresp.successful()) {
        throw std::runtime_error(cresp.what());
    }
    if (task == run::list_mode) {
        controller.clear_list_mode_iface();
        lm_stop();
    }
}

void connector::run_end() {
    connected_check();
    lock_guard guard(cmd_lock);
    format::json req = {
        { "command", "set" },
        { "task_type", "service" },
        { "task_mode", "off" }
    };
    auto tid = command_req("run", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: run: response timeout: end");
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "run") {
        throw std::runtime_error(
            "acq: connector: run: invalid response: end");
    }
    if (!cresp.successful()) {
        throw std::runtime_error(cresp.what());
    }
}

void connector::run_end_local() {
    lock_guard guard(lock);
    if (lm_running) {
        if (run_state_cache.active(run::task_type::list_mode)) {
            try {
                run_end(run::task_type::list_mode);
            } catch (std::runtime_error& e) {
                if (e.what() != std::string("list_mode task not active")) {
                    throw;
                }
            }
        }
        thread::unlock_guard<lock_type> unlock(lock);
        size_t waits = 5 * 100;
        while (lm_running && !lm_finished && waits > 0) {
            hw::wait(100);
            --waits;
            if (!lm_running) {
                break;
            }
        }
    }
}

void connector::run_state_boot() {
    run::task_mode mode;
    acq::channel::range range;
    size_t count;
    hw::seconds duration;
    hw::seconds period;
    const auto types =
        { pixie::run::adc_traces, run::histograms, run::list_mode };
    for (auto type : types) {
        run_state(type, mode, range, count, duration, period);
        run_state_cache.set(type, mode, count, duration, period);
    }
}

void connector::run_state(
    const run::task_type task, run::task_mode& mode, acq::channel::range& range,
    size_t& count, hw::seconds& duration, hw::seconds& period) {
    connected_check();
    lock_guard guard(cmd_lock);
    format::json req = {
        { "command", "get" },
        { "task_type", run::task_label(task) },
    };
    auto tid = command_req("run", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: run: response timeout: get");
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "run") {
        throw std::runtime_error(
            "acq: connector: run: invalid response: get");
    }
    if (!cresp.successful()) {
        throw std::runtime_error(cresp.what());
    }
    auto& runstate = resp["run"];
    mode = run::get_task_mode(runstate["task_mode"]);
    count = runstate["count"].get<size_t>();
    duration = runstate["duration"].get<double>();
    period = runstate["period"].get<double>();
    for (auto& channel : runstate["channels"]) {
        range.push_back(channel.get<size_t>());
    }
}

void connector::run_set_event_handler(
    run::task_type , run::task::event_handler ) {
}

void connector::run_clear_event_handler(run::task_type ) {
}

std::string connector::log_label() const {
    return
        std::string("connector: ") + controller.label() + ": " + label + ": ";
}

void connector::eeprom_reader(eeprom::eeprom& ) {
}

void connector::eeprom_parser(eeprom::eeprom& eeprom) {
    mib_query query = { "hw.cfg.db" };
    fixture::db_configs dbs;
    auto parse_func =
        [&dbs](const std::string& key, const std::string& val) {
            util::string::strings parts;
            util::string::split(parts, key, '.');
            if (parts.size() == 5) {
                auto index = util::io::get_value<size_t>(parts[3]);
                if (index + 1 > dbs.size()) {
                    dbs.resize(index + 1);
                }
                if (parts[4] == "prom_id") {
                    auto pos = dbs[index].position;
                    dbs[index] =
                        fixture::get_db_config(util::io::get_value<int>(val));
                    dbs[index].position = pos;
                } else if (parts[4] == "position") {
                    dbs[index].position = util::io::get_value<int>(val);
                }
            }
        };
    mib_parser(query, parse_func);
    /*
     * acq.ctrl.<number>.hw.cfg.eeprom.format
     * acq.ctrl.<number>.hw.cfg.eeprom.revision.minor
     * acq.ctrl.<number>.hw.cfg.eeprom.revision.major
     */
    auto num = std::to_string(controller.number);
    query = {
        "acq.ctrl." + num + ".hw.cfg.eeprom.format",
        "acq.ctrl." + num + ".hw.cfg.eeprom.revision.minor",
        "acq.ctrl." + num + ".hw.cfg.eeprom.revision.major"
    };
    auto hw_func = [this](const std::string& key, const std::string& val) {
        if (key.ends_with("hw.cfg.eeprom.format")) {
            controller.eeprom.format = util::io::get_value<int>(val);
        } else if (key.ends_with("hw.cfg.eeprom.revision.major")) {
            controller.eeprom.major_revision = util::io::get_value<int>(val);
        } else if (key.ends_with("hw.cfg.eeprom.revision.minor")) {
            controller.eeprom.minor_revision = util::io::get_value<int>(val);
        }
    };
    mib_parser(query, hw_func);
    eeprom.dbs = dbs;
    eeprom.process_dbs();
}

void connector::get_mibs(const std::string& mib, mib_values& mibs) {
    mib_query query;
    query.push_back(mib);
    get_mibs(query, mibs);
}

void connector::get_mibs(const mib_query& query, mib_values& mibs) {
    connected_check();
    lock_guard guard(cmd_lock);
    format::json req = { { "query_type", "get" }, { "query", query } };
    auto tid = command_req("mib", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error("acq: connector: mib: response timeout");
    }
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "mib") {
        throw std::runtime_error("acq: connector: mib: invalid response");
    }
    mibs.clear();
    make_mib_values(mibs, resp["mib"]);
}

size_t connector::command_req(const char* cmd, const format::json& data) {
    const auto this_tid = ++cmd_tid;
    const format::json req = {
        { "request", {
                { "version", 0 },
                { "tid", this_tid },
                { "cmd", cmd },
                { "timestamp", timestamp() }
            },
        },
        { cmd, data }
    };
    cmd_in.buffer = req.dump();
    xia_log(log::debug) << "acq: connector: command: req: "
                        << cmd_in.buffer.size() << ' ' << cmd_in.buffer;
    framer.output(buffers, cmdsendq, address(), cmd_port, cmd_in.buffer);
    if (cmdsendq) {
        out.outputq = cmdsendq;
        cmdsendq.flush();
    }
    return this_tid;
}

bool connector::command_resp(format::json& resp) {
    auto have_frame = cmd_in.wait(5000);
    if (!have_frame) {
        return false;
    }
    xia_log(log::debug) << "acq: connector: command: resp: "
                        << cmd_in.buffer.size() << ' ' << cmd_in.buffer;
    resp = format::json::parse(cmd_in.buffer);
    return true;
}

void connector::process_announce(handle buf) {
    auto have_frame = announce_in.process(buf);
    if (have_frame) {
        ++announce_stats.in;
        xia_log(log::debug) << "acq: connector: announce: "
                            << announce_in.buffer;
        auto announcement = format::json::parse(announce_in.buffer);
        if (announcement.contains("announce")) {
            auto& announce = announcement["announce"];
            if (announce.contains("type")) {
                auto& type = announce["type"];
                if (type == "log") {
                    if (announcement.contains("log")) {
                        process_log(announcement["log"]);
                    } else {
                        xia_log(log::warning) << "acq: connector: no log: "
                                              << announcement;
                    }
                } else if (type == "event") {
                    if (announcement.contains("event")) {
                        process_event(announcement["event"]);
                    } else {
                        xia_log(log::warning) << "acq: connector: no event: "
                                              << announcement;
                    }
                } else if (type == "runstats") {
                    if (announcement.contains("runstats")) {
                        process_runstats(announcement["runstats"]);
                    } else {
                        xia_log(log::warning) << "acq: connector: no runstats: "
                                              << announcement;
                    }
                } else {
                    xia_log(log::warning) << "acq: connector: announce: "
                                          << "invalid type: "
                                          << announce;
                }
            } else {
                xia_log(log::warning) << "acq: connector: announce: no type: "
                                      << announce;
            }
        } else {
            xia_log(log::warning) << "acq: connector: invalid announce: "
                                  << announcement;
        }
    }
}

void connector::process_log(format::json& log) {
    log::level level;
    switch (log["level"].get<int>()) {
        case 0:
            level = log::off;
            break;
        case 1:
            level = log::error;
            break;
        case 2:
            level = log::warning;
            break;
        case 3:
        default:
            level = log::info;
            break;
        case 4:
            level = log::debug;
            break;
    }
    std::ostringstream oss;
    oss << "remote: " << controller.id()
        << " (" << log["counter"] << ") "
        << log["datetime"].get<std::string>() << " "
        << log["entry"].get<std::string>();
    xia_log(level) << oss.str();
}

void connector::process_event(format::json& event) {
    const auto& type = event["type"];
    if (event.contains(type)) {
        if (type == "run") {
            process_run_event(event["run"]);
        } else if (type == "param") {
            process_param_event(event["param"]);
        }
    } else {
        xia_log(log::error) << "acq: connector: event: invalid type: " << event;
    }
}

void connector::process_runstats(format::json& jstats) {
    ++run_stats_stats.in;
    if (controller.run_stats_pool.empty()) {
        ++run_stats_stats.no_buffer;
        return;
    }
    auto stats = controller.run_stats_pool.request();
    auto id = jstats["run_id"].get<run::id_type>();
    auto flags = jstats["run_flags"].get<run::flags_type>();
    auto record = jstats["run_index"].get<size_t>();
    stats->clear();
    stats->record = run::record(id, flags, record);
    auto& capture = jstats["capture"];
    if (capture == "skewed") {
        stats->capture = stats::capture_type::skewed;
    } else if (capture == "snapshot") {
        stats->capture = stats::capture_type::snapshot;
    } else {
        stats->capture = stats::capture_type::unknown;
    }
    stats->run_time = jstats["run_time"];
    stats->in_events = jstats["in_events"];
    stats->out_events = jstats["out_events"];
    for (size_t c = 0; c < controller.num_channels; ++c) {
        auto& jchannel = jstats["channels"][c];
        auto& channel = stats->channels[c];
        channel.clear();
        channel.live_time = jchannel["live_time"];
        channel.in_events = jchannel["in_events"];
        channel.out_events = jchannel["out_events"];
        channel.pass_pileup = jchannel["pass_pileup"];
        channel.ftdt = jchannel["ftdt"];
        channel.icr = jchannel["icr"];
        channel.ocr = jchannel["ocr"];
        channel.dead_time = jchannel["dead_time"];
        channel.oor = jchannel["oor"];
    }
    controller.run_stats.push_back(stats);
}

void connector::process_adc(handle buf) {
    auto have_frame = adc_in.process(buf);
    if (have_frame) {
        ++adc_stats.in;
        if (controller.adc_trace_pool.empty()) {
            ++adc_stats.no_buffer;
            return;
        }
        acq::adc::header header;
        auto bs = header.make_bs(adc_in.buffer.data());
        header.extract(bs);
        if (!header.valid_size()) {
            xia_log(log::error) << "acq: connector: adc: invalid header size";
        }
        auto trace = controller.adc_trace_pool.request();
        header.get(*trace);
        const size_t samples =
            (adc_in.buffer.size() - header.size) / sizeof(hw::adc_word);
        trace->data.resize(samples);
        const auto bytes = trace->byte_length();
        std::memcpy(
            trace->data.data(), adc_in.buffer.data() + header.size, bytes);
        controller.adc_traces.push_back(trace);
        xia_log(log::debug) << "acq: connector: adc: run_id=" << trace->record.id
                            << " run_flags=" << trace->record.flags
                            << " run_index=" << trace->record.index
                            << " channel=" << trace->channel
                            << " bits=" << trace->bits
                            << " msps=" << trace->msp
                            << " cps=" << header.cps
                            << " min=" << trace->min
                            << " max=" << trace->max;
        ++adc_stats.out;
    }
}

void connector::process_mca(handle buf) {
    auto have_frame = mca_in.process(buf);
    if (have_frame) {
        ++mca_stats.in;
        if (controller.mca_bins_pool.empty()) {
            ++mca_stats.no_buffer;
            return;
        }
        acq::mca::header header;
        auto bs = header.make_bs(mca_in.buffer.data());
        header.extract(bs);
        if (!header.valid_size()) {
            xia_log(log::error) << "acq: connector: mca: invalid header size";
        }
        auto bins = controller.mca_bins_pool.request();
        header.get(*bins);
        bins->data.resize(header.num_bins);
        const auto bytes = bins->byte_length();
        std::memcpy(
            bins->data.data(), mca_in.buffer.data() + header.size, bytes);
        controller.mca_bins.push_back(bins);
        xia_log(log::debug) << "acq: connector: mca: run_id=" << bins->record.id
                            << " run_flags=" << bins->record.flags
                            << " run_index=" << bins->record.index
                            << " channel=" << bins->channel
                            << " num-bins=" << header.num_bins
                            << " count=" << bins->stats.event_count
                            << " overflow=" << bins->stats.event_overflow
                            << " rate=" << bins->stats.event_rate
                            << " peak-rate=" << bins->stats.event_peak_rate;
        auto& channel = controller.channels[bins->channel];
        acq::channel::channel::lock_guard cguard(channel.lock);
        channel.mca_stats = bins->stats;
    }
}

void connector::process_run_event(format::json& revent) {
    const auto& event = revent["event"];
    auto type = run::get_task_type(revent["task_type"]);
    if (event == "start") {
        auto mode = run::get_task_mode(revent["task_mode"]);
        auto count = revent["count"].get<size_t>();
        auto duration = revent["duration"].get<double>();
        auto period = revent["period"].get<double>();
        run_state_cache.set(type, mode, count, duration, period);
    } else if (event == "end") {
        run_state_cache.end(type);
        switch (type) {
            case run::histograms:
                controller.mca_bins.wake();
                break;
            case run::list_mode:
                controller.list_mode_events.wake();
                disconnect_lm();
                break;
            default:
                break;
        }
    } else {
        xia_log(log::error) << "acq: connector: run: invalid event: " << event;
    }
}

void connector::process_param_event(format::json& pevent) {
    if (pevent["controller"] == controller.number) {
        const pixie::param::id_type id(pevent["id"]);
        auto& par = controller.params.par(id);
        pixie::param::variable_lock_guard vguard(par);
        const auto offset = pevent["offset"].get<size_t>();
        const auto& jvalue = pevent["value"];
        if (par.desc.data.type == param::word_format::word_unsigned ||
            par.desc.data.type == param::word_format::word_network) {
            auto value = jvalue.get<uint64_t>();
            par.set(value, offset, true);
        } else if (par.desc.data.type == param::word_format::word_signed) {
            auto value = jvalue.get<int64_t>();
            par.set(value, offset, true);
        } else if (par.desc.data.type == param::word_format::word_float) {
            auto value = jvalue.get<double>();
            par.set(value, offset, true);
        } else {
            auto value = jvalue.get<std::string>();
            par.set(value, offset, true);
        }
        par.clean(offset);
    }
}

void connector::config_mib_open() {
    /*
     * acq.ctrl.map
     */
    mib_query query = { "acq.ctrl.map" };
    auto map_func = [this](const std::string& key, const std::string& val) {
        if (key == "acq.ctrl.map") {
            util::string::strings map;
            util::string::split(map, val, '.');
            if (map.size() != 3) {
                throw std::runtime_error(
                    "acq: connector: " + caddr.get() +
                    ": invalid controller map: " + val);
            }
            controller.set_id(
                util::io::get_value<int>(map[0]),
                util::io::get_value<int>(map[1]));
        }
    };
    mib_parser(query, map_func);
    /*
     * acq.ctrl.<number>.max-channels
     * acq.ctrl.<number>.num-channels
     * hw.cfg.eeprom.format
     * hw.cfg.eeprom.revision.minor
     * hw.cfg.eeprom.revision.major
     */
    auto num = std::to_string(controller.number);
    query = {
        "acq.ctrl." + num + ".max-channels",
        "acq.ctrl." + num + ".num-channels",
    };
    mib_values answer;
    auto hw_func = [this](const std::string& key, const std::string& val) {
        if (key.ends_with("max-channels")) {
            controller.max_channels = util::io::get_value<int>(val);
        } else if (key.ends_with("num-channels")) {
            controller.num_channels = util::io::get_value<int>(val);
        } else if (key == "hw.cfg.eeprom.format") {
            controller.eeprom.format = util::io::get_value<int>(val);
        } else if (key == "hw.cfg.eeprom.revision.minor") {
            controller.eeprom.major_revision = util::io::get_value<int>(val);
        } else if (key == "hw.cfg.eeprom.revision.major") {
            controller.eeprom.minor_revision = util::io::get_value<int>(val);
        }
    };
    mib_parser(query, hw_func);
}

void connector::config_mib_boot() {
}

void connector::config_mib_hw_cfg() {
    /*
     * hw.cfg
     */
    mib_query query = { "hw.cfg" };
    std::string keybase = "hw.cfg." + std::to_string(controller.number);
    auto add_mib_func =
        [this, &keybase](const std::string& key, const std::string& val) {
            std::string ckey = keybase + key.substr(6);;
            try {
                auto num = util::io::get_value<mib::uinteger>(val);
                mib::add_ro_uint(ckey, num);
            } catch (...) {
                mib::add_ro_str(ckey, val);
            }
            mibs_ro.push_back(ckey);
        };
    mib_parser(query, add_mib_func);
}

void connector::mib_parser(const mib_query& query, mib_parse_func func) {
    mib_values answer;
    get_mibs(query, answer);
    for (auto& mib : answer) {
        const auto& key = std::get<0>(mib);
        const auto& val =  std::get<1>(mib);
        func(key, val);
    }
}

void connector::fetch_value(const std::string& name, param::scope scope) {
    format::json req = {
        { "query_type", "get" },
        { "name", name },
        { "scope",
          scope == param::scope::controller ? "controller" : "channel" },
        { "keys", "address,id,offset,value" }
    };
    xia_log(log::debug) << "connector: fetch_value: " << name;
    auto tid = command_req("param", req);
    format::json resp;
    auto tmo = connector::command_resp(resp);
    if (!tmo) {
        throw std::runtime_error(
            "acq: connector: params: response timeout: get: " + name);
    };
    command_response cresp(resp);
    if (cresp.tid() != tid || cresp.cmd() != "param") {
        throw std::runtime_error(
            "acq: connector: params: invalid response: get" + name);
    }
    set_values(name, scope, resp["param"]);
}

void connector::set_values(
    const std::string& label_, param::scope scope, format::json& param) {
    if (param.contains("children")) {
        for (auto& child : param["children"]) {
            if (child.contains("children")) {
                set_values(label_, scope, child);
            } else {
                set_value(child);
            }
        }
    } else {
        set_value(param);
    }
}

void connector::set_value(format::json& param) {
    if (!param.contains("id")) {
        throw std::runtime_error("acq: connector: set-value: no id");
    }
    param::id_type id(param["id"]);
    auto params = controller.params.get(id);
    auto& par = params->par(id);
    if (!param.contains("value") || !param.contains("offset")) {
        throw std::runtime_error(
            "acq: connector: get: invalid value: " + par.desc.name);
    }
    auto offset = param["offset"].get<size_t>();
    if (offset >= par.desc.data.size) {
        throw std::runtime_error(
            "acq: connector: get: invalid offset: " + par.desc.name +
            ": offset=" + std::to_string(offset));
    }
    auto& val = par.value[offset];
    switch (par.desc.data.type) {
        case param::word_format::word_unsigned:
        case param::word_format::word_network:
            val.value.set(param["value"].get<uint64_t>());
            val.dirty = false;
            break;
        case param::word_format::word_signed:
            val.value.set(param["value"].get<int64_t>());
            val.dirty = false;
            break;
        case param::word_format::word_ieee754:
        case param::word_format::word_float:
            val.value.set(param["value"].get<double>());
            val.dirty = false;
            break;
        case param::word_format::word_string:
            val.value.set(param["value"].get<std::string>());
            val.dirty = false;
            break;
        default:
            break;
    }
}

void connector::get_value(param::variable& par, format::json& params) {
    for (size_t offset = 0; offset < par.value.size(); ++offset) {
        auto& val = par.value[offset];
        if (val.dirty) {
            format::json req;
            req["controller"] = par.controller;
            req["channel"] = par.channel;
            req["id"] = par.id.str();
            req["index"] = par.id.index();
            req["offset"] = offset;
            switch (par.desc.data.type) {
                case param::word_format::word_unsigned:
                case param::word_format::word_network:
                    req["value"] = val.value.get<uint64_t>();
                    break;
                case param::word_format::word_signed:
                    req["value"] = val.value.get<int64_t>();
                    break;
                case param::word_format::word_ieee754:
                case param::word_format::word_float:
                    req["value"] = val.value.get<double>();
                    break;
                case param::word_format::word_string:
                    req["value"] = val.value.get<std::string>();
                    break;
                default:
                    break;
            }
            params.push_back(req);
        }
    }
}

void connector::lm_start(format::json& req) {
    connect_lm();
    std::ostringstream oss;
    oss << controller.get_list_mode_iface()
        << ",port=" << laddr.get_port();
    req["list-mode-iface"] = oss.str();
}

void connector::lm_stop() {
    disconnect_lm();
}

void connector::lm_reader() {
    try {
        list_mode::events_handle events;
        pixie::net::address from;
        while (lm_running && lsock.is_open()) {
            if (!events) {
                events = controller.list_mode_pool.request(50);
                if (!events) {
                    continue;
                }
                events->clear();
            }
            auto r = lsock.read(from, events->at(), events->remaining());
            if (r < 0) {
                xia_log(log::error) << "acq: connector: lm reader: "
                                    << ::strerror_clean(errno);
                lm_running = false;
                continue;
            }
            ++lm_stats.in;
            lm_bytes_stats.in += r;
            events->level += r;
            if (events->remaining() < 574) {
                if (controller.list_mode_pool.empty()) {
                    ++lm_overrun_stats.in;
                    lm_overrun_bytes_stats.in += events->level;
                    events->clear();
                    continue;
                }
                ++lm_stats.out;
                lm_bytes_stats.out += events->level;
                controller.list_mode_events.push_back(events);
                events.reset();
            }
        }
    } catch (std::exception& e) {
        xia_log(log::error) << "acq: connector: lm reader: " << e.what();
    } catch (...) {
        xia_log(log::error) << "acq: connector: lm reader: unhandled exception";
    }
    controller.clear_list_mode_iface();
    lm_running = false;
    lm_finished = true;
}

void connector::create_pool() {
    auto num_buffers =
        pixie::system::config::get("acq.net.buffers").get<size_t>();
    xia_log(log::debug) << "acq: connector: pool: create: num_buffers="
                        << num_buffers;
    buffers.create(num_buffers);
}

bool connector::connected() {
    lock_guard guard(lock);
    return csock.is_open();
}

void connector::connect_tcp() {
    lock_guard guard(lock);
    if (connected()) {
        throw std::runtime_error(
            "acq: connector: tcp already open: " + caddr.get());
    }
    try {
        xia_log(log::info) << "acq: connector: tcp: connect: " << caddr;
        csock.open(cs::net::ip::inet, cs::net::ip::tcp);
        csock.set_option(cs::net::ip::so_rcvbuf, 128 * 1024);
        csock.set_option(cs::net::ip::so_sndbuf, 128 * 1024);
        csock.set_option(cs::net::ip::tcp_nodelay, true);
#if !XIA_PIXIE_WINDOWS
        csock.set_option(cs::net::ip::so_rcvlowat, 1);
#endif /* XIA_PIXIE_WINDOWS */
        csock.connect(caddr);
        auto cso_reader = [this](
            pixie::net::address& from, void* buffer, const size_t len,
            pixie::net::timestamp& timeout) {
            from = csock.remote_addr;
            auto l = csock.read(buffer, len, timeout);
            if (trace_tcp_sock_rx && l > 0) {
                dump_mem(buffer, l, "RX: sock");
            }
            return l;
        };
        auto cso_input = [this]() {
            tcp_input();
        };
        in.framer.rx.attach(cso_reader);
        in.framer.rx.attach(cso_input);
        in.worker.onend = [this](){ rx_end(); };
        in.worker.onerror =
            [this](const std::string& error) { rx_error(error); };
        in.worker.start("tcp.rx." + caddr.get(), 100, 64 * 1024);
        auto cso_write = [this](
            net::address& , const void* buffer, const size_t len,
            net::timestamp& ) {
            if (trace_tcp_sock_tx) {
                dump_mem(buffer, len, "TX: sock");
            }
            csock.write(buffer, len);
            return len;
        };
        out.tx.attach(cso_write);
        out.worker.start("tcp.tx." + caddr.get(), 100, 64 * 1024);
        using namespace std::chrono_literals;
        std::this_thread::sleep_for(20ms);
        in.begin();
        out.begin();
    } catch (...) {
        csock.close();
        throw;
    }
}

void connector::connect_lm() {
    lock_guard guard(lock);
    if (lsock.is_open()) {
        throw std::runtime_error(
            "acq: connector: lm already open: " + laddr.get());
    }
    xia_log(log::info) << "acq: controller: connect lm:" << laddr.get()
                       << ": " << controller.label();
    try {
        lsock.open(cs::net::ip::inet, cs::net::ip::udp);
#if !XIA_PIXIE_WINDOWS
        lsock.set_option(cs::net::ip::so_reuseport, true);
#endif /* XIA_PIXIE_WINDOWS */
        lsock.bind(laddr);
        pixie::thread::attributes attr;
        attr.set_name("acq.ctor.lm." + laddr.get());
        attr.set_rtems_priority(200);
        attr.set_stack_size(16 * 1024);
        lm_running = true;
        lm_worker = pixie::thread::thread(attr, &connector::lm_reader, this);
    } catch (...) {
        lsock.close();
        throw;
    }
}

void connector::disconnect() {
    lock_guard guard(lock);
    if (csock.is_open()) {
        xia_log(log::info) << "acq: controller: disconnect:" << caddr
                           << ": " << controller.label();
    }
    csock.close();
    out.end();
    in.end();
    out.worker.stop();
    in.worker.stop();
    out.tx.attach(nullptr);
    in.framer.rx.attach(rx_receive::receive_framer::receiver::no_reader);
    disconnect_lm();
}

void connector::disconnect_lm() {
    lock_guard guard(lock);
    if (lsock.is_open()) {
      xia_log(log::info) << "acq: controller: disconnect lm:" << laddr.get()
                         << ": " << controller.label();
    }
    lsock.close();
    if (lm_worker.joinable()) {
        lm_worker.join();
    }
}

void connector::connected_check() {
    if (!connected()) {
        throw std::runtime_error(
            "acq: connector: not connected: " + caddr.get());
    }
}

void connector::rx_end() {
    xia_log(log::error) << "acq: controller: rx:" << caddr
                        << ": " << controller.label() << ": end";
    close();
}

void connector::rx_error(const std::string& error) {
    xia_log(log::error) << "acq: controller: rx:" << caddr
                        << ": " << controller.label() << ": " << error;
    close();
}

void connector::tcp_receiver() {
    auto runner = [this]() {
        in.framer.rx.worker();
    };
    util::error::handler(runner);
}

void connector::tcp_input() {
    while (in.framer.inputq) {
        auto buf = in.framer.inputq.pop();
        ++conn_stats.in;
        buf_data bd(buf);
        const auto port = bd.get_port();
        if (trace_tcp_input) {
            std::cout << "RX: " << conn_stats.in << ") level=" << buf->level
                      << " port=" << port
                      << " size=" << bd.get_payload_size()
                      << " first=" << bd.is_first()
                      << " end=" << bd.is_last()
                      << std::endl;
            dump_buf(buf);
        }
        try {
            if (port == cmd_port) {
                ++cmd_stats.in;
                cmd_in.inq.push_back(buf);
            } else if (port == announce_port) {
                process_announce(buf);
            } else if (port == adc_port) {
                process_adc(buf);
            } else if (port == mca_port) {
                process_mca(buf);
            } else {
                conn_stats.dropped++;
            }
        } catch (std::exception& e) {
            xia_log(log::error) << "acq: connector: rx: port=" << port
                                << ' ' << e.what();
        } catch (...) {
            xia_log(log::error) << "acq: connector: rx: port=" << port
                                << ' ' << " unhandled exception";
        }
    }
}

uint64_t connector::timestamp() {
    auto now = util::time::now();
    auto usecs =
        std::chrono::time_point_cast<std::chrono::microseconds>(now);
    auto value =
        std::chrono::duration_cast<std::chrono::microseconds>(
            usecs.time_since_epoch());
    return value.count();
}

void connector::var_change_event(const param::variable& par, size_t offset) {
    xia_log(log::debug) << "connector: var_change: "
                        << par.desc.name << " offset=" << offset;
}

void connector::clear_ro_mibs() {
    std::for_each(
        std::begin(mibs_ro), std::end(mibs_ro),
        [](auto& mib){ mib::remove_if(mib); });
}

void connector::attach_stats_mibs() {
    const std::string base = "net." + controller.mib_base;
    constexpr auto have_in = net::statistics_mib::have_in;
    constexpr auto have_in_dropped = net::statistics_mib::have_in_dropped;
    constexpr auto have_in_no_buffer = net::statistics_mib::have_in_no_buffer;
    constexpr auto have_in_out = net::statistics_mib::have_in_out;
    conn_stats_mib.attach(base + "connector", have_in_dropped);
    cmd_stats_mib.attach(base + "cmd", have_in_out);
    announce_stats_mib.attach(base + "announce", have_in);
    adc_stats_mib.attach(base + "adc", have_in_no_buffer);
    mca_stats_mib.attach(base + "mca", have_in_no_buffer);
    lm_stats_mib.attach(base + "listmode", have_in_out);
    lm_bytes_stats_mib.attach(base + "listmode.bytes", have_in_out);
    lm_overrun_stats_mib.attach(base + "listmode.overrun", have_in);
    lm_overrun_bytes_stats_mib.attach(base + "listmode.overrun.bytes", have_in);
    run_stats_stats_mib.attach(base + "run_stats", have_in_no_buffer);
    lm_psec_stats_mib.attach(base + "listmode.rate", have_in_no_buffer);
    lm_bytes_psec_stats_mib.attach(base + "listmode.bytes.rate", have_in);
}

void connector::detach_stats_mibs() {
    conn_stats_mib.detach();
    cmd_stats_mib.detach();
    announce_stats_mib.detach();
    adc_stats_mib.detach();
    mca_stats_mib.detach();
    lm_stats_mib.detach();
    lm_bytes_stats_mib.detach();
    lm_overrun_stats_mib.detach();
    lm_overrun_bytes_stats_mib.detach();
    run_stats_stats_mib.detach();
}

void connector::oas_lm_stats() {
    lock_guard guard(lock);
    lm_psec_stats.delta(lm_stats, lm_stats_last);
    lm_stats_last = lm_stats;
    lm_bytes_psec_stats.delta(lm_bytes_stats, lm_bytes_stats_last);
    lm_bytes_stats_last = lm_bytes_stats;
}

void connector::once_a_sec_processor() {
    using namespace std::chrono_literals;
    constexpr auto sleep_step = 250ms;
    size_t steps = 1s / sleep_step;
    while (once_a_sec_running) {
        std::this_thread::sleep_for(sleep_step);
        --steps;
        if (steps == 0) {
            steps = 1s / sleep_step;
            oas_lm_stats();
        }
    }
}
};  // namespace connector
};  // namespace acq
};  // namespace pixie
};  // namespace xia
