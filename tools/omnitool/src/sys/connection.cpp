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

/**
 * @brief Connector commands
 */

#include <pixie/acq/controller.hpp>
#include <pixie/acq/connector.hpp>
#include <pixie/net.hpp>
#include <pixie/system.hpp>
#include <pixie/utils/io.hpp>

#include <omnitool-sys.hpp>

namespace xia {
namespace omnitool {
namespace sys {
static int device_count;

void connect(command::context& context) {
    auto lm_port_opt = context.cmd.get_option("-L");
    auto addr_opt = context.cmd.get_arg();
    if (lm_port_opt.empty()) {
        lm_port_opt = "11111";
    }
    if (addr_opt.empty()) {
        throw std::runtime_error("connect: no IP adddress provided");
    }
    std::string label = "onmitool";
    xia::pixie::net::address addr = addr_opt;
    xia::pixie::net::address laddr;
    laddr.set_port(lm_port_opt);
    auto ctrl_maker =
        [&addr, &laddr, &label](pixie::acq::controller::controller& ctrl) {
            return std::make_shared<pixie::acq::connector::connector>(
                addr, laddr, ctrl, label);
        };
    auto ctrl = pixie::acq::controller::make(device_count++, ctrl_maker);
    ctrl->open();
    pixie::acq::controller::attach(ctrl);
    ctrl->boot();
}

void connect_comp(command::context& , command::completion& ) {
}

void disconnect(command::context& context) {
    auto id_opt = context.cmd.get_arg();
    if (id_opt.empty()) {
        throw std::runtime_error("connect: no controller id provided");
    }
    auto valid_values = pixie::acq::controller::get_full_id_range();
    auto ids = util::io::get_ids<pixie::acq::controller::id_type>(
        id_opt, valid_values);
    for (auto& id : ids) {
        auto ctrl = pixie::acq::controller::get(id);
        pixie::acq::controller::detach(ctrl);
        ctrl->close();
    }
}

void disconnect_comp(command::context& , command::completion& ) {
}

void boot(command::context& context) {
    auto id_opt = context.cmd.get_arg();
    auto valid_values = pixie::acq::controller::get_full_id_range();
    pixie::acq::controller::id_types ids;
    if (!id_opt.empty()) {
        ids = util::io::get_ids<pixie::acq::controller::id_type>(
            id_opt, valid_values);
    }
    for (auto& id : ids) {
        auto ctrl = pixie::acq::controller::get(id);
        ctrl->boot();
    }
}

void boot_comp(command::context& , command::completion& ) {
}

void show(command::context& context) {
    auto& out = context.opts.out;
    auto id_opt = context.cmd.get_arg();
    auto stats_opt = context.cmd.get_option("-S");
    auto valid_values = pixie::acq::controller::get_full_id_range();
    pixie::acq::controller::id_types ids;
    if (!id_opt.empty()) {
        ids = util::io::get_ids<pixie::acq::controller::id_type>(
            id_opt, valid_values);
    }
    util::io::ostream_guard oguard(out);
    bool show_stats = stats_opt == "true";
    pixie::acq::controller::for_each_func visitor;
    if (show_stats) {
        out << std::left
            << "Id    "
            << "Input     Commands  Announce  ADC       MCA       Dropped   "
            << "LM In     LM Pks    LM Out    LM OPks   LM Ovr    LM OvrPks "
            << "LM Queue  LM Pool"
            << std::endl;
        visitor = [&out](pixie::acq::controller::controller_ptr ctrl) {
            pixie::acq::connector::connector& conn =
                dynamic_cast<pixie::acq::connector::connector&>(*ctrl->fixtures);
            constexpr int wdith = 9;
            out << std::left
                << std::setw(5) << ctrl->id() << ' '
                << std::setw(wdith) << conn.conn_stats.in << ' '
                << std::setw(wdith) << conn.cmd_stats.in << ' '
                << std::setw(wdith) << conn.announce_stats.in << ' '
                << std::setw(wdith) << conn.adc_stats.in << ' '
                << std::setw(wdith) << conn.mca_stats.in << ' '
                << std::setw(wdith) << conn.conn_stats.dropped << ' '
                << std::setw(wdith) << conn.lm_bytes_stats.in << ' '
                << std::setw(wdith) << conn.lm_stats.in << ' '
                << std::setw(wdith) << conn.lm_bytes_stats.out << ' '
                << std::setw(wdith) << conn.lm_stats.out << ' '
                << std::setw(wdith) << conn.lm_overrun_bytes_stats.in << ' '
                << std::setw(wdith) << conn.lm_overrun_stats.in << ' '
                << std::setw(wdith) << ctrl->list_mode_events.count() << ' '
                << std::setw(wdith) << ctrl->list_mode_pool.count()
                << std::endl;
        };

    } else {
        out << std::left
            << "Id    IP              Max Ch Num Ch Open  Online Pars Run"
            << std::endl;
        visitor = [&out](pixie::acq::controller::controller_ptr ctrl) {
            pixie::acq::connector::connector& conn =
                dynamic_cast<pixie::acq::connector::connector&>(*ctrl->fixtures);
            /* std::alphabool does not work with std::setw() with clang */
            const char* alphabool[] = { "false", "true ", "???? " };
            size_t par_size = 0;
            if (ctrl->hardware_accessible()) {
                auto ctrl_params = ctrl->params.get_controller();
                par_size = ctrl_params->pars.size();
            }
            int run_active;
            try {
                run_active = ctrl->run_active() ? 1 : 0;
            } catch (...) {
                run_active = 3;
            }
            out << std::left
                << std::setw(5) << ctrl->id() << ' '
                << std::setw(15) << conn.caddr.get_addr_str() << ' '
                << std::setw(6) << ctrl->num_channels << ' '
                << std::setw(6) << ctrl->max_channels << ' '
                << std::setw(5) << alphabool[ctrl->opened()] << ' '
                << std::setw(6) << alphabool[ctrl->online()] << ' '
                << std::setw(4) << par_size << ' '
                << std::setw(5) << alphabool[run_active]
                << std::endl;
        };
    }
    pixie::acq::controller::for_each(ids, visitor);
}

void show_comp(command::context& , command::completion& ) {
}
} // namespace command
} // namespace omnitool
} // namespace xia
