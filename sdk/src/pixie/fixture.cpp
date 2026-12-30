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

/** @file fixture.cpp
 * @brief Implements per channel hardware specific support for the Pixie-16 acquisitions.
 */

#include <algorithm>
#include <cstring>

#include <pixie/acq/channel.hpp>
#include <pixie/acq/controller.hpp>
#include <pixie/error.hpp>
#include <pixie/log.hpp>
#include <pixie/mib.hpp>
#include <pixie/system.hpp>
#include <pixie/utils/string.hpp>

#include <pixie/fixture.hpp>

namespace xia {
namespace pixie {
namespace fixture {
using error = xia::pixie::error::error;

struct fixture_type_rec {
    const std::string label;
    fixture_type fixture_id;
};

static const std::vector<fixture_type_rec> fixtures = {
    {"unknown", fixture_type::unknown},
    {"connector", fixture_type::connector},
    {"mainboard", fixture_type::mainboard},
    {"DB01", fixture_type::DB01},           {"DB02", fixture_type::DB02},
    {"DB04", fixture_type::DB04},           {"DB05", fixture_type::DB05},
    {"DB06", fixture_type::DB06},           {"DB07", fixture_type::DB07},
    {"DB08", fixture_type::DB08},           {"DB10", fixture_type::DB10}
};

static std::atomic_size_t asm_instance;
static std::atomic_size_t asm_count;

static void create_asm_instance() {
    try {
        mib::add("hw.cfg.asm.count", mib::type::uinteger);
    } catch (...) {
    }
}

asm_config::asm_config(
    size_t histogram_length, size_t adc_trace_length, size_t num_baselines,
    int adc_bits_, int adc_msps_, int adc_clk_div_, int fpga_clk_mhz_)
    : index(-1), fixture(fixture_type::unknown), adc_bits(adc_bits_),
      adc_msps(adc_msps_), adc_clk_div(adc_clk_div_),
      fpga_clk_mhz(fpga_clk_mhz_),
      max_histogram_length(histogram_length),
      max_adc_trace_length(adc_trace_length),
      max_num_baselines(num_baselines) {
}

asm_config::asm_config() {
    clear();
}

bool asm_config::operator==(const asm_config& cfg) {
    return adc_bits == cfg.adc_bits && adc_msps == cfg.adc_msps &&
        adc_clk_div == cfg.adc_clk_div && fpga_clk_mhz == cfg.fpga_clk_mhz;
}

bool asm_config::operator!=(const asm_config& cfg) {
    return !(*this == cfg);
}

void asm_config::clear() {
    fixture = fixture_type::unknown;
    max_histogram_length = 0;
    max_adc_trace_length = 0;
    max_num_baselines = 0;
    adc_bits = 0;
    adc_msps = 0;
    adc_clk_div = 0;
    fpga_clk_mhz = 0;
}

db_config::db_config(const int prom_id_, const int position_)
    : prom_id(prom_id_), channels(0), position(position_), index(0) {
}

db_config::db_config(const int prom_id_)
    : prom_id(prom_id_), channels(0), position(0), index(0) {
}

db_config::db_config()
    : prom_id(-1), channels(0), position(0), index(0) {
}

fixture_type get_fixture_type(const std::string label) {
    for (auto& fixture : fixtures) {
        if (fixture.label == label) {
            return fixture.fixture_id;
        }
    }
    throw error(
        error::code::controller_invalid_operation,
        "invalid fixture label: " + label);
}

std::string get_fixture_type_label(const fixture_type fixture_id) {
    for (auto& fixture : fixtures) {
        if (fixture.fixture_id == fixture_id) {
            return fixture.label;
        }
    }
    throw error(
        error::code::controller_invalid_operation,
        "invalid fixture id: " + std::to_string(static_cast<int>(fixture_id)));
}

fixture_type get_fixture_type(const int id) {
    const std::string db = std::string("fixture.db.id.") + std::to_string(id);
    if (system::config::has(db)) {
        return get_fixture_type(
            system::config::get(db + ".label").get<std::string>());
    }
    throw error(
        error::code::invalid_value,
        "unknown assemble config id: " + std::to_string(id));
}

asm_config get_assemble_config(const int id) {
    auto fixture = get_fixture_type(id);
    const std::string db = std::string("fixture.db.id.") + std::to_string(id);
    int adc_bits = system::config::get(db + ".adc_bits").get<int>();
    int adc_msps = system::config::get(db + ".adc_msps").get<int>();
    int adc_clk_div = system::config::get(db + ".adc_clk_div").get<int>();
    int fpga_clk_mhz = adc_msps / adc_clk_div;
    const std::string db_limits = db + ".limits.";
    const size_t histogram_size =
        system::config::get(
            db_limits + "small_histogram_length").get<size_t>();
    const size_t adc_trace_length =
        system::config::get(
            db_limits + "max_adc_trace_length").get<size_t>();
    const size_t num_baselines =
        system::config::get(
            db_limits + "max_small_num_baselines").get<size_t>();
    asm_config config(
        histogram_size, adc_trace_length, num_baselines,
        adc_bits, adc_msps, adc_clk_div, fpga_clk_mhz);
    config.fixture = fixture;
    return config;
}

db_config get_db_config(const int id) {
    const std::string db = std::string("fixture.db.id.") + std::to_string(id);
    if (system::config::has(db)) {
        db_config config(id);
        config.label = system::config::get(db + ".label").get<std::string>();
        config.channels = system::config::get(db + ".channels").get<int>();
        config.adcs = system::config::get(db + ".adcs").get<int>();
        return config;
    }
    throw error(error::code::invalid_value,
                "invalid db config id: " + std::to_string(id));
}

static void unsupported_op(const std::string what) {
    throw error(error::code::internal_failure, "invalid fixture op: " + what);
}

static void check_ctrl_channels(const assembly::acq_controller& controller) {
    if (controller.channels.empty()) {
        throw error(error::code::internal_failure, "no controller channels");
    }
}

assembly::assembly(
    acq_controller& controller_, std::string label_, fixture_type fixture_)
    : fixture(fixture_), label(label_), controller(controller_) {
    create_asm_instance();
    number = asm_instance++;
    ++asm_count;
    auto instance_mib = mib::find("hw.cfg.asm.count");
    instance_mib.set(asm_count);
    const std::string base = "hw.cfg.asm." + std::to_string(number) + '.';
    mib::add_ro_str(
        base + "fixture", fixture::get_fixture_type_label(fixture));
    mib::add_ro_str(base + "label", label);
}

assembly::~assembly() {
    if (asm_count > 0) {
        --asm_count;
        if (mib::exists("hw.cfg.asm.count")) {
            try {
                auto instance_mib = mib::find("hw.cfg.asm.count");
                instance_mib.set(asm_count);
            } catch (...) {
            }
        }
        const std::string base = "hw.cfg.asm." + std::to_string(number) + '.';
        mib::remove_if(base + "fixture");
        mib::remove_if(base + "label");
        mib::remove_if(base + "controller");
    }
}

std::string assembly::get_mib_base() {
    std::ostringstream oss;
    std::string ll = label;
    util::string::tolower(ll);
    oss << "acq.ctrl" << mib::mibsep << ll << mib::mibsep;
    return oss.str();
}

void assembly::open() {
    const std::string base = "hw.cfg.asm." + std::to_string(number) + '.';
    mib::add_ro_str(base + "controller", controller.id());
    for (auto assembly_ : subassemblies) {
        assembly_->open();
    }
}

void assembly::close() {
    for (auto assembly_ : subassemblies) {
        assembly_->close();
    }
}

void assembly::initialize() {
    check_ctrl_channels(controller);
    for (auto assembly_ : subassemblies) {
        assembly_->initialize();
    }
}

void assembly::online() {
    check_ctrl_channels(controller);
    for (auto assembly_ : subassemblies) {
        assembly_->online();
    }
}

void assembly::forced_online() {
    check_ctrl_channels(controller);
    for (auto assembly_ : subassemblies) {
        assembly_->forced_online();
    }
}

void assembly::forced_offline() {
    check_ctrl_channels(controller);
    for (auto assembly_ : subassemblies) {
        assembly_->forced_offline();
    }
}

void assembly::boot() {
    for (auto assembly_ : subassemblies) {
        assembly_->boot();
    }
}

void assembly::erase_parameters(param::parameter_set& ) {
    /* Do nothing */
}

void assembly::erase_values() {
    check_ctrl_channels(controller);
    for (auto assembly_ :  subassemblies) {
        assembly_->erase_values();
    }
}

void assembly::erase_channels() {
    for (auto assembly_ : subassemblies) {
        assembly_->erase_channels();
    }
}

void assembly::init_parameters(param::parameter_set& ) {
    /* Do nothing */
}

void assembly::init_values() {
    check_ctrl_channels(controller);
    for (auto assembly_ : subassemblies) {
        assembly_->init_values();
    }
}

void assembly::init_assemblies() {
    /*
     * Assume the derived class has overloaded this and created the
     * subassemblies and this is used to then get each subassembly to
     * initialise
     */
    for (auto assembly_ : subassemblies) {
        assembly_->init_assemblies();
    }
}

void assembly::init_channels() {
    for (auto assembly_ : subassemblies) {
        assembly_->init_channels();
    }
}

void assembly::validate_pars() {
    check_ctrl_channels(controller);
    for (auto assembly_ : subassemblies) {
        assembly_->validate_pars();
    }
}

void assembly::sync_hw() {
    check_ctrl_channels(controller);
    for (auto assembly_ : subassemblies) {
        assembly_->sync_hw();
    }
}

void assembly::sync_vars(const hw::sync_mode sync_mode) {
    check_ctrl_channels(controller);
    for (auto assembly_ : subassemblies) {
        assembly_->sync_vars(sync_mode);
    }
}

void assembly::run_start_count(
    const run::task_type , const acq::channel::range& , const size_t ,
    const hw::seconds ) {
    unsupported_op("no run task start count");
}

void assembly::run_start_duration(
    const run::task_type , const acq::channel::range& , const hw::seconds ,
    const hw::seconds ) {
    unsupported_op("no run task start duration");
}

bool assembly::run_active(const run::task_type task) {
    unsupported_op("no run task support" + run::task_label(task));
#if !defined(_MSC_VER)
    return false;
#endif
}

bool assembly::run_active() {
    unsupported_op("no run task active support");
#if !defined(_MSC_VER)
    return false;
#endif
}

bool assembly::run_active_local() {
  return run_active();
}

bool assembly::run_wait(const run::task_type task, size_t ) {
    unsupported_op("no run task support" + run::task_label(task));
#if !defined(_MSC_VER)
    return false;
#endif
}

void assembly::run_end(const run::task_type task) {
    unsupported_op("no run task support" + run::task_label(task));
}

void assembly::run_end() {
    unsupported_op("no run task end support");
}

void assembly::run_end_local() {
    unsupported_op("no local run task end support");
}

void assembly::run_state(
    const run::task_type , run::task_mode& mode, acq::channel::range& range,
    size_t& count, hw::seconds& duration, hw::seconds& period) {
    mode = run::task_mode::off;
    range.clear();
    count = 0;
    duration = hw::forever;
    period = hw::forever;
}

void assembly::run_set_event_handler(
    run::task_type , run::task::event_handler ) {
    unsupported_op("no run task event handler support");
}

void assembly::run_clear_event_handler(run::task_type ) {
}

void assembly::adc_init() {
    for (auto assembly_ : subassemblies) {
        assembly_->adc_init();
    }
}

void assembly::set_dacs() {
    for (auto assembly_ : subassemblies) {
        assembly_->set_dacs();
    }
}

void assembly::event(const std::string name) {
    unsupported_op("no event support: " + name);
}

void assembly::set(const std::string item, bool ) {
    unsupported_op("no set support: bool: " + item);
}

void assembly::set(const std::string item, unsigned int ) {
    unsupported_op("no set support: int: " + item);
}

void assembly::set(const std::string item, double ) {
    unsupported_op("no set support: double: " + item);
}

void assembly::get(const std::string , bool& value) {
    value = false;
}

void assembly::get(const std::string item, unsigned int& ) {
    unsupported_op("no get support: unsigned int: " + item);
}

void assembly::get(const std::string item, double& ) {
    unsupported_op("no get support: double: " + item);
}

bool assembly::has_test(const std::string ) {
    return false;
}

void assembly::run_test(const std::string , bool& , log_output& ) {
    unsupported_op("no test for assembly");
}

std::string assembly::log_label() const {
    return
        std::string("fixture: ") + std::to_string(controller.number) +
        ": " + label + ": ";
}

channel::channel(
    acq::channel::channel& acq_channel_, assembly& assembly__,
    const asm_config& config_)
    : acq_channel(acq_channel_), assembly_(assembly__),
      config(config_), label("mainboard") {
}

channel::~channel() {
    close();
}

void channel::open() {
    /* Do nothing */
}

void channel::close() {
    /* Do nothing */
}

void channel::online() {
}

void channel::forced_online() {
}

void channel::forced_offline() {
}

void channel::set_dac(const hw::value_type ) {
    unsupported_op("no DAC control support");
}

void channel::adjust_offsetdac() {
    unsupported_op("no DAC offset adjust support");
}

void channel::event(const std::string name) {
    unsupported_op("no event support: " + name);
}

void channel::set(const std::string item, bool ) {
    unsupported_op("no set support: bool: " + item);
}

void channel::set(const std::string item, unsigned int ) {
    unsupported_op("no set support: int: " + item);
}

void channel::set(const std::string item, double ) {
    unsupported_op("no set support: double: " + item);
}

void channel::get(const std::string , bool& value) {
    value = false;
}

void channel::get(const std::string item, unsigned int& ) {
    unsupported_op("no get support: unsigned int: " + item);
}

void channel::get(const std::string item, double& ) {
    unsupported_op("no get support: double: " + item);
}

acq::controller::controller& channel::get_controller() {
    return acq_channel.controller;
}

const acq::controller::controller& channel::get_controller() const {
    return acq_channel.controller;
}

std::string channel::log_label() const {
    const auto& controller = get_controller();
    return
        std::string("fixture: ") +
        std::to_string(controller.number) + '.' +
        std::to_string(acq_channel.number) + ": " + label + ": ";
}

const std::string channel::persistent_key(const std::string& item) const {
    return
        "fixture.channel." +
        std::to_string(acq_channel.number) + '.' + label + '.' + item;
}
};  // namespace fixture
};  // namespace pixie
};  // namespace xia
