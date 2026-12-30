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

/** @file param.cpp
 * @brief Implements functions and data structures related to handling
 *        parameter sets
 */

#include <algorithm>
#include <fstream>
#include <regex>
#include <stdexcept>

#include <pixie/commands.hpp>
#include <pixie/error.hpp>
#include <pixie/format.hpp>
#include <pixie/fw.hpp>
#include <pixie/log.hpp>
#include <pixie/param.hpp>
#include <pixie/utils/io.hpp>

#include <pixie/acq/controller.hpp>

namespace xia {
namespace pixie {
namespace param {

using lock_type = std::mutex;
using lock_guard = std::lock_guard<lock_type>;

/*
 * Copy filters
 */
using copy_filters_type = std::vector<copy_filter>;
using copy_filters_ptr = std::shared_ptr<copy_filters_type>;

/*
 * Parameter feature sets have shared parts. They are exported into ID
 * sets.
 */
struct param_feature_set {
    const size_t index;
    const std::string name;
    descriptions_ptr controller_vars;
    descriptions_ptr controller_pars;
    descriptions_ptr channel_vars;
    descriptions_ptr channel_pars;
    copy_filters_ptr copy_filters;

    param_feature_set(const size_t index, const std::string& name);
    param_feature_set(const param_feature_set& from);
    ~param_feature_set();

    param_feature_set& operator=(const param_feature_set&) = delete;

    bool empty() const;

    const descriptions_ptr get(const id_type::key_type key) const;
    const descriptions_ptr get(const id_type& id) const;

    void create_mibs();
    void create_mibs(const descriptions_ptr descs, const std::string& type);
    void remove_mibs();
    void remove_mibs(const descriptions_ptr descs, const std::string& type);
};

using param_feature_set_ptr = std::unique_ptr<param_feature_set>;
using param_feature_sets = std::vector<param_feature_set_ptr>;

static param_feature_sets feature_sets;
static lock_type feature_sets_lock;

#if KEEPING_FOR_A_POSSIBLE_COMMAND
static param_feature_set& get_feature_set(const size_t index) {
    if (index >= feature_sets.size()) {
    throw error(
        error::code::invalid_value,
        "param: feature-set: get: invalid index: " + std::to_string(index));
    }
    return *feature_sets[index];
}
#endif

static param_feature_set& find_feature_set(const std::string name) {
    for (auto& fs : feature_sets) {
        if (name == fs->name) {
            return *fs;
        }
    }
    throw error(
        error::code::invalid_value,
        "param: feature-set: find: not found: " + name);
}

description& get_desc(const descriptions_ptr descs, const index_type index) {
    return (*descs)[index];
}

static hw::sync_mode hw_sync_mode(sync_mode smode) {
    switch (smode) {
        case sync_mode::none:
            return hw::sync_mode::none;
        case sync_mode::to_hw:
            return hw::sync_mode::to_hw;
        case sync_mode::from_hw:
            return hw::sync_mode::from_hw;
        case sync_mode::to_from_hw:
            return hw::sync_mode::to_from_hw;
        default:
            break;
    }
    throw error(error::code::internal_failure, "invalid sync mode");
}

param_feature_set::param_feature_set(
    const size_t index_, const std::string& name_)
    : index(index_), name(name_) {
    controller_vars = std::make_shared<descriptions>();
    controller_pars = std::make_shared<descriptions>();
    channel_vars = std::make_shared<descriptions>();
    channel_pars = std::make_shared<descriptions>();
    copy_filters = std::make_shared<copy_filters_type>();
}

param_feature_set::~param_feature_set() {
    try {
        remove_mibs();
    } catch (std::exception& e) {
        xia_log(log::error) << "param: feature-set: " << e.what();
    }
}

param_feature_set::param_feature_set(const param_feature_set& from)
    : index(from.index), name(from.name) {
    controller_vars = from.controller_vars;
    controller_pars = from.controller_pars;
    channel_vars = from.channel_vars;
    channel_pars = from.channel_pars;
    copy_filters = from.copy_filters;
}

bool param_feature_set::empty() const {
    return controller_vars->empty() && controller_pars->empty() &&
        channel_vars->empty() && channel_pars->empty();
}

const descriptions_ptr param_feature_set::get(
    const id_type::key_type key) const {
    switch (key) {
        default:
        case id_type::ctrl_var:
            return controller_vars;
        case id_type::ctrl_par:
            return controller_pars;
        case id_type::chan_var:
            return channel_vars;
        case id_type::chan_par:
            return channel_pars;
    }
}

const descriptions_ptr param_feature_set::get(const id_type& id) const {
    return get(id.key);
}

void param_feature_set::create_mibs() {
    create_mibs(controller_vars, "var");
    create_mibs(controller_pars, "par");
    create_mibs(channel_vars, "var");
    create_mibs(channel_pars, "par");
}

void param_feature_set::create_mibs(
    const descriptions_ptr descs, const std::string& type) {
    const mib::name_type base =
      std::string("param") + mib::mibsep + name + mib::mibsep + type + mib::mibsep;
    for (auto desc : *descs) {
        const mib::name_type node_base = base + desc.name + mib::mibsep;
        mib::add_ro_str(node_base + "enable", label(desc.state));
        mib::add_ro_str(node_base + "mode", label(desc.mode));
        mib::add_ro_str(node_base + "scope", label(desc.which));
        mib::add_ro_str(node_base + "sync_mode", label(desc.smode));
        if (!desc.var_name.empty()) {
            mib::add_ro_str(node_base + "var", desc.var_name);
        }
        const mib::name_type data_base =
          node_base + std::string("data") + mib::mibsep;
        mib::add_ro_int(data_base + "size", desc.data.size);
        mib::add_ro_str(data_base + "type", label(desc.data.type));
        mib::add_ro_int(data_base + "word", desc.data.word_size);
        mib::add_ro_int(data_base + "offset", desc.data.offset);
    }
}

void param_feature_set::remove_mibs() {
    remove_mibs(controller_vars, "var");
    remove_mibs(controller_pars, "par");
    remove_mibs(channel_vars, "var");
    remove_mibs(channel_pars, "par");
}

void param_feature_set::remove_mibs(
    const descriptions_ptr descs, const std::string& type) {
    const mib::name_type base =
      std::string("param") + mib::mibsep + name + mib::mibsep + type + mib::mibsep;
    for (auto desc : *descs) {
        const mib::name_type node_base = base + desc.name + mib::mibsep;
        mib::remove_if(node_base + "enable");
        mib::remove_if(node_base + "mode");
        mib::remove_if(node_base + "scope");
        mib::remove_if(node_base + "sync_mode");
        if (!desc.var_name.empty()) {
            mib::remove_if(node_base + "var");
        }
        const mib::name_type data_base =
          node_base + std::string("data") + mib::mibsep;
        mib::remove_if(data_base + "size");
        mib::remove_if(data_base + "type");
        mib::remove_if(data_base + "word");
        mib::remove_if(data_base + "offset");
    }
}

data_type::data_type(
    const word_format type_, const size_t size_, const size_t word_size_,
    const size_t offset_)
    : type(type_), size(size_), word_size(word_size_), offset(offset_) {
    switch (type) {
        case word_format::word_unsigned:
        case word_format::word_signed:
            switch (word_size) {
                case 8:
                case 16:
                case 32:
                case 64:
                    break;
                default:
                    std::ostringstream oss;
                    oss << "param: data: invalid unsigned/signed: " << word_size;
                    throw error(error::code::invalid_value, oss.str());
            }
            break;
        case word_format::word_ieee754:
            if (word_size != 32) {
                std::ostringstream oss;
                oss << "param: data: invalid ieee754: " << word_size;
                throw error(error::code::invalid_value, oss.str());
            }
            break;
        case word_format::word_float:
        case word_format::word_network:
            break;
        case word_format::word_string:
            if (word_size > data_type::max_string) {
                std::ostringstream oss;
                oss << "param: data: invalid string size: " << word_size;
                throw error(error::code::invalid_value, oss.str());
            }
            break;
        case word_format::word_undefined:
        default:
            std::ostringstream oss;
            oss << "param: data: invalid type: " << int(type);
            throw error(error::code::invalid_value, oss.str());
    }
}

bool data_type::operator==(const data_type& rhs) const {
    return type == rhs.type && size == rhs.size && word_size == rhs.word_size
        && offset == rhs.offset;
}
bool data_type::operator!=(const data_type& rhs) const {
    return !(*this == rhs);
}

size_t data_type::bytes() const {
    switch (type) {
        case word_format::word_unsigned:
        case word_format::word_signed:
        case word_format::word_ieee754:
        case word_format::word_network:
            return word_size / 8;
        case word_format::word_float:
            return sizeof(util::data::real);
        case word_format::word_string:
            return word_size;
        default:
            break;
    }
    return 0;
}

void data_type::output(std::ostream& out) const {
    util::io::ostream_guard oguard(out);
    switch (type) {
        case word_format::word_unsigned:
            out << "unsigned";
            break;
        case word_format::word_signed:
            out << "signed  ";
            break;
        case word_format::word_ieee754:
            out << "ieee754 ";
            break;
        case word_format::word_float:
            out << "float   ";
            break;
        case word_format::word_network:
            out << "network ";
            break;
        case word_format::word_string:
            out << "string  ";
            break;
        default:
            out << "??      ";
            break;
    }
    out << ' ' << std::setw(3) << size
        << ' ' << std::setw(3) << word_size
        << ' ' << std::setw(3) << offset;
}

id_type::id_type(
    index_type feature_set_, key_type key_, index_type var_, int channel_)
    : feature_set(feature_set_), key(key_), var(var_), channel(channel_) {
    switch (key) {
        case ctrl_var:
        case ctrl_par:
            if (is_channel()) {
                throw error(
                    error::code::controller_invalid_param,
                    "param: id: controller key has channel: feature-set=" +
                    std::to_string(feature_set) + " var=" +
                    std::to_string(var));
            }
            break;
        case chan_var:
        case chan_par:
            if (!is_channel()) {
                throw error(
                    error::code::controller_invalid_param,
                    "param: id: no channel for channel key: feature-set=" +
                    std::to_string(feature_set) + " var=" +
                    std::to_string(var));
            }
            break;
        default:
            throw error(
                error::code::controller_invalid_param,
                "param: id: invalid key: feature-set=" +
                std::to_string(feature_set) + " var=" + std::to_string(var));
    }
}

id_type::id_type(const std::string& label)
    : feature_set(invalid_id), key(invalid), var(invalid_id), channel(-1) {
    auto pos = label.find_last_of(':');
    if (pos == std::string::npos) {
        throw std::runtime_error("param: id: invalid label: " + label);
    }
    /* + 1 + 2 = colon:key */
    if (label.size() < pos + 1 + 2) {
        throw std::runtime_error("param: id: invalid label: " + label);
    }
    auto& fset = find_feature_set(label.substr(0, pos));
    feature_set = fset.index;
    pos += 1;
    std::string key_type = label.substr(pos, 2);
    if (key_type == "Cv") {
        key = ctrl_var;
    } else if (key_type == "Cp") {
        key = ctrl_par;
    } else if (key_type == "cv") {
        key = chan_var;
    } else if (key_type == "cp") {
        key = chan_par;
    } else {
        throw std::runtime_error("param: id: invalid label: " + label);
    }
    pos += 2;
    /* If a channel we should see [c](index) else (index) for a controller */
    if (key == chan_var || key == chan_par) {
        if (label.size() < pos + 3 || label[pos] != '[') {
            throw std::runtime_error("param: id: invalid label: " + label);
        }
        auto close_sq = label.find(']', pos);
        if (close_sq == std::string::npos) {
            throw std::runtime_error("param: id: invalid label: " + label);
        }
        const auto start = &label[pos + 1];
        const auto end = &label[close_sq];
        auto [p, ec] = std::from_chars(start, end, channel);
        if (p != end) {
            throw std::runtime_error(
                "param: id: invalid label: bad channel: " + label);
        }
        pos = close_sq + 1;
    }
    if (label.size() < pos + 3 || label[pos] != '(' || label.back() != ')') {
        throw std::runtime_error("param: id: invalid label: " + label);
    }
    const auto start = &label[pos + 1];
    const auto end = &label[label.size() - 1];
    auto [p, ec] = std::from_chars(start, end, var);
    if (p != end) {
        throw std::runtime_error(
            "param: id: invalid label: bad index: " + label);
    }
}

id_type::id_type(const id_type& from)
    : feature_set(from.feature_set), key(from.key), var(from.var),
      channel(from.channel) {
}

id_type::id_type()
    : feature_set(invalid_id), key(invalid), var(invalid_id), channel(-1) {
}

id_type& id_type::operator=(const id_type& from) {
    feature_set = from.feature_set;
    key = from.key;
    var = from.var;
    channel = from.channel;
    return *this;
}

scope id_type::get_scope() const {
    scope s;
    switch (key) {
        case ctrl_var:
        case ctrl_par:
        default:
            s = scope::controller;
            break;
        case chan_var:
        case chan_par:
            s = scope::chan;
            break;
    }
    return s;
}

bool id_type::shared() {
    return false;
}

std::string id_type::str() const {
    if (!valid()) {
        return "invalid";
    }
    const char* ks = "";
    switch (key) {
        case ctrl_var:
            ks = "Cv";
            break;
        case ctrl_par:
            ks = "Cp";
            break;
        case chan_var:
            ks = "cv";
            break;
        case chan_par:
            ks = "cp";
            break;
        default:
            break;
    }
    std::string s;
    if (feature_set < feature_sets.size()) {
        s = feature_sets[feature_set]->name;
    } else {
        s = std::to_string(feature_set);
    }
    s += ':';
    s += ks;
    if (is_channel()) {
        s += '[' + std::to_string(channel) + ']';
    }
    s += '(' + std::to_string(var) + ')';
    return s;
}

description::description(
    const index_type id_, const scope which_, const enabledisable state_,
    const rwrowr mode_, const sync_mode smode_, const data_type& data_,
    const std::string var_name_, const std::string name_,
    const std::string desc_, const std::string group_,
    const tags_type tags_, const bit_fields fields_,
    const std::string unit_)
    : id(id_), which(which_), mode(mode_), smode(smode_), state(state_),
      data(data_), var_name(var_name_), name(name_), desc(desc_), group(group_),
      tags(tags_), fields(fields_), unit(unit_), refs(0) {
}

bool description::operator==(const description& rhs) const {
    return which == rhs.which && mode == rhs.mode && smode == rhs.smode &&
        data == rhs.data && var_name == rhs.var_name && name == rhs.name;
}

bool description::operator!=(const description& rhs) const {
    return !(*this == rhs);
}

bool description::enabled() const {
    return state == enable;
}

bool description::readable() const {
    return mode != wr;
}

bool description::writeable() const {
    return mode != ro;
}

bool description::write_once() const {
    return mode == rd_wronce;
}

void description::output(std::ostream& out) const {
    out << name << " (" << id
        << ") " << label(state) << ", " << label(which) <<  ", "
        << label(mode) << ", " << label(smode)
        << " var=";
    if (!var_name.empty()) {
        out <<  var_name;
    } else {
        out << "none";
    }
}

description_handle::description_handle(
    const parameters_ptr params_, const description& desc_)
    : params(params_), desc(desc_) {
}

variable::data::data(type type_)
    : written_once(false), dirty(false), value(type_) {
}

variable::data::data(const variable::data& orig)
    : written_once(orig.written_once), dirty(orig.dirty), value(orig.value) {
}

variable::data& variable::data::operator=(const variable::data& val) {
    written_once = val.written_once;
    dirty = val.dirty;
    value = val.value;
    return *this;
}

bool variable::data::operator==(const variable::data& val) {
    return value == val.value;
}

bool variable::data::operator!=(const variable::data& val) {
    return !(*this == val);
}

variable::variable(
    const description& desc_, const int controller_, const int channel_)
    : desc(desc_), smode(hw_sync_mode(desc_.smode)), controller(controller_),
      channel(channel_), in_event_call(false) {
    value.resize(desc.data.size, get_type(desc.data.type));
    snapshot.resize(desc.data.size, get_type(desc.data.type));
}

variable::variable(variable&& from)
    : desc(from.desc), smode(from.smode), controller(from.controller),
      channel(from.channel), id(from.id), par_var(from.par_var),
      in_event_call(from.in_event_call) {
    value = std::move(from.value);
    snapshot = std::move(from.snapshot);
}

std::string variable::gets(const size_t offset) {
    check(offset);
    auto& val = value[offset];
    lock_guard guard(lock);
    util::data::hint hints;
    hints.set(util::data::hint::fmt_no_quotes);
    dispatch_event(event::get, offset);
    return val.value.get(hints);
}

type variable::get_type() const {
    return get_type(desc.data.type);
}

void variable::insert(event_handler_type handler) {
    lock_guard guard(lock);
    events.emplace_back(handler);
}

void variable::insert_if_empty(event_handler_type handler) {
    lock_guard guard(lock);
    if (events.empty()) {
        events.emplace_back(handler);
    }
}

void variable::insert(change_handler_type handler) {
    lock_guard guard(lock);
    changes.emplace_back(handler);
}

void variable::insert_if_empty(change_handler_type handler) {
    lock_guard guard(lock);
    if (changes.empty()) {
        changes.emplace_back(handler);
    }
}

type variable::get_type(const word_format word_type) {
    switch (word_type) {
        case word_format::word_unsigned:
        case word_format::word_ieee754:
        case word_format::word_network:
            return type::uinteger;
        case word_format::word_signed:
            return type::integer;
        case word_format::word_float:
            return type::real;
        case word_format::word_string:
            return type::string;
        default:
            break;
    }
    throw error(
        error::code::invalid_value, "invalid data type in get_type");
}

void variable::check(size_t offset) {
    if (offset >= value.size()) {
        throw error(
            error::code::invalid_value,
            std::string("param: invalid offset: ") + desc.name +
            ": " + std::to_string(offset));
    }
    if (!desc.enabled()) {
        throw error(
            error::code::controller_param_disabled,
            std::string("param: disabled: ") + desc.name);
    }
}

void variable::check_read_write(size_t offset, size_t size) {
    check(offset);
    bool has_error = false;
    if (desc.data.type == word_format::word_string) {
        if (size > desc.data.bytes()) {
            has_error = true;
        }
    } else if (size < desc.data.bytes()) {
        has_error = true;
    }
    if (has_error) {
        throw error(
            error::code::invalid_value,
            std::string("param: invalid size: ") + desc.name +
            " size=" + std::to_string(size) +
            " bytes=" + std::to_string(desc.data.bytes()));
    }
}

void variable::check_read(size_t offset, size_t size) {
    check_read_write(offset, size);
    if (!desc.readable()) {
        throw error(
            error::code::controller_param_readonly,
            std::string("param: get: write only: ") + desc.name);
    }
}

void variable::check_write(size_t offset, size_t size) {
    check_read_write(offset, size);
    if (!desc.writeable()) {
        throw error(
            error::code::controller_param_readonly,
            std::string("param: set: read only: ") + desc.name);
    }
}

value_guard::value_guard(variable& var_)
    : revert(true), var(var_) {
    variable::lock_guard var_guard(var.lock);
    var.snapshot = var.value;
}

value_guard::~value_guard() {
    if (revert) {
        variable::lock_guard var_guard(var.lock);
        try {
            if (changed()) {
                var.value = var.snapshot;
                revert = false;
                for (size_t offset = 0; offset < var.value.size(); ++offset) {
                    var.dispatch_event(variable::event::set, offset);
                }
            }
        } catch (std::exception& e) {
            xia_log(log::error) << "param: value guard: " << var.desc.name
                                << ": " << e.what();
        } catch (...) {
        }
    }
}

bool value_guard::changed() const {
    variable::lock_guard var_guard(var.lock);
    for (size_t i = 0; i < var.value.size(); ++i) {
        if (var.value[i].value != var.snapshot[i].value) {
            return true;
        }
    }
    return false;
}

copy_filter_var::copy_filter_var(index_type id_, mask_type mask_)
    : id(id_),
      mask(mask_ == 0 ? std::numeric_limits<mask_type>::max() : mask_) {
}

copy_filter::copy_filter(scope which_) : which(which_) {
}

copy_filter::copy_filter() : which(scope::chan) {
}

parameters::parameters() {
}

parameters::~parameters() {
    clear();
}

bool parameters::empty() const {
    return pars.empty() && vars.empty();
}

static void parameters_insert(
    descriptions& descs, const index_type fset_index,
    const id_type::key_type var_key, variables& vars, id_map& ids,
    const int controller, const int channel) {
    for (auto& desc : descs) {
        if (desc.enabled()) {
            if ((desc.which == scope::controller && channel >= 0) ||
                (desc.which == scope::chan && channel < 0)) {
                continue;
            }
            ++desc.refs;
            const auto search = ids.find(desc.name);
            if (search != ids.end()) {
                /* Found, check if a duplicate? Duplicates must match. */
                const auto& existing_desc = vars[search->second.index()].desc;
                if (desc != existing_desc) {
                    throw error(
                        error::code::controller_invalid_param,
                        "param: feature-set: add: mismatched duplicate: " +
                        desc.name);
                }
                continue;
            }
            const auto var_index = vars.size();
            vars.emplace_back(desc, controller, channel);
            vars.back().id = id_type(fset_index, var_key, var_index, channel);
            ids.try_emplace(desc.name, vars.back().id);
        }
    }
}

void parameters::insert(
    const std::string& feature_set, const int controller, bool par_only,
    const int channel) {
    auto& fset = find_feature_set(feature_set);
    if (!par_only) {
        auto& var_descs =
            channel < 0 ? *fset.controller_vars : *fset.channel_vars;
        auto var_key = channel < 0 ? id_type::ctrl_var : id_type::chan_var;
        parameters_insert(
            var_descs, fset.index, var_key, vars, var_ids, controller, channel);
    }
    auto& par_descs =
        channel < 0 ? *fset.controller_pars : *fset.channel_pars;
    auto par_key = channel < 0 ? id_type::ctrl_par : id_type::chan_par;
    parameters_insert(
        par_descs, fset.index, par_key, pars, par_ids, controller, channel);
    if (!par_only) {
        /* resolve any parameter variable references with the list of
           variables */
        for (auto& par : pars) {
            if (!par.desc.var_name.empty()) {
                const auto search = var_ids.find(par.desc.var_name);
                if (search == var_ids.end()) {
                    throw error(
                        error::code::controller_invalid_param,
                        "param: feature-set: par-var: parameter variable "
                        "not found: " + par.desc.var_name);
                }
                par.par_var = search->second;
            }
        }
    }
    if (std::find(
            feature_sets.begin(), feature_sets.end(),
            feature_set) == feature_sets.end()) {
        feature_sets.push_back(std::move(feature_set));
    }
}

void parameters::clear() {
    vars.clear();
    pars.clear();
    var_ids.clear();
    par_ids.clear();
}

bool parameters::contains_var(const std::string& label) {
    return var_ids.find(label) != var_ids.end();
}

id_type parameters::find_var(const std::string& label) {
    return find_var(label.c_str());
}

id_type parameters::find_var(const char* label) {
    id_type id;
    const auto search = var_ids.find(label);
    if (search != var_ids.end()) {
        id = search->second;
    }
    return id;
}

bool parameters::contains_par(const std::string& label) {
    return par_ids.find(label) != par_ids.end();
}

id_type parameters::find_par(const std::string& label) {
    return find_par(label.c_str());
}

id_type parameters::find_par(const char* label) {
    id_type id;
    const auto search = par_ids.find(label);
    if (search != par_ids.end()) {
        id = search->second;
    }
    return id;
}

void parameters::check_var(const id_type& var) {
    if (!var.valid()) {
        throw error(
            error::code::controller_invalid_param,
            "param: check: invalid var id: " + var.str());
    }
    if (var.index() < vars.size()) {
        throw error(
            error::code::controller_invalid_param,
            "params: check: var out of range: " + var.str() +
            " of " + std::to_string(vars.size()));
    }
}

void parameters::check_par(const id_type& par) {
    if (!par.valid()) {
        throw error(
            error::code::controller_invalid_param,
            "params: check: invalid par id: " + par.str());
    }
    if (par.index() < pars.size()) {
        throw error(
            error::code::controller_invalid_param,
            "params: check: par out of range: " + par.str() +
            " of " + std::to_string(pars.size()));
    }
}

void parameters::snapshot_var() {
    for (auto& var : vars) {
        variable::lock_guard var_guard(var.lock);
        var.snapshot = var.value;
    }
}

void parameters::snapshot_par() {
    for (auto& par : pars) {
        variable::lock_guard var_guard(par.lock);
        par.snapshot = par.value;
    }
}

void parameters::rollback_var() {
    for (auto& var : vars) {
        variable::lock_guard var_guard(var.lock);
        var.value = var.snapshot;
    }
    generate_event(vars, variable::event::set);
}

void parameters::rollback_par() {
    for (auto& par : pars) {
        variable::lock_guard var_guard(par.lock);
        par.value = par.snapshot;
    }
    generate_event(pars, variable::event::set);
}

void parameters::generate_event_var(variable::event event) {
    generate_event(vars, event);
}

void parameters::generate_event_par(variable::event event) {
    generate_event(pars, event);
}

parameter_set::parameter_set() {
}

parameter_set::parameter_set(const parameter_set& from)
    : controller(from.controller), channels(from.channels) {
}

parameter_set& parameter_set::operator=(parameter_set& from) {
    lock_guard guard(lock);
    lock_guard from_guard(from.lock);
    controller = from.controller;
    channels = from.channels;
    return *this;
}

parameter_set& parameter_set::operator=(parameter_set&& from) {
    lock_guard guard(lock);
    lock_guard from_guard(from.lock);
    controller = from.controller;
    channels = from.channels;
    from.clear();
    return *this;
}

bool parameter_set::empty() {
    if (controller && !controller->empty()) {
        return false;
    }
    for (auto chan : channels) {
        if (chan && !chan->empty()) {
            return false;
        }
    }
    return true;
}

void parameter_set::insert(
    const std::string& feature_set, const int controller_,
    bool par_only) {
    lock_guard guard(lock);
    if (!controller) {
        controller = std::make_shared<parameters>();
    }
    controller->insert(feature_set, controller_, par_only);
}

void parameter_set::insert(
    const std::string& feature_set, const int controller_, const int channel,
    bool par_only) {
    lock_guard guard(lock);
    if (!valid_channel(channel)) {
        channels.resize(channel + 1);
        for (size_t ch = 0; ch < channels.size(); ++ch) {
            if (!channels[ch]) {
                channels[ch] = std::make_shared<parameters>();
            }
        }
    }
    channels[channel]->insert(feature_set, controller_, par_only, channel);
}

void parameter_set::clear() {
    lock_guard guard(lock);
    controller.reset();
    channels.clear();
}

feature_set_names parameter_set::get_feature_sets() {
    feature_set_names names;
    lock_guard guard(lock);
    if (controller) {
        names = controller->feature_sets;
    }
    for (auto channel : channels) {
        for (auto& name : channel->feature_sets) {
            if (std::find(names.begin(), names.end(), name) == names.end()) {
                names.push_back(name);
            }
        }
    }
    return names;
}

template <typename T>
static T get(YAML::Node node) {
    return node.as<T>();
}

template <typename T>
static T get(format::json json) {
    return json.get<T>();
}

template <typename T>
static void load_var_par_settings(const T& setting, variable& par) {
    if (par.desc.writeable()) {
        const auto size = par.desc.data.size;
        if (size == 1) {
            const auto value = get<std::string>(setting);
            par.set(value);
        } else {
            for (size_t offset = 0; offset < size; ++offset) {
                const auto value = get<std::string>(setting[offset]);
                par.set(value, offset);
            }
        }
    }
}

void parameter_set::load_settings(const format::json& settings) {
    lock_guard guard(lock);
    check_controller("load-settings json");
    for (auto& ji : settings.items()) {
        const auto& name = ji.key();
        if (!name.starts_with("channel_")) {
            auto id = find_par_unprotected(
                name.c_str(), "load-settings: controller");
            load_var_par_settings(settings[name], controller->pars[id.index()]);
        }
    }
    for (size_t chan = 0; chan < channels.size(); ++chan) {
        check_channel(chan, "load-settings-json");
        const std::string key = "channel_" + std::to_string(chan);
        const auto& chan_settings = settings[key];
        for (auto& ji : chan_settings.items()) {
            const auto& name = ji.key();
            auto id = find_par_unprotected(
                name.c_str(), chan, "load-settings: channel");
            load_var_par_settings(
                chan_settings[name], channels[chan]->pars[id.index()]);
        }
    }
}

static void unload_vars(format::json& settings, variables& vars) {
    for (auto& var : vars) {
        const auto offsets = var.value.size();
        if (offsets == 1) {
            settings[var.desc.name] = var.gets();
        } else {
            for (size_t offset = 0; offset < offsets; ++offset) {
                settings[var.desc.name][offset] = var.gets(offset);
            }
        }
    }

}

void parameter_set::unload_settings(format::json& settings) {
    lock_guard guard(lock);
    check_controller("unload-settings");
    unload_vars(settings, controller->pars);
    for (size_t ch = 0; ch < channels.size(); ++ch) {
        if (channels[ch]) {
            auto& chan_settings = settings["channel_" + std::to_string(ch)];
            unload_vars(chan_settings, channels[ch]->pars);
        }
    }
}

void parameter_set::load_settings(const YAML::Node& settings) {
    lock_guard guard(lock);
    check_controller("load-settings-yaml");
    for (auto ni = settings.begin(); ni != settings.end(); ++ni) {
        const auto& name = ni->first.as<std::string>();
        if (!name.starts_with("channel_")) {
            const auto& name_ = ni->first.as<std::string>();
            const auto id = find_par_unprotected(
                name_.c_str(), "load-settings: controller");
            load_var_par_settings(settings[name_], controller->pars[id.index()]);
        }
    }
    for (size_t chan = 0; chan < channels.size(); ++chan) {
        check_channel(chan, "load-settings-yaml");
        const std::string key = "channel_" + std::to_string(chan);
        const auto chan_settings = settings[key];
        for (auto ni = chan_settings.begin();
             ni != chan_settings.end();
             ++ni) {
            const auto& name = ni->first.as<std::string>();
            const auto id = find_par_unprotected(
                name.c_str(), chan, "load-settings: channel");
            load_var_par_settings(
                chan_settings[name], channels[chan]->pars[id.index()]);
        }
    }
}

void parameter_set::snapshot() {
    lock_guard guard(lock);
    check_controller("snapshot-all");
    controller->snapshot_par();
    controller->snapshot_var();
    int ch = 0;
    for (auto& chan : channels) {
        check_channel(ch, "snapshot-all");
        chan->snapshot_par();
        chan->snapshot_var();
        ++ch;
    }
}

void parameter_set::rollback() {
    lock_guard guard(lock);
    check_controller("rollback-all");
    controller->rollback_par();
    controller->rollback_var();
    int ch = 0;
    for (auto& chan : channels) {
        check_channel(ch, "rollback-all");
        chan->rollback_par();
        chan->rollback_var();
        ++ch;
    }
}

void parameter_set::generate_event(variable::event event) {
    check_controller("generate-event");
    controller->generate_event_par(event);
    int ch = 0;
    for (auto channel : channels) {
        check_channel(ch, "generate-event");
        channel->generate_event_par(event);
        ++ch;
    }
    controller->generate_event_var(event);
    for (auto channel : channels) {
        channel->generate_event_var(event);
    }
}

void parameter_set::generate_event_var(variable::event event) {
    check_controller("generate-event-var");
    controller->generate_event_var(event);
    int ch = 0;
    for (auto channel : channels) {
        check_channel(ch, "generate-event-var");
        channel->generate_event_var(event);
        ++ch;
    }
}

void parameter_set::generate_event_par(variable::event event) {
    check_controller("generate-event-par");
    controller->generate_event_par(event);
    int ch = 0;
    for (auto channel : channels) {
        check_channel(ch, "generate-event-var");
        channel->generate_event_par(event);
        ++ch;
    }
}

id_type parameter_set::find_var(const std::string& label, bool raise) {
    return find_var(label.c_str(), raise);
}

id_type parameter_set::find_var(const char* label, bool raise) {
    lock_guard guard(lock);
    return find_var_unprotected(label, "find-var", raise);
}

id_type parameter_set::find_par(const std::string& label, bool raise) {
    return find_par(label.c_str(), raise);
}

id_type parameter_set::find_par(const char* label, bool raise) {
    lock_guard guard(lock);
    return find_par_unprotected(label, "find-par", raise);
}

const description_handle parameter_set::find_var_description(
    const std::string& label) {
    return find_var_description(label.c_str());
}

const description_handle parameter_set::find_var_description(
    const char* label) {
    lock_guard guard(lock);
    check_controller("find-var-description");
    const auto id = find_var_unprotected(label, "find-var-description");
    return description_handle(controller, controller->vars[id.index()].desc);
}

const description_handle parameter_set::find_par_description(
    const std::string& label) {
    return find_par_description(label.c_str());
}

const description_handle parameter_set::find_par_description(
    const char* label) {
    lock_guard guard(lock);
    check_controller("find-par-description");
    const auto id = find_par_unprotected(label, "find-par-description");
    return description_handle(controller, controller->pars[id.index()].desc);
}

void parameter_set::snapshot_var() {
    lock_guard guard(lock);
    check_controller("snapshot-var");
    controller->snapshot_var();
}

void parameter_set::snapshot_par() {
    lock_guard guard(lock);
    check_controller("snapshot-par");
    controller->snapshot_par();
}

void parameter_set::rollback_var() {
    lock_guard guard(lock);
    check_controller("rollback-var");
    controller->rollback_var();
}

void parameter_set::rollback_par() {
    lock_guard guard(lock);
    check_controller("rollback-par");
    controller->rollback_par();
}

size_t parameter_set::num_channels() {
    lock_guard guard(lock);
    return channels.size();
}

id_type parameter_set::find_var(
    const std::string& label, const int channel, bool raise) {
    return find_var(label.c_str(), channel, raise);
}

id_type parameter_set::find_var(
    const char* label, const int channel, bool raise) {
    lock_guard guard(lock);
    if (!check_channel(channel, "find-var", raise)) {
        return id_type();
    }
    return find_var_unprotected(label, channel, "find-var", raise);
}

id_type parameter_set::find_par(
    const std::string& label, const int channel, bool raise) {
    return find_par(label.c_str(), channel, raise);
}

id_type parameter_set::find_par(
    const char* label, const int channel, bool raise) {
    lock_guard guard(lock);
    if (!check_channel(channel, "find-par", raise)) {
        return id_type();
    }
    return find_par_unprotected(label, channel, "find-par", raise);
}

const description_handle parameter_set::find_var_description(
    const std::string& label, const int channel) {
    return find_var_description(label.c_str(), channel);
}

const description_handle parameter_set::find_var_description(
    const char* label, const int channel) {
    lock_guard guard(lock);
    check_channel(channel, "find-var-description");
    const auto id =
        find_var_unprotected(label, channel, "find-var-description");
    return description_handle(
        channels[channel], channels[channel]->vars[id.index()].desc);
}

const description_handle parameter_set::find_par_description(
    const std::string& label, const int channel) {
    return find_par_description(label.c_str(), channel);
}

const description_handle parameter_set::find_par_description(
    const char* label, const int channel) {
    lock_guard guard(lock);
    check_channel(channel, "find-par-description");
    const auto id =
        find_par_unprotected(label, channel, "find-par-description");
    return description_handle(
        channels[channel], channels[channel]->pars[id.index()].desc);
}

void parameter_set::snapshot_var(const int channel) {
    lock_guard guard(lock);
    check_channel(channel, "snapshot-var");
    channels[channel]->snapshot_var();
}

void parameter_set::snapshot_par(const int channel) {
    lock_guard guard(lock);
    check_channel(channel, "snapshot-par");
    channels[channel]->snapshot_par();
}

void parameter_set::rollback_var(const int channel) {
    lock_guard guard(lock);
    check_channel(channel, "rollback-var");
    channels[channel]->rollback_var();
}

void parameter_set::rollback_par(const int channel) {
    lock_guard guard(lock);
    check_channel(channel, "rollback-par");
    channels[channel]->rollback_par();
}

void parameter_set::generate_event_var(
    const int channel, variable::event event) {
    lock_guard guard(lock);
    check_channel(channel, "generate-event-var");
    channels[channel]->generate_event_var(event);
}

void parameter_set::generate_event_par(
    const int channel, variable::event event) {
    lock_guard guard(lock);
    check_channel(channel, "generate-event-par");
    channels[channel]->generate_event_par(event);
}

index_type parameter_set::map_control_par_to_var(const id_type& par) {
    lock_guard guard(lock);
    check_controller("map-control-par-to-var");
    controller->check_par(par);
    return controller->pars[par.index()].par_var;
}

id_type parameter_set::find_var_unprotected(
    const char* label, const char* msg, bool raise) {
    check_controller(msg);
    const auto id = controller->find_var(label);
    if (!id.valid() && raise) {
        throw error(
            error::code::controller_invalid_param,
            std::string("param: ") + msg + ": not found: " + label);
    }
    return id;
}

id_type parameter_set::find_par_unprotected(
    const char* label, const char* msg, bool raise) {
    check_controller(msg);
    const auto id = controller->find_par(label);
    if (!id.valid() && raise) {
        throw error(
            error::code::controller_invalid_param,
            std::string("param: ") + msg + ": not found: " + label);
    }
    return id;
}

id_type parameter_set::find_var_unprotected(
    const char* label, const int channel, const char* msg, bool raise) {
    check_channel(channel, msg, raise);
    const auto id = channels[channel]->find_var(label);
    if (!id.valid() && raise) {
        throw error(
            error::code::controller_invalid_param,
            std::string("param: ") + msg + ": channel=" +
            std::to_string(channel) + ": not found: " + label);
    }
    return id;
}

id_type parameter_set::find_par_unprotected(
    const char* label, const int channel, const char* msg, bool raise) {
    check_channel(channel, msg, raise);
    const auto id = channels[channel]->find_par(label);
    if (!id.valid() && raise) {
        throw error(
            error::code::controller_invalid_param,
            std::string("param: ") + msg + ": channel=" +
            std::to_string(channel) + ": not found: " + label);
    }
    return id;
}

bool parameter_set::valid_channel(const int channel) {
    return static_cast<size_t>(channel) < channels.size();
}

bool parameter_set::check_controller(const char* msg, bool raise) {
    if (!controller) {
        if (raise) {
            throw error(
                error::code::invalid_value,
                std::string("param: ") + msg + ": no controller");
        }
        return false;
    }
    return true;
}

bool parameter_set::check_channel(
    const int channel, const char* msg, bool raise) {
    if (!valid_channel(channel) || !channels[channel]) {
        if (raise) {
            throw error(
                error::code::invalid_value,
                std::string("param: ") + msg + ": invalid channel: " +
                std::to_string(channel));
        }
        return false;
    }
    return true;
}

void clear() {
    feature_sets.clear();
}

bool have_feature_set() {
    for (const auto& fset : feature_sets) {
        if (!fset->empty()) {
            return true;
        }
    }
    return false;
}

bool have_feature_set(const std::string& name) {
    for (const auto& fset : feature_sets) {
        if (fset->name == name) {
            return !fset->empty();
        }
    }
    return false;
}

static void check_field(
    const std::string& name, const YAML::Node& node, const char* field) {
    if (!node[field]) {
        throw error(
            error::code::invalid_value,
            std::string("param: feature-set: missing field: ") + name + ": " +
            field);
    }
}

static void check_field(
    const std::string& name, const format::json& node, const char* field) {
    if (!node.contains(field)) {
        throw error(
            error::code::invalid_value,
            std::string("param: feature-set: missing field: ") + name + ": " +
            field);
    }
}

static rwrowr parse_rwrowr(const std::string& name, const std::string& val) {
    rwrowr mode;
    if (val == "rw") {
        mode = rwrowr::rw;
    } else if (val == "ro") {
        mode = rwrowr::ro;
    } else if (val == "wr") {
        mode = rwrowr::wr;
    } else if (val == "rd_wronce") {
        mode = rwrowr::rd_wronce;
    } else {
        throw error(
            error::code::invalid_value,
            std::string("param: feature-set: invalid read/write mode: ") +
            name + ": " + val);
    }
    return mode;
}

static sync_mode parse_sync_mode(
    const std::string& name, const std::string& val) {
    sync_mode smode;
    if (val == "none") {
        smode = sync_mode::none;
    } else if (val == "to-hardware") {
        smode = sync_mode::to_hw;
    } else if (val == "from-hardware") {
        smode = sync_mode::from_hw;
    } else if (val == "to-from-hardware") {
        smode = sync_mode::to_from_hw;
    } else {
        throw error(
            error::code::invalid_value,
            std::string("param: feature-set: invalid sync mode: ") +
            name + ": " + val);
    }
    return smode;
}

static scope parse_scope(const std::string& name, const std::string& val) {
    scope which;
    if (val == "controller") {
        which = scope::controller;
    } else if (val == "channel") {
        which = scope::chan;
    } else {
        throw error(
            error::code::invalid_value,
            std::string("param: feature-set: invalid scope: ") +
            name + ": " + val);
    }
    return which;
}

static word_format parse_word_type(
    const std::string& name, const std::string& val) {
    word_format word_type;
    if (val == "unsigned") {
        word_type = word_format::word_unsigned;
    } else if (val == "signed") {
        word_type = word_format::word_signed;
    } else if (val == "ieee754") {
        word_type = word_format::word_ieee754;
    } else if (val == "float") {
        word_type = word_format::word_float;
    } else if (val == "network") {
        word_type = word_format::word_network;
    } else if (val == "string") {
        word_type = word_format::word_string;
    } else {
        throw error(
            error::code::invalid_value,
            std::string("param: feature-set: invalid data type: ") +
            name + ": " + val);
    }
    return word_type;
}

static void parse_descriptions(
    const YAML::Node& node, descriptions& controller_desc,
    descriptions& channel_desc, bool has_sync) {
    for (auto ni = node.begin(); ni != node.end(); ++ni) {
        auto name = ni->first.as<std::string>();
        auto var = node[name];
        check_field(name, var, "enable");
        check_field(name, var, "mode");
        check_field(name, var, "scope");
        check_field(name, var, "data");
        if (has_sync) {
            check_field(name, var, "sync");
        }
        std::string val;
        enabledisable state;
        if (var["enable"].as<bool>()) {
            state = enabledisable::enable;
        } else {
            state = enabledisable::disable;
        }
        val = var["mode"].as<std::string>();
        auto mode = parse_rwrowr(name, val);
        val = var["scope"].as<std::string>();
        scope which = parse_scope(name, val);
        sync_mode smode = sync_mode::none;
        if (has_sync) {
            val = var["sync"].as<std::string>();
            smode = parse_sync_mode(name, val);
        }
        check_field(name, var, "data");
        auto data = var["data"];
        check_field(name, data, "size");
        check_field(name, data, "type");
        check_field(name, data, "word");
        check_field(name, data, "offset");
        val = data["type"].as<std::string>();
        word_format word_type = parse_word_type(name, val);
        size_t size = data["size"].as<size_t>();
        if (size == 0) {
            throw error(
                error::code::invalid_value,
                std::string("param: feature-set: invalid data size: ") +
                name + ": cannot be 0");
        }
        size_t word_size = data["word"].as<size_t>();
        size_t offset = data["offset"].as<size_t>();
        const data_type vdata(word_type, size, word_size, offset);
        size_t index;
        if (which == scope::controller) {
            index = controller_desc.size();
        } else {
            index = channel_desc.size();
        }
        xia_log(log::debug) << "param: desc: name=" << name
                            << " scope=" << label(which)
                            << " rwrowr=" << label(mode)
                            << " sync=" << label(smode);
        std::string linked_var_name;
        if (var["var"]) {
            linked_var_name = var["var"].as<std::string>();
        }
        std::string desc_str;
        std::string group;
        std::string unit;
        description::tags_type tags;
        description::bit_fields fields;
        if (var["description"]) {
            if (var["description"]) {
                desc_str = var["description"].as<std::string>();
            }
        }
        if (var["group"]) {
            group = var["group"].as<std::string>();
        }
        if (var["tag"]) {
            for (auto tag : var["tag"]) {
                tags.push_back(tag.as<std::string>());
            }
        }
        if (var["unit"]) {
            unit = var["unit"].as<std::string>();
        }
        if (var["fields"]) {
            auto fields_node = var["fields"];
            for (auto fni = fields_node.begin();
                fni != fields_node.end(); ++fni) {
                fields[fni->first.as<std::string>()]
                    = fni->second.as<uint32_t>();
            }
        }
        description desc(
            index, which, state, mode, smode, vdata, linked_var_name, name,
            desc_str, group, tags, fields, unit);
        if (which == scope::controller) {
            controller_desc.push_back(desc);
        } else {
            channel_desc.push_back(desc);
        }
    }
}

static void parse_descriptions(
    const format::json& node, descriptions& controller_desc,
    descriptions& channel_desc, bool has_sync) {
    for (auto ni = node.begin(); ni != node.end(); ++ni) {
        auto& var = *ni;
        auto name = var["name"].get<std::string>();
        check_field(name, var, "enable");
        check_field(name, var, "mode");
        check_field(name, var, "scope");
        check_field(name, var, "data");
        if (has_sync) {
            check_field(name, var, "sync");
        }
        std::string val;
        enabledisable state;
        if (var["enable"].get<bool>()) {
            state = enabledisable::enable;
        } else {
            state = enabledisable::disable;
        }
        val = var["mode"].get<std::string>();
        auto mode = parse_rwrowr(name, val);
        val = var["scope"].get<std::string>();
        scope which = parse_scope(name, val);
        sync_mode smode = sync_mode::none;
        if (has_sync) {
            val = var["sync"].get<std::string>();
            smode = parse_sync_mode(name, val);
        }
        auto data = var["data"];
        check_field(name, data, "size");
        check_field(name, data, "type");
        check_field(name, data, "word");
        check_field(name, data, "offset");
        val = data["type"].get<std::string>();
        word_format word_type =  parse_word_type(name, val);
        size_t size = data["size"].get<size_t>();
        if (size == 0) {
            throw error(
                error::code::invalid_value,
                std::string("param: feature-set: invalid data size: ") +
                name + ": cannot be 0");
        }
        size_t word_size = data["word"].get<size_t>();
        size_t offset = data["offset"].get<size_t>();
        const data_type vdata(word_type, size, word_size, offset);
        size_t index;
        if (which == scope::controller) {
            index = controller_desc.size();
        } else {
            index = channel_desc.size();
        }
        xia_log(log::debug) << "param: desc: name=" << name
                            << " scope=" << label(which)
                            << " rwrowr=" << label(mode)
                            << " sync=" << label(smode);
        std::string linked_var_name;
        if (var.contains("var")) {
            linked_var_name = var["var"].get<std::string>();
        }
        std::string desc_str;
        std::string group;
        std::string unit;
        description::tags_type tags;
        description::bit_fields fields;
        if (var.contains("description")) {
            desc_str = var["description"].get<std::string>();
        }
        if (var.contains("group")) {
            group = var["group"].get<std::string>();
        }
        if (var.contains("tag")) {
            for (auto tag : var["tag"]) {
                tags.push_back(tag.get<std::string>());
            }
        }
        if (var.contains("unit")) {
            unit = var["unit"].get<std::string>();
        }
        if (var.contains("fields")) {
            for (auto field : var["fields"]) {
                fields[field[0]] = field[1];
            }
        }
        description desc(
            index, which, state, mode, smode, vdata, linked_var_name, name,
            desc_str, group, tags, fields, unit);
        if (which == scope::controller) {
            controller_desc.push_back(desc);
        } else {
            channel_desc.push_back(desc);
        }
    }
}

static void parse_filters(const YAML::Node& , param_feature_set& ) {
}

static void parse_filters(const format::json& , param_feature_set& ) {
}

void generate_event(variables& vars, variable::event event) {
    for (auto& var : vars) {
        variable::lock_guard var_guard(var.lock);
        for (size_t offset = 0; offset < var.value.size(); ++offset) {
            var.dispatch_event(event, offset);
        }
    }
}

void load(const std::string& name, const std::string& feature_set) {
    xia_log(log::info) << "param: loading " << feature_set;
    std::ifstream input(feature_set, std::ios::in | std::ios::binary);
    if (!input) {
        throw error(
            error::code::file_read_failure,
            std::string("param: feature-set file open: ") + feature_set +
            ": " + ::strerror_clean(errno));
    }
    try {
        load(name, input);
    } catch (...) {
        input.close();
        throw;
    }
    input.close();
}

void load(const std::string& name, std::istream& input) {
    lock_guard guard(feature_sets_lock);
    auto index = feature_sets.size();
    auto fset = std::make_unique<param_feature_set>(index, name);
    try {
        auto feature_set = YAML::Load(input);
        parse_descriptions(
            feature_set["var"], *fset->controller_vars,
            *fset->channel_vars, true);
        parse_descriptions(
            feature_set["par"], *fset->controller_pars,
            *fset->channel_pars, false);
        parse_filters(feature_set["filter"], *fset);
        fset->create_mibs();
        xia_log(log::info) << "param: descriptions: "
                           << name << ": par: controller="
                           << fset->controller_pars->size()
                           << ", channel="
                           << fset->channel_pars->size()
                           << ", var: controller="
                           << fset->controller_vars->size()
                           << ", channel="
                           << fset->channel_vars->size();
    } catch (YAML::Exception& e) {
        fset->remove_mibs();
        std::ostringstream oss;
        oss << "config: " << e.mark.line + 1
            << ':' << e.mark.column + 1
            << ": " << e.what();
        throw std::runtime_error(oss.str());
    }
    feature_sets.push_back(std::move(fset));
}

void load(const std::string& name, format::json& feature_set) {
    lock_guard guard(feature_sets_lock);
    auto index = feature_sets.size();
    auto fset = std::make_unique<param_feature_set>(index, name);
    try {
        if (feature_set.contains("var")) {
            parse_descriptions(
                feature_set["var"], *fset->controller_vars,
                *fset->channel_vars, true);
            fset->create_mibs(fset->controller_vars, "var");
            fset->create_mibs(fset->channel_vars, "var");
        }
        if (feature_set.contains("par")) {
            parse_descriptions(
                feature_set["par"], *fset->controller_pars,
                *fset->channel_pars, false);
            fset->create_mibs(fset->controller_pars, "par");
            fset->create_mibs(fset->channel_pars, "par");
        }
        if (feature_set.contains("filter")) {
            parse_filters(feature_set["filter"], *fset);
        }
        xia_log(log::info) << "param: descriptors: par: controller="
                           << fset->controller_pars->size()
                           << ", channel="
                           << fset->channel_pars->size()
                           << ", var: controller="
                           << fset->controller_vars->size()
                           << ", channel="
                           << fset->channel_vars->size();
    } catch (format::json::exception& e) {
        fset->remove_mibs();
        throw std::runtime_error(std::string("config: ") + e.what());
    }
    feature_sets.push_back(std::move(fset));
}

void copy_parameters(
    const copy_filter_var& filter, const variable& source, variable& dest) {
    if (source.desc != dest.desc) {
        throw error(
            error::code::device_copy_failure,
            "param: copy param: source and dest descriptions do not match");
    }
    for (size_t i = 0; i < dest.value.size(); ++i) {
        switch (source.desc.data.type) {
            case word_format::word_signed:
                dest.value[i].value =
                    (dest.value[i].value.get<integer>() & ~filter.mask) |
                    (source.value[i].value.get<integer>() & filter.mask);
                break;
            case word_format::word_unsigned:
                dest.value[i].value =
                    (dest.value[i].value.get<uinteger>() & ~filter.mask) |
                    (source.value[i].value.get<uinteger>() & filter.mask);
                break;
            default:
                dest.value[i].value = source.value[i].value;
                break;
        }
        dest.value[i].dirty = true;
    }
}

const char* label(rwrowr mode) {
    const char* l;
    switch (mode) {
    case param::rw:
        l = "rd/wr";
        break;
    case param::ro:
        l = "rd";
        break;
    case param::wr:
        l = "wr";
        break;
    case param::rd_wronce:
        l = "rd/wr once";
        break;
    default:
        l = "?";
        break;
    }
    return l;
}

const char* label(enabledisable state) {
    const char* l;
    switch (state) {
    case param::enable:
        l = "enabled";
        break;
    case param::disable:
        l = "disabled";
        break;
    default:
        l = "?";
        break;
    }
    return l;
}

const char* label(scope which) {
    const char* l;
    switch (which) {
    case scope::controller:
        l = "ctrl";
        break;
    case scope::chan:
        l = "chan";
        break;
    default:
        l = "?";
        break;
    }
    return l;
}

const char* label(sync_mode smode) {
    const char* l;
    switch (smode) {
    case sync_mode::none:
        l = "none";
        break;
    case sync_mode::to_hw:
        l = "to-hw";
        break;
    case sync_mode::from_hw:
        l = "from-hw";
        break;
    case sync_mode::to_from_hw:
        l = "to-from";
        break;
    default:
        l = "?";
        break;
    }
    return l;
}

const char* label(word_format fmt) {
    const char* l;
    switch (fmt) {
        case word_format::word_undefined:
            l = "undefined";
            break;
        case word_format::word_unsigned:
            l = "unsigned";
            break;
        case word_format::word_signed:
            l = "signed";
            break;
        case word_format::word_ieee754:
            l = "ieee754";
            break;
        case word_format::word_float:
            l = "float";
            break;
        case word_format::word_network:
            l = "network";
            break;
        case word_format::word_string:
            l = "string";
            break;
        default:
            l = "?";
            break;
    }
    return l;
}

static void desc_max_name_length(
    const bool all, const std::regex& match, const descriptions& descs,
    size_t& max) {
    for (const auto& desc : descs) {
        if (all ||  std::regex_search(desc.name, match)) {
            max = std::max(max, desc.name.length());
        }
    }
}

static void desc_outputter(
    std::ostream& out, const bool all, const std::regex& match,
    const descriptions& descs, size_t max_name_len, char type) {
    ++max_name_len;
    for (const auto& desc : descs) {
        if (all ||  std::regex_search(desc.name, match)) {
            out << std::right
                << type << ' ' << std::setw(3) << desc.id
                << std::left
                << ' ' << std::setw(max_name_len) << desc.name
                << ' ' << std::setw(8) << label(desc.state)
                << ' ' << std::setw(4) << label(desc.which)
                << ' ' << std::setw(10) << label(desc.mode)
                << ' ' << std::setw(7) << label(desc.smode)
                << ' ';
            desc.data.output(out);
            out << ' ' << std::setw(3) << desc.refs;
            if (!desc.var_name.empty()) {
                out << ' ' << desc.var_name;
            }
            out << std::endl;
        }
    }
}

static void desc_viewer(command::context& context) {
    auto& out = context.opts.out;
    auto search_opt = context.cmd.get_arg();
    std::regex param_match(search_opt);
    const bool all = search_opt.empty();
    for (const auto& fset : feature_sets) {
        out << "Feature Set: "  << fset->name << std::endl;
        size_t max_name_len = 0;
        desc_max_name_length(
            all, param_match, *fset->controller_pars, max_name_len);
        desc_max_name_length(
            all, param_match, *fset->channel_pars, max_name_len);
        desc_max_name_length(
            all, param_match, *fset->controller_vars, max_name_len);
        desc_max_name_length(
            all, param_match, *fset->channel_vars, max_name_len);
        desc_outputter(
            out, all, param_match, *fset->controller_pars, max_name_len, 'P');
        desc_outputter(
            out, all, param_match, *fset->channel_pars, max_name_len, 'P');
        desc_outputter(
            out, all, param_match, *fset->controller_vars, max_name_len, 'V');
        desc_outputter(
            out, all, param_match, *fset->channel_vars, max_name_len, 'V');
    }
}

void desc_viewer_comp(command::context& , command::completion& ) {
}

command_handler_decl(desc_viewer);
static const command::definition desc_viewer_cmd = {
    false,
    "Acquisition parameters", "/acq/desc",
    command_handers(desc_viewer),
    {"init", "probe"},
    0, 4, 0,
    {},
    "[search]",
    "Parameter/variable descriptors"
};

static command::registar desc_viewer_register(desc_viewer_cmd);
};  // namespace param
};  // namespace pixie
};  // namespace xia

std::ostream& operator<<(
    std::ostream& out, const xia::pixie::param::id_type& id) {
    out << id.str();
    return out;
}

std::ostream& operator<<(
    std::ostream& out, const xia::pixie::param::description& desc) {
    desc.output(out);
    return out;
}
