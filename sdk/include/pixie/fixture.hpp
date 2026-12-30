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

/** @file fixture.hpp
 * @brief Defines a hardware channel fixture
 */

#ifndef PIXIE_FIXTURE_H
#define PIXIE_FIXTURE_H

#include <functional>

#include <pixie/log.hpp>
#include <pixie/hw.hpp>
#include <pixie/param.hpp>
#include <pixie/run.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace controller {
class controller;
}
namespace channel {
struct channel;
using range = std::vector<size_t>;
}
}
/**
 * @brief Collects Pixie-16 specific fixtures information.
 */
namespace fixture {
/**
 * Output handler for actions and tests
 */
template <typename T>
using output = std::function<void(const std::string&, T arg)>;

/**
 * Log level output
 */
using log_output = output<log::level>;

/**
 * @brief Type of fixtures acquisitions support.
 *
 * A acquisition with no fixtures uses mainboard.
 */
enum struct fixture_type {
    unknown,
    connector,
    mainboard,
    DB01,
    DB02,
    DB04,   /* DB04 PCB DB04 parts */
    DB05,   /* DB05 PCB DB05 parts */
    DB06,
    DB07,
    DB08,
    DB10
};

/**
 * @brief The object representing the physical hardware configuration
 *
 * This includes information about the number of channels, and their
 * analog front-end hardware.
 */
struct asm_config {
    /**
     * Channel index.
     */
    int index;

    /*
     * Type of fixture.
     */
    fixture_type fixture;

    /*
     * Analog front end (AFE)
     */
    int adc_bits;
    int adc_msps;
    int adc_clk_div;
    int fpga_clk_mhz;

    /**
     * @brief Maximum size of the histogram data for this channel in words.
     */
    size_t max_histogram_length;

    /**
     * @brief Maximum size of the ADC trace for this channel in words.
     */
    size_t max_adc_trace_length;

    /**
     * @brief maximum number of baselines captured for this channel with the get_baselines
     * control task.
     */
    size_t max_num_baselines;

    asm_config(size_t histogram_size, size_t adc_trace_length,
               size_t num_baselines, int adc_bits, int adc_msps,
               int adc_clk_div, int fpga_clk_mhz);
    asm_config();

    bool operator==(const asm_config& cfg);
    bool operator!=(const asm_config& cfg);

    /**
     * Clear the configuration
     */
    void clear();
};

using asm_configs = std::vector<asm_config>;

/**
 * @brief A daughter board config
 */
struct db_config {
    /*
     * EEPROM data
     */
    int prom_id;    /**< DB PROM ID defined in Steps to Release Spreadsheet */
    int channels;   /**< Number of channels on the DB */
    int position;   /**< Position on the main board, non-zero positive numner */
    int adcs;       /**< Number of ADC devices on the DB */
    int serial_num; /**< Serial number of the DB */

    std::string label;
    size_t index;

    db_config(const int prom_id, const int position);
    db_config(const int prom_id);
    db_config();
};

using db_configs = std::vector<db_config>;

/**
 * @brief An assembly is a part of a system
 *
 * An assembly is a PWA or printed wiring assembly that forms part of
 * a  system. An assembly may be formed by subassemblies. A acquisition owns
 * all assembly fixures and is the root assembly.
 *
 * The things you can do in each event handler will depend on the
 * state of the assembly. For example you cannot use the DSP services
 * in the @ref dsp_loaded handler because the acquisition is still not
 * formally online.
 */
struct assembly;
using assembly_ptr = std::shared_ptr<assembly>;
using assembly_ptrs = std::vector<assembly_ptr>;
struct assembly {
    /**
     * Control tasks are a map of functions
     */
    using acq_controller = acq::controller::controller;
    using control_task = std::function<void(acq_controller&)>;
    using control_tasks = std::map<std::string, control_task>;

    /**
     * Type of fixture.
     */
    fixture_type fixture;

    /**
     *Number of the fixture in the system
     */
    size_t number;

    /**
     * Label of the assembly
     */
    std::string label;

    /**
     * The controller that has the assemblies.
     */
    acq_controller& controller;

    /**
     * The subassemblies this assemable hosts
     */
    assembly_ptrs subassemblies;

    /**
     * Control tasks
     */
    control_tasks ctl_tasks;

    assembly(
        acq_controller& controller, std::string label, fixture_type fixture);
    virtual ~assembly();

    /**
     * Get the MIB path for this assembly
     */
    virtual std::string get_mib_base();

    /**
     * Open the assembly. Called once the acquisition is opened. Do not
     * touch the hardware. There are no channels and no variables.
     */
    virtual void open();

    /**
     * Close the assembly. Called before the acquisition is forced offline and
     * closed.
     */
    virtual void close();

    /**
     * Initialize the acquisition.
     */
    virtual void initialize();

    /**
     * The acquisition is online.
     */
    virtual void online();

    /**
     * The acquisition has been forced online.
     */
    virtual void forced_online();

    /**
     * The acquisition has been forced offline.
     */
    virtual void forced_offline();

    /**
     * The acquisition have been booted and is online.
     */
    virtual void boot();

    /**
     * Erase the parameter set
     */
    virtual void erase_parameters(param::parameter_set& params);

    /**
     * The acquisition values will be erased
     */
    virtual void erase_values();

    /**
     * The acquisition channels will be erased
     */
    virtual void erase_channels();

    /**
     * Initialise the parameter set
     */
    virtual void init_parameters(param::parameter_set& params);

    /**
     * The acquisition values have been initialized
     */
    virtual void init_values();

    /**
     * The acquisition has been initialised, initialise the subassemblies.
     */
    virtual void init_assemblies();

    /**
     * The acquisition channels have been initialized
     */
    virtual void init_channels();

    /**
     * Validate pars by range checking.
     */
    virtual void validate_pars();

    /**
     * Hardware synchronisation
     */
    virtual void sync_hw();

    /**
     * Variable sychronisation
     */
    virtual void sync_vars(const hw::sync_mode sync_mode_);

    /**
     * Run task management and status. Wait returns true for timeouts
     * and 0 msecs means wait forever
     */
    virtual void run_start_count(
        const run::task_type task, const acq::channel::range& range,
        const size_t count, const hw::seconds period);
    virtual void run_start_duration(
        const run::task_type task, const acq::channel::range& range,
        const hw::seconds duration, const hw::seconds period);
    virtual bool run_active(const run::task_type task);
    virtual bool run_active();
    virtual bool run_active_local();
    virtual bool run_wait(const run::task_type task, size_t msecs);
    virtual void run_end(const run::task_type task);
    virtual void run_end();
    virtual void run_end_local();

    /**
     * Get the state of a task
     */
    virtual void run_state(
        const run::task_type task, run::task_mode& mode,
        acq::channel::range& range, size_t& count, hw::seconds& duration,
        hw::seconds& period);

    /**
     * Set or clear a run task event handler
     */
    virtual void run_set_event_handler(
        run::task_type task, run::task::event_handler handler);
    virtual void run_clear_event_handler(run::task_type task);

    /**
     * AFE controls
     */
    virtual void adc_init();
    virtual void set_dacs();

    /**
     * An event
     *
     * Overload if required
     */
    virtual void event(const std::string name);

    /**
     * Set a value.
     *
     * Overload the types required. Integers are all unsigned and the
     * template provides conversion for fixture users only.
     */
    virtual void set(const std::string item, bool value);
    virtual void set(const std::string item, unsigned int value);
    virtual void set(const std::string item, double value);

    /**
     * Get a value.
     *
     * Overload the types required. Integers are all unsigned and the
     * template provides conversion for fixture users only.
     */
    virtual void get(const std::string item, bool& value);
    virtual void get(const std::string item, unsigned int& value);
    virtual void get(const std::string item, double& value);

    /*
     * Tests
     */
    virtual bool has_test(const std::string test);
    virtual void run_test(
        const std::string test, bool& result, log_output& out);

    /**
     * Log label
     */
    virtual std::string log_label() const;
};

/**
 * @brief Make the fixtures handler the controller uses to make its
 * fixtures
 */
using make_assembly = std::function<assembly_ptr(acq::controller::controller&)>;

/**
 * @brief The object representing the channel fixture that is part of
 *        an assembly
 *
 * Channels can be part of the motherboard of a acquisition or they can be on a
 * separate PCB and the acquisition is an assembly of boards or fixtures.
 *
 * The nature of the supported fixtures can vary.
 */
struct channel {
    /**
     * The acquisition's channel that exists on this type of fixture.
     */
    acq::channel::channel& acq_channel;

    /**
     * The hardware configuration.
     */
    assembly& assembly_;

    /**
     * The hardware configuration.
     */
    asm_config config;

    /**
     * The channel's label
     */
    std::string label;

    channel(
        acq::channel::channel& acq_channel, assembly& assembly_,
        const asm_config& config);
    virtual ~channel();

    /**
     * Open the channel fixture. Configure and set up.
     */
    virtual void open();

    /**
     * Close the channel fixture. Called by the default destructor.
     */
    virtual void close();

    /**
     * The channel is online.
     */
    virtual void online();

    /**
     * The channel has been forced online.
     */
    virtual void forced_online();

    /**
     * The channel has been forced offline.
     */
    virtual void forced_offline();

    /**
     * AFE controls
     */
    virtual void set_dac(const hw::value_type value);
    virtual void adjust_offsetdac();

    /**
     * An event
     *
     * Overload if required
     */
    virtual void event(const std::string name);

    /**
     * Set a value.
     *
     * Overload the types required. Integers are all unsigned and the
     * template provides conversion for fixture users only.
     */
    virtual void set(const std::string item, bool value);
    virtual void set(const std::string item, unsigned int value);
    virtual void set(const std::string item, double value);

    /**
     * Get a value.
     *
     * Overload the types required. Integers are all unsigned and the
     * template provides conversion for fixture users only.
     */
    virtual void get(const std::string item, bool& value);
    virtual void get(const std::string item, unsigned int& value);
    virtual void get(const std::string item, double& value);

    /**
     * Integter types
     */
    template<typename T,
             std::enable_if_t<!std::is_same_v<T, bool> &&
                              std::is_integral_v<T> &&
                              std::is_arithmetic_v<T>, bool> = true>
    void set(const std::string item, T value) {
        set(item, static_cast<unsigned int>(value));
    }
    template<typename T,
             std::enable_if_t<!std::is_same_v<T, bool> &&
                              std::is_integral_v<T> &&
                              std::is_arithmetic_v<T>, bool> = true>
    void get(const std::string item, T& value) {
        unsigned int uvalue;
        get(item, uvalue);
        value = static_cast<T>(uvalue);
    }

    /**
     * Get the controller.
     */
    acq::controller::controller& get_controller();
    const acq::controller::controller& get_controller() const;

    /**
     * Log label
     */
    virtual std::string log_label() const;

    /**
     * Get a persistent key for the channel fixture
     */
    const std::string persistent_key(const std::string& item) const;
};

using channel_ptr = std::shared_ptr<channel>;

/**
 * Make a channel fixture given a hardware configuration
 */
channel_ptr make(acq::channel::channel& acq_channel, const asm_config& config);

/**
 * Return the fixture type given a label. The motherboard fixture
 * is not a valid result.
 */
fixture_type get_fixture_type(const std::string label);

/**
 * Return the fixture type label given a fixture.
 */
std::string get_fixture_type_label(const fixture_type fixture);

/**
 * Return the fixture type for given a PROM id.
 */
fixture_type get_fixture_type(const int id);

/**
 * Return the assemble configuration for a given PROM id.
 */
asm_config get_assemble_config(const int prom_id);

/**
 * Return the daughter board configuration for a given PROM id.
 */
db_config get_db_config(const int prom_id);

}  // namespace fixture
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_FIXTURE_H
