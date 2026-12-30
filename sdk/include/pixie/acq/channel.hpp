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

/** @file channel.hpp
 * @brief Defines functions and data structures related to acquisition
 * channel.
 */

#ifndef PIXIE_ACQ_CHANNEL_H
#define PIXIE_ACQ_CHANNEL_H

#include <atomic>
#include <functional>
#include <vector>

#include <pixie/error.hpp>
#include <pixie/fixture.hpp>
#include <pixie/mib.hpp>
#include <pixie/param.hpp>
#include <pixie/run.hpp>

#include <pixie/acq/adc.hpp>
#include <pixie/acq/mca.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace controller {
struct controlller;
}
namespace channel {
/**
 * @brief Defines Channel errors to throw.
 */
struct error : public pixie::error::error {
    using code = pixie::error::code;
    explicit error(
        const int num, const size_t channel, const code type,
        const std::ostringstream& what);
    explicit error(
        const int num, const size_t channel, const code type,
        const std::string& what);
    explicit error(
        const int num, const size_t channel, const code type,
        const char* what);
    virtual void output(std::ostream& out);

private:
    std::string make_what(
        const int num, const size_t channel, const char* what);
};

/**
 * @brief Defines Channel Coefficients C Computation.
 */
struct e_coefficients {
    double C0;
    double C1;
    double Cg;

    e_coefficients();

    void compute(
        size_t filter_clock_mhz, double tau, double digital_gain,
        double energy_risetime);
};

/**
 * @brief Defines a range as a list of channels for an operation.
 */
using range = std::vector<size_t>;

/**
 * @brief Sets the range of all channels to [first, first + size).
 */
void range_set(range& range_, size_t first = 0);

/**
 * @brief A Channel corresponds to a single input on the module's front panel.
 */
struct channel {
    /*
     * Channel lock
     */
    using lock_type = std::recursive_mutex;
    using lock_guard = std::lock_guard<lock_type>;

    using controller_ref = std::reference_wrapper<controller::controller>;

    using mib_rw_atomic_uint64_nodes =
        std::vector<mib::read_write<std::atomic_uint64_t>>;
    using mib_rw_atomic_size_nodes =
        std::vector<mib::read_write<std::atomic_size_t>>;

    /**
     * Number of this channel.
     */
    const int number;

    /**
     * The hardware configuration for the channel.
     */
    fixture::channel_ptr fixture;

    /**
     * The controller this channel is part of.
     */
    controller_ref controller;

    /**
     * Channel parameters and variables.
     */
    param::parameters_ptr params;

    /**
     * ADC trace buffers.
     */
    std::atomic_bool adc_active;

    /**
     * MCA bins buffers.
     */
    std::atomic_bool mca_active;
    std::atomic_bool mca_clear;
    mca::bins_handle mca_bins;
    mca::statistics mca_stats;

    /*
     * E coefficents to compute energy
     */
    e_coefficients e_coeff;

    /**
     * Lock for the channel
     */
    lock_type lock;

    /**
     * @brief Default constructor
     * @param[in] module A channel must be part of a module.
     */
    channel(controller::controller& controller, const int number);
    channel(channel& chan) = delete;
    channel(channel&& chan);
    ~channel() = default;

    /**
     * Get the channel's AFE clocking values.
     */
    size_t get_adc_bits() const;
    size_t get_adc_clk_freq() const;
    size_t get_fippi_clk_freq() const;

    /**
     * Clear the MCA stats is not active.
     */
    void clear_mca_stats();

    /**
     * Get the channel's MIB base. The channel MIB base is based on
     * the controllers's MIB base.
     */
    mib::name_type get_mib_base() const;

    /**
     * MIB control
     */
    void mib_enable();
    void mib_disable();

protected:
    /**
     * MIB
     */
    mib_rw_atomic_size_nodes mibs_asize_rw;
    mib_rw_atomic_uint64_nodes mibs_auint64_rw;
    void mibs_init();
};

/**
 * @brief Defines a type for a vector of channel objects
 */
using channels = std::vector<channel>;
}  // namespace channel
}  // namespace acq
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_CHANNEL_H
