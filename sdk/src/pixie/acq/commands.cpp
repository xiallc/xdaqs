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
#include <fstream>
#include <iomanip>
#include <regex>

#include <pixie/acq/commands.hpp>
#include <pixie/acq/controller.hpp>
#include <pixie/acq/plot.hpp>
#include <pixie/format.hpp>
#include <pixie/log.hpp>
#include <pixie/utils/io.hpp>
#include <pixie/utils/time.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace commands {

using controller_nums = std::vector<size_t>;
using channel_nums = std::vector<size_t>;

static bool controler_opts(
    command::context& context, controller_nums& ctrl_nums) {
    controller_nums valid_ctrl_nums;
    acq::controller::for_each(
        [&valid_ctrl_nums](acq::controller::controller_ptr controller) {
            valid_ctrl_nums.push_back(controller->number);
        });
    auto ctrl_opt = context.cmd.get_option("-C");
    bool is_all = false;
    if (ctrl_opt.empty()) {
        ctrl_opt = "all";
        is_all = true;
    }
    util::io::get_values_in_set<size_t>(ctrl_nums, ctrl_opt, valid_ctrl_nums);
    return is_all;
}

static void channel_opts(
    command::context& context, controller::controller& controller,
    channel_nums& channel_nums, const char* label) {
    auto channel_opt = context.cmd.get_option("-c");
    if (channel_opt.empty()) {
        channel_opt = "all";
    }
    channel_nums.clear();
    channel_nums =
        util::io::get_values<size_t>(channel_opt, controller.num_channels);
    for (auto channel : channel_nums) {
        if (channel >= controller.num_channels) {
            throw std::runtime_error(
                std::string(label) + ": invalid channel:" +
                std::to_string(channel));
        }
    }
}

static void desc_max_lengths(
    const bool all, const std::regex& match,
    const param::variables& vars, size_t& max_id, size_t& max_name) {
    for (const auto& var : vars) {
        if (all ||  std::regex_search(var.desc.name, match)) {
            max_id = std::max(max_id, var.id.str().length());
            max_name = std::max(max_name, var.desc.name.length());
        }
    }
}

static void var_edit(
    std::ostream& out, const bool all, const std::regex& match,
    param::variables& vars, const std::string& label, size_t max_id_len,
    size_t max_name_len, bool hex, bool id,
    const std::vector<size_t>& offset_nums,
    const util::string::strings& vals) {
    util::io::ostream_guard oguard(out);
    for (auto& var : vars) {
        if (all || std::regex_search(var.desc.name, match)) {
            if (!vals.empty()) {
                size_t val = 0;
                size_t off = 0;
                for (size_t offset = 0; offset < var.value.size(); ++offset) {
                    if (off < offset_nums.size()) {
                        auto offnum = offset_nums[off];
                        if (offnum >= var.value.size()) {
                            throw std::runtime_error(
                                "offset out of range: " + var.desc.name);
                        }
                        if (offset < offnum) {
                            continue;
                        }
                        ++off;
                    }
                    var.set(vals[val], offset);
                    if (val + 1 == vals.size() &&
                        vals.size() > offset_nums.size()) {
                        break;
                    }
                    if (val + 1 < vals.size()) {
                        ++val;
                    }
                    if (off == offset_nums.size() &&
                        vals.size() < offset_nums.size()) {
                        break;
                    }
                    if (val + 1 == off &&
                        vals.size() == offset_nums.size()) {
                        break;
                    }
                }
            }
            char dirty = ' ';
            for (auto& value : var.value) {
                if (value.dirty) {
                    dirty = '*';
                    break;
                }
            }
            out << std::right << std::dec << std::setfill(' ')
                << label
                << std::setw(3) << var.desc.id
                << std::left;
            if (id) {
                out << ' ' << std::setw(max_id_len) << var.id.str();
            }
            out << ' ' << std::setw(max_name_len) << var.desc.name
                << dirty;
            size_t chars = (var.desc.data.word_size / 8) * 2;
            for (size_t v = 0; v < var.value.size(); ++v) {
                /* trigger any read events */
                (void) var.get<uint64_t>(v);
                out << ' ';
                if (hex) {
                    out << std::hex << std::setw(chars);
                }
                out << var.value[v].value;
            }
            out << std::endl;
        }
    }
}

void var_editor(command::context& context) {
    auto& out = context.opts.out;
    auto hex_opt = context.cmd.get_option("-x");
    auto id_opt = context.cmd.get_option("-i");
    auto ctrl_opt = context.cmd.get_option("-C");
    auto chan_opt = context.cmd.get_option("-c");
    auto offset_opt = context.cmd.get_option("-o");
    auto var_opt = context.cmd.get_arg();
    auto val_opt = context.cmd.get_arg();
    const bool hex = hex_opt == "true";
    const bool id = id_opt == "true";
    bool have_ctrls = true;
    if (!var_opt.empty()) {
        if (ctrl_opt.empty()) {
            ctrl_opt = "all";
        }
        if (chan_opt.empty()) {
            chan_opt = "all";
        }
    } else {
        if (ctrl_opt.empty()) {
            have_ctrls = false;
            ctrl_opt = "all";
        }
    }
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    auto offset_nums = util::io::get_values<size_t>(offset_opt, 32);
    std::sort(offset_nums.begin(), offset_nums.end());
    util::string::strings vals;
    if (!val_opt.empty()) {
        util::string::split(vals, val_opt, ',');
    }
    std::regex var_match(var_opt);
    const bool all = var_opt.empty();
    size_t max_name_len = 0;
    size_t max_id_len = 0;
    for (auto ctrl_num : ctrl_nums) {
        auto controller = acq::controller::get(ctrl_num);
        auto ctrl_params = controller->params.get_controller();
        desc_max_lengths(
            all, var_match, ctrl_params->vars, max_id_len, max_name_len);
        desc_max_lengths(
            all, var_match, ctrl_params->pars, max_id_len, max_name_len);
        for (size_t chan = 0; chan < controller->num_channels; ++chan) {
            auto chan_params = controller->params.get_channel(chan);
            desc_max_lengths(
                all, var_match, chan_params->pars, max_id_len,
                max_name_len);
            desc_max_lengths(
                all, var_match, chan_params->vars, max_id_len,
                max_name_len);
        }
    }
    ++max_name_len;
    for (auto ctrl_num : ctrl_nums) {
        auto controller = acq::controller::get(ctrl_num);
        char label[8];
        if (have_ctrls) {
            auto ctrl_params = controller->params.get_controller();
            std::snprintf(
                label, sizeof(label), "C%-2i P ", controller->number);
            var_edit(
                out, all, var_match, ctrl_params->pars, label, max_id_len,
                max_name_len, hex, id, offset_nums, vals);
            std::snprintf(
                label, sizeof(label), "C%-2i V ", controller->number);
            var_edit(
                out, all, var_match, ctrl_params->vars, label, max_id_len,
                max_name_len, hex, id, offset_nums, vals);
        }
        channel_nums chan_nums;
        if (!chan_opt.empty()) {
            channel_opts(context, *controller, chan_nums, "var: edit");
        }
        for (auto chan : chan_nums) {
            auto& channel = controller->channels[chan];
            auto chan_params = controller->params.get_channel(channel.number);
            std::snprintf(label, sizeof(label), "c%-2i P ", channel.number);
            var_edit(
                out, all, var_match, chan_params->pars, label,
                max_id_len, max_name_len, hex, id, offset_nums, vals);
            std::snprintf(label, sizeof(label), "c%-2i V ", channel.number);
            var_edit(
                out, all, var_match, chan_params->vars, label,
                max_id_len, max_name_len, hex, id, offset_nums, vals);
        }
    }
}

void var_editor_comp(command::context& , command::completion& ) {
}

void sync_var(command::context& context) {
    auto& out = context.opts.out;
    auto sync_opt = context.cmd.get_arg();
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    hw::sync_mode sync_mode = hw::sync_mode::to_hw;
    bool to_from = false;
    if (!sync_opt.empty()) {
        if (sync_opt == "to") {
            sync_mode = hw::sync_mode::to_hw;
        } else if (sync_opt == "from") {
            sync_mode = hw::sync_mode::from_hw;
        } else if (sync_opt == "to-from") {
            to_from = true;
        } else {
            throw std::runtime_error("sync: invalid sync mode:" + sync_opt);
        }
    }
    for (auto& ctrl_num : ctrl_nums) {
        auto ctrl = acq::controller::get(ctrl_num);
        if (to_from || sync_mode == hw::sync_mode::to_hw) {
            out << "sync vars: to hardware" << std::endl;
            ctrl->sync_vars(hw::sync_mode::to_hw);
            ctrl->sync_hw();
        }
        if (to_from || sync_mode == hw::sync_mode::from_hw) {
            out << "sync vars: from hardware" << std::endl;
            ctrl->sync_vars(hw::sync_mode::from_hw);
        }
    }
}

void sync_var_comp(command::context& , command::completion& ) {
}

static bool key_exists(YAML::Node& node, std::string key) {
    if (node[key]) {
        return true;
    }
    return false;
}

static bool key_exists(format::json& json, std::string key) {
    return json.contains(key);
}

template <typename T>
static void ctrl_par_loader(
    T& settings, const controller_nums& ctrl_nums,
    const controller_nums& src_ctrl_nums) {
    for (size_t c = 0; c < ctrl_nums.size(); ++c) {
        auto controller = acq::controller::get(ctrl_nums[c]);
        controller->params.snapshot();
        try {
            const std::string ctrl_key =
                "controller_" + std::to_string(src_ctrl_nums[c]);
            if (!key_exists(settings, ctrl_key)) {
                throw std::runtime_error(
                    "param: load: param controller source not" \
                    " found: " + ctrl_key);
            }
            auto ctrl_settings = settings[ctrl_key];
            controller->params.load_settings(ctrl_settings);
            controller->validate_pars();
        } catch (...) {
            std::cout << "parameter load failed" << std::endl;
            controller->params.rollback();
            throw;
        }
    }
}

void par_import(command::context& context) {
    auto& out = context.opts.out;
    auto file_opt = context.cmd.get_arg();
    if (file_opt.empty()) {
        throw std::runtime_error("import: no settings file name");
    }
    if (context.opts.root.empty()) {
        throw std::runtime_error("import: no path for file read");
    }
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    controller_nums src_ctrl_nums;
    auto yaml_opt = context.cmd.get_option("-y");
    const bool yaml_import = yaml_opt == "true";
    auto src_opt = context.cmd.get_option("-s");
    if (src_opt.empty()) {
        src_ctrl_nums = ctrl_nums;
    } else {
        src_ctrl_nums =
            util::io::get_values<size_t>(
                src_opt, acq::controller::num_controllers());
    }
    /* Controller and source controller list sizes need to match */
    if (ctrl_nums.size() != src_ctrl_nums.size()) {
        throw std::runtime_error(
            "param: import variables: controller and source lists" \
            " not the same length");
    }
    out << "Importing " << file_opt << std::endl;
    std::stringstream infile;
    infile << context.opts.root << "/" << file_opt;
    std::ifstream input(infile.str(), std::ios::in | std::ios::binary);
    if (!input) {
        throw std::runtime_error(
            "param: import variables file open: " + file_opt +
            ": " + strerror_clean(errno));
    }
    try {
        if (yaml_import) {
            auto settings = YAML::Load(input);
            ctrl_par_loader(settings, ctrl_nums, src_ctrl_nums);
        } else {
            auto settings = format::json::parse(input);
            ctrl_par_loader(settings, ctrl_nums, src_ctrl_nums);
        }
    } catch (format::json::parse_error& e) {
        std::ostringstream oss;
        oss << "config: " << e.what()
            << ": id:" << e.id;
        input.close();
        throw std::runtime_error(oss.str());
    } catch (YAML::Exception& e) {
        std::ostringstream oss;
        oss << "config: " << e.mark.line + 1
            << ':' << e.mark.column + 1
            << ": " << e.what();
        input.close();
        throw std::runtime_error(oss.str());
    } catch (...) {
        input.close();
        throw;
    }
    input.close();
}

void par_import_comp(command::context& , command::completion& ) {
}

void par_export(command::context& context) {
    auto& out = context.opts.out;
    auto file_opt = context.cmd.get_arg();
    if (file_opt.empty()) {
        throw std::runtime_error("export: no settings file name");
    }
    if (context.opts.root.empty()) {
        throw std::runtime_error("export: no path for file write");
    }
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    out << "Exporting " << file_opt << std::endl;
    std::stringstream outfile;
    outfile << context.opts.root << "/" << file_opt;
    std::ofstream output(
        outfile.str(), std::ios::out | std::ios::binary | std::ios::trunc);
    if (!output) {
        throw std::runtime_error(
            "param: export variables file open: " + file_opt +
            ": " + strerror_clean(errno));
    }
    try {
        format::json settings;
        for (auto& ctrl_num : ctrl_nums) {
            auto controller = acq::controller::get(ctrl_num);
            std::stringstream ctrl_name;
            ctrl_name << "controller_" << controller->number;
            auto& ctrl_settings = settings[ctrl_name.str()];
            controller->params.unload_settings(ctrl_settings);
        }
        output << settings.dump(0) << std::endl;
    } catch (format::json::parse_error& e) {
        output.close();
        std::ostringstream oss;
        oss << "config: " << e.what()
            << ": id:" << e.id;
        throw std::runtime_error(oss.str());
    } catch (...) {
        output.close();
        throw;
    }
    output.close();
}

void par_export_comp(command::context& , command::completion& ) {
}

void par_load(command::context& context) {
    auto& out = context.opts.out;
    auto file_opt = context.cmd.get_arg();
    if (file_opt.empty()) {
        throw std::runtime_error("load: no settings file name");
    }
    if (context.opts.root.empty()) {
        throw std::runtime_error("load: no path for file read");
    }
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    controller_nums src_ctrl_nums;
    auto yaml_opt = context.cmd.get_option("-y");
    const bool yaml_import = yaml_opt == "true";
    auto src_opt = context.cmd.get_option("-s");
    if (src_opt.empty()) {
        src_ctrl_nums = ctrl_nums;
    } else {
        src_ctrl_nums =
            util::io::get_values<size_t>(
                src_opt, acq::controller::num_controllers());
    }
    /* Controller and source controller list sizes need to match */
    if (ctrl_nums.size() != src_ctrl_nums.size()) {
        throw std::runtime_error(
            "param: load variables: controller and source lists" \
            " not the same length");
    }
    out << "Loading " << file_opt << std::endl;
    std::stringstream infile;
    infile << context.opts.root << "/" << file_opt;
    std::ifstream input(infile.str(), std::ios::in | std::ios::binary);
    if (!input) {
        throw std::runtime_error(
            "param: load variables file open: " + file_opt +
            ": " + strerror_clean(errno));
    }
    try {
        if (yaml_import) {
            auto settings = YAML::Load(input);
            ctrl_par_loader(settings, ctrl_nums, src_ctrl_nums);
        } else {
            auto settings = format::json::parse(input);
            ctrl_par_loader(settings, ctrl_nums, src_ctrl_nums);
        }
        for (auto& ctrl_num : ctrl_nums) {
            auto controller = acq::controller::get(ctrl_num);
            controller->sync_vars(hw::sync_mode::to_hw);
        }
        for (auto& ctrl_num : ctrl_nums) {
            auto controller = acq::controller::get(ctrl_num);
            controller->sync_hw();
        }
    } catch (format::json::parse_error& e) {
        std::ostringstream oss;
        oss << "config: " << e.what()
            << ": id:" << e.id;
        input.close();
        throw std::runtime_error(oss.str());
    } catch (YAML::Exception& e) {
        std::ostringstream oss;
        oss << "config: " << e.mark.line + 1
            << ':' << e.mark.column + 1
            << ": " << e.what();
        input.close();
        throw std::runtime_error(oss.str());
    } catch (...) {
        input.close();
        throw;
    }
    input.close();
}

void par_load_comp(command::context& , command::completion& ) {
}

void wfm(command::context& context) {
    auto& out = context.opts.out;
    auto cmd_opt = context.cmd.get_arg();
    auto acquire_opt = context.cmd.get_option("-a");
    auto count_opt = context.cmd.get_option("-n");
    auto period_opt = context.cmd.get_option("-p");
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    channel_nums chan_nums;
    channel_opts(context, *acq::controller::get(), chan_nums, "wfm");
    const bool acquire = acquire_opt == "true";
    for (auto& ctrl_num : ctrl_nums) {
        auto controller = acq::controller::get(ctrl_num);
        if (cmd_opt.empty()) {
            out << "wfm: ";
            if (controller->run_active(run::adc_traces)) {
                out << "running";
            } else {
                out << "stopped";
            }
            out << std::endl;
        } else if (cmd_opt == "start") {
            out << "wfm: starting " << controller->id() << std::endl;
            size_t count = 1;
            double period = 0.01;
            if (!count_opt.empty()) {
                count = util::io::get_value<size_t>(count_opt);
            }
            if (!period_opt.empty()) {
                period = util::io::get_value<double>(period_opt);
            }
            controller->run_traces(chan_nums, count, period);
        } else if (cmd_opt == "stop") {
            out << "wfm: stopping " << controller->id() << std::endl;
            controller->end_traces();
        } else if (cmd_opt == "save") {
            auto name_opt = context.cmd.get_arg();
            if (name_opt.empty()) {
                throw std::runtime_error("wfm: save: no file name");
            }
            if (context.opts.root.empty()) {
                throw std::runtime_error("wfm: save: no path for file write");
            }
            if (controller->adc_traces.empty()) {
                throw std::runtime_error("wfm: save: no waveforms available");
            }
            std::ostringstream name;
            name << context.opts.root << "/" << std::setfill('0')
                 << name_opt << '-' << std::setw(2) << controller->id()
                 << ".csv";
            size_t length = 0;
            std::ofstream csv(name.str(), std::ios::out | std::ios::trunc);
            csv << "bin";
            acq::adc::trace_queue traceq;
            while (controller->adc_traces) {
                auto trace = controller->adc_traces.pop();
                if (length == 0) {
                    length = trace->data.size();
                } else if (length != trace->data.size()) {
                    throw std::runtime_error(
                            "adc-save: adc-trace length mismatch");
                }
                csv << ",Chan" << trace->channel;
                traceq.push_back(trace);
            }
            for (size_t bin = 0; bin < length; ++bin) {
                csv << std::endl << bin;
                for (size_t chan = 0; chan < traceq.count(); chan++) {
                    auto trace = traceq.pop();
                    if (trace) {
                        csv << ',' << trace->data[bin];
                    }
                    traceq.push_back(trace);
                }
            }
            csv << std::endl;
        } else if (cmd_opt == "plot") {
            const size_t wait_period = (chan_nums.size() + 1) * 10;
            acq::plot::write_string_func writer =
                [&out](const std::string& s) { out << s; };
            if (acquire) {
                controller->get_traces(chan_nums);
                hw::wait(wait_period * 1000);
            }
            if (controller->adc_traces.empty()) {
                out << "wfm: no waveforms to plot" << std::endl;
            } else {
                while (controller->adc_traces) {
                    auto trace = controller->adc_traces.pop();
                    auto &channel = controller->channels[trace->channel];
                    if (trace) {
                        out << "Controller: " << controller->id()
                            << " channel: " << channel.number
                            << " (" << trace->channel << ' '
                            << util::time::datetime_iso8601(trace->timestamp)
                            << ')' << std::endl;
                        acq::plot::ascii(trace->data, writer, 70, 25);
                        out << std::endl;
                    }
                }
            }
        } else {
            throw std::runtime_error(
                    "wfm: invalid command: " + cmd_opt);
        }
    }
}

void wfm_comp(command::context& , command::completion& ) {
}

void list_mode(command::context& context) {
    auto& out = context.opts.out;
    auto cmd_opt = context.cmd.get_arg();
    auto lm_iface_opt = context.cmd.get_arg();
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    auto duration_opt = context.cmd.get_option("-d");
    auto file_opt = context.cmd.get_option("-f");
    if (!file_opt.empty() && context.opts.root.empty()) {
        throw std::runtime_error(
            "list mode: file: no path for file write");
    }
    for (auto& ctrl_num : ctrl_nums) {
        auto controller = acq::controller::get(ctrl_num);
        if (cmd_opt.empty()) {
            out << "list mode: ";
            if (controller->run_active(run::list_mode)) {
                out << "running";
            } else {
                out << "stopped";
            }
            const auto& stats = controller->list_mode_stats;
            out << std::dec
                << std::endl
                << "                              Event                     "
                << "                Bins"
                << std::endl
                << " Chan |    Accpeted    Rejected    Overflow      Pileup"
                << "  Mis-Pileup  Mis-Energy  Rate/s  Peak/s "
                << "| Overflow  Requests     Empty"
                << std::endl;
            out << std::string(102, '-') << std::endl
                << "total"
                << std::setw(14) << stats.accepted_count
                << std::setw(12) << stats.reject_count
                << std::setw(12) << stats.event_overflow
                << std::setw(12) << stats.event_pileup
                << std::setw(12) << stats.event_energy_mismatch
                << std::setw(12) << stats.event_pileup_mismatch
                << std::setw(8) << stats.event_rate
                << std::setw(8) << stats.event_peak_rate
                << std::setw(11) << stats.events_overflow
                << std::setw(10) << stats.events_requests
                << std::setw(10) << stats.events_empty
                << std::endl;
        } else if (cmd_opt == "start") {
            out << "list mode: starting " << controller->number << std::endl;
            if (!duration_opt.empty()) {
                auto duration = util::io::get_value<double>(duration_opt);
                controller->run_list_mode(lm_iface_opt, duration);
                /* Saving to a file? */
                if (!file_opt.empty()) {
                    using read_buffer_type = hw::list_mode_events;
                    read_buffer_type read_buffer(64 * 1024);
                    std::filesystem::path name =
                        context.opts.root /
                        std::filesystem::path(
                            file_opt + '-' + controller->id() +".bin");
                    out << "list mode: saving " << controller->id()
                        << ": " << name << std::endl;
                    std::ofstream
                        bin(name.string(),
                            std::ios::out | std::ios::trunc | std::ios::binary);
                    util::time::timepoint update(true);
                    size_t count = 0;
                    std::cout << "Written "
                              << util::io::humanize(count, 3)
                              << " bytes " << std::flush;
                    while (true) {
                        auto events =
                            controller->read_list_mode(read_buffer, 500);
                        if (events == 0) {
                            if (!controller->run_active(run::list_mode)) {
                                break;
                            }
                        }
                        bin.write(
                            reinterpret_cast<char*>(read_buffer.data()),
                            events);
                        count += events;
                        if (update.secs() > 1) {
                            update.restart();
                            std::cout << "\rwritten "
                                      << util::io::humanize(count, 3)
                                      << " bytes " << std::flush;
                        }
                    }
                    bin.close();
                    out << "\rwritten "
                        << util::io::humanize(count, 3) << " bytes to "
                        << name.string() << std::endl;
                }
            } else {
                if (!file_opt.empty()) {
                    throw std::runtime_error(
                        "listmode: saving to a file needs a duration");
                }
                controller->run_list_mode(lm_iface_opt);
            }
        } else if (cmd_opt == "stop") {
            out << "list mode: stopping " << controller->number << std::endl;
            controller->end_list_mode();
        } else if (cmd_opt == "config") {
            out << "List mode configuration:" << std::endl
                << "  format: " << controller->get_list_mode_format()
                << std::endl
                << "  ifaces:" << std::endl;
            util::string::strings strs;
            controller->get_list_mode_ifaces(strs);
            for (const auto& s : strs) {
                out << "    " << s << std::endl;
            }
        } else {
            throw std::runtime_error(
                "list mode: invalid command: " + cmd_opt);
        }
    }
}

void list_mode_comp(command::context& , command::completion& ) {
}

void mca(command::context& context) {
    auto& out = context.opts.out;
    auto cmd_opt = context.cmd.get_arg();
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    auto duration_opt = context.cmd.get_option("-d");
    for (auto& ctrl_num : ctrl_nums) {
        auto controller = acq::controller::get(ctrl_num);
        if (cmd_opt.empty()) {
            out << "mca: ";
            if (controller->run_active(run::list_mode) ||
                controller->run_active(run::histograms)) {
              out << "running";
            } else {
              out << "stopped";
            }
            mca::statistics totals;
            out << std::dec
                << std::endl
                << "                              Event                     "
                << "                Bins"
                << std::endl
                << " Chan |      Counts    Overflow      Pileup  Rate/s  Peak/s"
                << std::endl;
            for (const auto& channel : controller->channels) {
              mca::statistics snapshot = channel.mca_stats;
              out << std::setw(5) << channel.number
                  << std::setw(14) << snapshot.event_count
                  << std::setw(12) << snapshot.event_overflow
                  << std::setw(12) << snapshot.event_pileup
                  << std::setw(8) << snapshot.event_rate
                  << std::setw(8) << snapshot.event_peak_rate
                  << std::endl;
              totals += snapshot;
            }
            out << std::string(90, '-') << std::endl
                << "total"
                << std::setw(14) << totals.event_count
                << std::setw(12) << totals.event_overflow
                << std::setw(12) << totals.event_pileup
                << std::setw(8) << totals.event_rate
                << std::setw(8) << totals.event_peak_rate
                << std::endl;
        } else if (cmd_opt == "start") {
            out << "mca: starting " << controller->number << std::endl;
            double duration = hw::forever;
            if (!duration_opt.empty()) {
                duration = util::io::get_value<double>(duration_opt);
            }
            controller->run_histograms(0, duration, hw::forever);
        } else if (cmd_opt == "stop") {
            out << "mca: stopping " << controller->number << std::endl;
            controller->end_histograms();
        } else if (cmd_opt == "clear") {
            out << "mca: clearing " << controller->number << std::endl;
            for (auto& channel : controller->channels) {
                channel.mca_bins.reset();
                channel.mca_stats.clear();
            }
        } else if (cmd_opt == "save") {
            auto name_opt = context.cmd.get_arg();
            if (name_opt.empty()) {
                throw std::runtime_error("mca: save: no file name");
            }
            if (context.opts.root.empty()) {
                throw std::runtime_error("mca: save: no path for file write");
            }
            if (controller->mca_bins.empty()) {
                throw std::runtime_error("mca: save: no histograms available");
            }
            std::ostringstream name;
            name << context.opts.root << "/" << std::setfill('0')
                 << name_opt << '-' << std::setw(2) << ctrl_num << ".csv";
            out << "mca: saving " << controller->number << ": " << name.str()
                << std::endl;
            std::ofstream csv(name.str(), std::ios::out | std::ios::trunc);
            size_t num_bins = 0;
            csv << "bin";
            xia::pixie::acq::mca::bins_queue cmcas;
            while (!controller->mca_bins.empty()) {
                auto mca = controller->mca_bins.pop();
                if (mca) {
                    if (num_bins == 0) {
                        num_bins = mca->num_bins;
                    }
                    if (num_bins != 0 && num_bins != mca->num_bins) {
                        throw std::runtime_error(
                            "mca: save: MCA bin counts do not match");
                    }
                    csv << ",Chan" << mca->channel;
                }
                cmcas.push_back(mca);
            }
            csv << std::endl;
            for (size_t bin = 0; bin < num_bins; ++bin) {
                csv << bin;
                for (size_t chan = 0; chan < cmcas.count(); chan++) {
                    auto mca = cmcas.pop();
                    if (mca) {
                        csv << ','  << mca->data[bin];
                    }
                    cmcas.push_back(mca);
                }
                csv << std::endl;
            }
        } else {
            throw std::runtime_error(
                "mca: invalid command: " + cmd_opt);
        }
    }
}

void mca_comp(command::context& , command::completion& ) {
}

void stats(command::context& context) {
    auto& out = context.opts.out;
    auto cmd_opt = context.cmd.get_arg();
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    channel_nums chan_nums;
    channel_opts(context, *acq::controller::get(), chan_nums, "stats");
    for (auto& ctrl_num : ctrl_nums) {
        auto controller = acq::controller::get(ctrl_num);
        auto stats = controller->run_stats.pop();
        if (!stats) {
            out << "controller: " << ctrl_num << " - no run stats avalable"
                << std::endl;
            continue;
        }
        if (cmd_opt.empty()) {
            out << std::dec
                << "Controller: " << ctrl_num << std::endl
                << "   Input Events   Output Events    "
                << " Run Time"
                << std::endl
                << std::setw(15) << stats->in_events
                << std::setw(16) << stats->out_events
                << std::setw(13) << stats->run_time
                << std::endl
                << " Chan |   Input Counts  Output Counts   "
                << " Count Time   Pass Pileup "
                << "         FTDT           ICR           OCR"
                << "     Dead Time       OOR"
                << std::endl;
            for (auto chan : chan_nums) {
                out << std::setw(5) << chan << " |"
                    << std::setw(15) << stats->channels[chan].in_events
                    << std::setw(15) << stats->channels[chan].out_events
                    << std::setw(14) << stats->channels[chan].live_time
                    << std::setw(14) << stats->channels[chan].pass_pileup
                    << std::setw(14) << stats->channels[chan].ftdt
                    << std::setw(14) << stats->channels[chan].icr
                    << std::setw(14) << stats->channels[chan].ocr
                    << std::setw(14) << stats->channels[chan].dead_time
                    << std::setw(10) << stats->channels[chan].oor
                    << std::endl;
            }
            out << std::endl;
        } else if (cmd_opt == "get") {
            auto stat_opt = context.cmd.get_arg();
            double value = 0.0;
            if (stat_opt == "pe" || stat_opt == "oe" ||
                stat_opt == "rt" || stat_opt == "tt") {
                if (stat_opt == "pe") {
                    value = static_cast<double>(stats->in_events);
                } else if (stat_opt == "oe") {
                    value = static_cast<double>(stats->out_events);
                } else if (stat_opt == "rt") {
                    value = stats->run_time;
                } else {
                    throw std::runtime_error("invalid stat value: " + stat_opt);
                }
                out << "Controller " << ctrl_num << ": "
                    << stat_opt << " = " << value
                    << std::endl;
            } else {
                for (auto chan : chan_nums) {
                    if (stat_opt == "ic") {
                        value = static_cast<double>(stats->channels[chan].in_events);
                    } else if (stat_opt == "oc") {
                        value = static_cast<double>(stats->channels[chan].out_events);
                    } else if (stat_opt == "ct") {
                        value = stats->channels[chan].live_time;
                    } else if (stat_opt == "pp") {
                        value = static_cast<double>(stats->channels[chan].pass_pileup);
                    } else if (stat_opt == "ftdt") {
                        value = stats->channels[chan].ftdt;
                    } else if (stat_opt == "icr") {
                        value = stats->channels[chan].icr;
                    } else if (stat_opt == "ocr") {
                        value = stats->channels[chan].ocr;
                    } else if (stat_opt == "oor") {
                        value = stats->channels[chan].oor;
                    } else {
                        throw std::runtime_error("invalid stat value: " + stat_opt);
                    }
                    out << "Channel " << chan << ": "
                        << stat_opt << " = " << value
                        << std::endl;
                }
            }
        } else {
                throw std::runtime_error(
                        "stats: invalid command: " + cmd_opt);
        }
    }
}

void stats_comp(command::context& , command::completion& ) {
}

void run(command::context& context) {
    auto& out = context.opts.out;
    auto cmd_opt = context.cmd.get_arg();
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    util::io::ostream_guard oguard(out);
    for (auto& ctrl_num : ctrl_nums) {
        auto controller = acq::controller::get(ctrl_num);
        if (!cmd_opt.empty()) {
            if (cmd_opt == "end") {
                out << controller->label() << ": run end (all tasks)" << std::endl;
                controller->run_end();
                continue;
            }
        }
        bool run_active = controller->run_active();
        out << "Controller: " << controller->id() << ": ";
        if (run_active) {
            out << "ACTIVE";
        } else {
            out << "IDLE";
        }
        const auto tasks = {
            run::adc_traces, run::histograms, run::list_mode
        };
        out << std::endl
            << "Task         Active Mode      Count    Duration Period    Channels"
            << std::endl;
        for (auto task : tasks) {
            bool active;
            run::task_mode mode;
            size_t count;
            channel::range range;
            hw::seconds duration;
            hw::seconds period;
            try {
                active = controller->run_active(task);
                controller->run_state(task, mode, range, count, duration, period);
            } catch (std::exception& e) {
                out << std::setw(11) << run::task_label(task)
                    << " error: " << e.what()
                    << std::endl;
                continue;
            }
            out << std::left << ' '
                << std::setw(12) << run::task_label(task)
                << std::setw(7) << ((char*) (active ? "true" : "false"))
                << std::setw(10) << run::task_mode_label(mode)
                << std::setw(9) << count
                << std::setw(9) << duration
                << std::setw(9) << period;
            char sep = ' ';
            for (auto channel : range) {
                out << sep << channel;
                sep = ',';
            }
            out << std::endl;
        }
    }
}

void run_comp(command::context& , command::completion& ) {
}

void queue(command::context& context) {
    auto& out = context.opts.out;
    auto cmd_opt = context.cmd.get_arg();
    controller_nums ctrl_nums;
    controler_opts(context, ctrl_nums);
    util::io::ostream_guard oguard(out);
    bool paint_header = true;
    for (auto& ctrl_num : ctrl_nums) {
        auto controller = acq::controller::get(ctrl_num);
        if (!cmd_opt.empty()) {
            if (cmd_opt == "flush") {
                /* Should add which queue */
                out << controller->label() << ": flush queues (all queues)"
                    << std::endl;
                controller->flush_queues();
                continue;
            }
        }
        if (paint_header) {
            paint_header = false;
            out << "Ctrl  Run State LM      ADC     MCA     Run Stats"
                << std::endl;
        }
        bool run_active = controller->run_active();
        auto* rstate = run_active ? "ACTIVE" : "IDLE";
        auto pool_empty = [](auto& pool) { return pool.empty() ? 'E' : ' '; };
        out << std::left
            << std::setw(5) << controller->id()
            << ' ' << std::setw(9) << rstate
            << ' ' << pool_empty(controller->list_mode_pool)
            << ' ' << std::setw(5) << controller->list_mode_events.count()
            << ' ' << pool_empty(controller->adc_trace_pool)
            << ' ' << std::setw(5) << controller->adc_traces.count()
            << ' ' << pool_empty(controller->mca_bins_pool)
            << ' ' << std::setw(5) << controller->mca_bins.count()
            << ' ' << pool_empty(controller->run_stats_pool)
            << ' ' << std::setw(5) << controller->run_stats.count()
            << std::endl;
    }
}

void queue_comp(command::context& , command::completion& ) {
}

command_handler_decl(var_editor);
static const command::definition var_editor_cmd = {
    false,
    "Acquisition variables", "/acq/var",
    command_handers(var_editor),
    {"init", "probe"},
    0, 7, 0,
    {command_opt_decl("x"), command_opt_decl("i"), command_opt_arg_decl("C"),
     command_opt_arg_decl("c"), command_opt_arg_decl("o")},
    "[-x] [-i] [-C range] [-c range] [-o range] [name [value]]",
    "Parameter/variable variables (-x:hex, -C:controller(s), -c:channel(s), -o:offset(s))"
};
static command::registar var_editor_register(var_editor_cmd);

command_handler_decl(sync_var);
static const command::definition sync_var_cmd = {
    false,
    "Acquisition variables", "/acq/sync",
    command_handers(sync_var),
    {"init", "probe"},
    0, 4, 0,
    {command_opt_arg_decl("C")},
    "[-C range] [to] [from] [to-from]",
    "Synchronize variables to or from hardware"
};
static command::registar sync_var_register(sync_var_cmd);

command_handler_decl(par_import);
static const command::definition par_import_cmd = {
    false,
    "Acquisition parameter import settings", "/acq/import",
    command_handers(par_import),
    {"init", "probe"},
    1, 4, 0,
    {command_opt_decl("y"), command_opt_arg_decl("C"), command_opt_arg_decl("s")},
    "[-y] [-C range] [-s source]",
    "Import parameter settings from a settings file. Provide a source controller" \
    " to copy parameters from a source controller"
};
static command::registar par_import_register(par_import_cmd);

command_handler_decl(par_export);
static const command::definition par_export_cmd = {
    false,
    "Acquisition parameter settings export", "/acq/export",
    command_handers(par_export),
    {"init", "probe"},
    0, 2, 0,
    {command_opt_arg_decl("C")},
    "[-C range]",
    "Export parameter settings to a settings file"
};
static command::registar par_export_register(par_export_cmd);

command_handler_decl(par_load);
static const command::definition par_load_cmd = {
    false,
    "Acquisition parameter settings load to hardware", "/acq/load",
    command_handers(par_load),
    {"init", "probe"},
    1, 4, 0,
    {command_opt_decl("y"), command_opt_arg_decl("C"), command_opt_arg_decl("s")},
    "[-y] [-C range] [-s source]",
    "Load parameter settings from a settings file to hardware. Provide a source" \
    " controller to copy parameters from a source controller"
};
static command::registar par_load_register(par_load_cmd);

command_handler_decl(wfm);
static const command::definition wfm_cmd = {
    false,
    "Capture ADC trace waveforms", "/acq/wfm",
    command_handers(wfm),
    {"init", "probe"},
    0, 4, 0,
    {command_opt_decl("a"), command_opt_arg_decl("n"),
     command_opt_arg_decl("p"), command_opt_arg_decl("C"),
     command_opt_arg_decl("c")},
    "[-C range] [-c range] [-a] [-n count] [-p period] <start/stop/save/plot>",
    "Start, stop, save, or produce an ASCII plot of a waveform capture"
    " (acquire for plot if '-a' provided)"
};
static command::registar wfm_register(wfm_cmd);

command_handler_decl(list_mode);
static const command::definition list_mode_cmd = {
    false,
    "Capture Listnmode events", "/acq/lm",
    command_handers(list_mode),
    {"init", "probe"},
    0, 2, 0,
    {command_opt_arg_decl("C"), command_opt_arg_decl("d"),
     command_opt_arg_decl("f"), command_opt_arg_decl("s")},
    "[-C range] [-d duration] [-f file] p<start/stop/config>",
    "Start or stop list mode event capture. " \
    "Option -f works with start and duration to save to a file"
};
static command::registar list_mode_register(list_mode_cmd);

command_handler_decl(mca);
static const command::definition mca_cmd = {
    false,
    "Capture MCA histograms", "/acq/mca",
    command_handers(mca),
    {"init", "probe"},
    0, 2, 0,
    {command_opt_arg_decl("C"), command_opt_arg_decl("d")},
    "[-C range] [-d duration] <start/stop/save/clear>",
    "Start, stop, save or clear MCA histogram capture "
};
static command::registar mca_register(mca_cmd);

command_handler_decl(stats);
static const command::definition stats_cmd = {
    false,
    "Report on statistics", "/acq/stats",
    command_handers(stats),
    {"init", "probe"},
    0, 3, 0,
    {command_opt_arg_decl("C"), command_opt_arg_decl("c"),
     command_opt_arg_decl("d"), command_opt_decl("t")},
    "[-C range] [-c range] [-d device] [-t] <get/report> [filename]",
    "Get a statistics value or report"
};
static command::registar stats_register(stats_cmd);

command_handler_decl(run);
static const command::definition run_cmd = {
    false,
    "Report on run tasks", "/acq/run",
    command_handers(run),
    {"init", "probe"},
    0, 3, 0,
    {command_opt_arg_decl("C")},
    "[-C range]",
    "Get the run task status"
};
static command::registar run_register(run_cmd);

command_handler_decl(queue);
static const command::definition queue_cmd = {
    false,
    "Report controller queue counts", "/acq/queue",
    command_handers(queue),
    {"init", "probe"},
    0, 3, 0,
    {command_opt_arg_decl("C")},
    "[-C range]",
    "Get the queue counts"
};
static command::registar queue_register(queue_cmd);

void register_commands() {
    /* empty, here to be a symbols to pull the glabals in */
}
};  // namespace commands
};  // namespace acq
};  // namespace pixie
};  // namespace xia
