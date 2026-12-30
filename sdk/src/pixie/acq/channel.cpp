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

/** @file channel.cpp
 * @brief Implements functions and data structures related to an
 * cquisition channel.
 */

#include <cmath>
#include <numeric>

#include <pixie/os_compat.h>

#include <pixie/log.hpp>
#include <pixie/utils/io.hpp>
#include <pixie/utils/numerics.hpp>
#include <pixie/utils/time.hpp>

#include <pixie/acq/channel.hpp>
#include <pixie/acq/controller.hpp>
#include <pixie/acq/task.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace channel {
static std::string channel_label(const int num, const size_t chan) {
    std::ostringstream oss;
    oss << "channel: device=" << num << ",chan=" << chan << ": ";
    return oss.str();
}

error::error(
    const int num, const size_t channel, const code type,
    const std::ostringstream& what)
    : pixie::error::error(type, make_what(num, channel, what.str().c_str())) {
}

error::error(
    const int num, const size_t channel, const code type,
    const std::string& what)
    : pixie::error::error(type, make_what(num, channel, what.c_str())) {
}

error::error(
    const int num, const size_t channel, const code type, const char* what)
    : pixie::error::error(type, make_what(num, channel, what)) {}

void error::output(std::ostream& out) {
    util::io::ostream_guard flags(out);
    out << std::setfill(' ')
        << "error: code=" << std::setw(2) << result() << ' ' << what();
}

std::string error::make_what(
    const int num, const size_t channel, const char* what) {
    std::ostringstream oss;
    oss << channel_label(num, channel) << what;
    return oss.str();
}

e_coefficients::e_coefficients() : C0(0.0), C1(0.0), Cg(0.0) {}

void e_coefficients::compute(
    size_t filter_clock_mhz, double tau, double digital_gain,
    double energy_risetime) {
    constexpr int pow_2_18 = 1 << 18;
    const unsigned int SL =
        static_cast<unsigned int>(energy_risetime * filter_clock_mhz);
    const double dt = 1.0 / filter_clock_mhz;
    const double q = std::exp(-1.0 * dt / tau);
    const double elm = std::exp(-1.0 * dt * SL / tau);
    C0 = (q - 1.0) * elm / (1.0 - elm);
    Cg = 1.0 - q;
    C1 = Cg / (1.0 - elm);
    /* multiply with digital gain */
    C0 = C0 * digital_gain;
    Cg = Cg * digital_gain;
    C1 = C1 * digital_gain;
    /* upshift (*2^18) to have sufficient digits for integer
     * representation [and make positive for FPGA] */
    C0 = C0 * pow_2_18 * -1.0;
    Cg = Cg * pow_2_18;
    C1 = C1 * pow_2_18;
}

void range_set(range& range_, size_t first) {
    std::iota(range_.begin(), range_.end(), first);
}

channel::channel(controller::controller& controller_, const int number_)
    : number(number_), controller(controller_), adc_active(false),
      mca_active(false), mca_clear(false) {
    mibs_init();
}

channel::channel(channel&& orig)
    : number(orig.number), fixture(orig.fixture),
      controller(std::move(orig.controller)),
      params(std::move(orig.params)), adc_active(orig.adc_active.load()),
      mca_active(orig.mca_active.load()), mca_clear(orig.mca_clear.load()),
      mca_bins(orig.mca_bins) {
    orig.fixture.reset();
    orig.params.reset();
    orig.adc_active = false;
    orig.mca_active = false;
    orig.mca_clear = false;
    /* clear the MIB */
    orig.mibs_asize_rw.clear();
    orig.mibs_auint64_rw.clear();
    /* the MIB vars contains references, need to make new */
    mibs_init();
}

size_t channel::get_adc_bits() const {
    if (!fixture) {
        return 0;
    }
    return fixture->config.adc_bits;
}

size_t channel::get_adc_clk_freq() const {
    if (!fixture) {
        return 0;
    }
    return fixture->config.adc_msps;
}

size_t channel::get_fippi_clk_freq() const {
    if (!fixture) {
        return 0;
    }
    return fixture->config.fpga_clk_mhz;
}

void channel::clear_mca_stats() {
    if (!mca_active && !mca_clear) {
        mca_stats.clear();
    }
}

mib::name_type channel::get_mib_base() const {
    controller::controller& ctrl = controller.get();
    return ctrl.mib_base + "chan" + mib::mibsep +
        std::to_string(number) + mib::mibsep;
}

void channel::mib_enable() {
    for (auto& m : mibs_asize_rw) {
        m->enable();
    }
    for (auto& m : mibs_auint64_rw) {
        m->enable();
    }
}

void channel::mib_disable() {
    for (auto& m : mibs_asize_rw) {
        m->disable();
    }
    for (auto& m : mibs_auint64_rw) {
        m->disable();
    }
}

void channel::mibs_init() {
    auto mib_base = get_mib_base();
    mibs_auint64_rw.emplace_back(
        mib_base + "mca.event_count", mca_stats.event_count);
    mibs_auint64_rw.emplace_back(
        mib_base + "mca.event_overflow", mca_stats.event_overflow);
    mibs_auint64_rw.emplace_back(
        mib_base + "mca.event_pileup", mca_stats.event_pileup);
    mibs_asize_rw.emplace_back(
        mib_base + "mca.event_rate", mca_stats.event_rate);
    mibs_asize_rw.emplace_back(
        mib_base + "mca.event_peak_rate", mca_stats.event_peak_rate);
}
}  // namespace channel
}  // namespace acq
}  // namespace pixie
}  // namespace xia
