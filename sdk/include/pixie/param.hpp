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

/** @file param.hpp
 * @brief Defines functions and data structures related to handling parameter sets
 */

#ifndef PIXIE_PARAM_H
#define PIXIE_PARAM_H

#include <algorithm>
#include <limits>
#include <ostream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <pixie/error.hpp>
#include <pixie/format.hpp>
#include <pixie/hw.hpp>
#include <pixie/utils/data.hpp>

namespace xia {
namespace pixie {
/**
 * @brief Tools for working with parameters and variables in the SDK.
 */
namespace param {
using error = pixie::error::error;

/**
 * @brief defines the Variable's scope.
 */
enum struct scope { controller, chan };

/**
 * @brief defines the Variable's input/output mode.
 */
enum rwrowr { rw, ro, wr, rd_wronce };

/**
 * @brief Variable enabled or disabled
 */
enum enabledisable { enable, disable };

/**
 * @brief Variable synchronising direction with the hardware
 */
enum struct sync_mode {
    none,
    to_hw,
    from_hw,
    to_from_hw
};

/**
 * @brief Data specification
 */
enum struct word_format {
    word_undefined,
    word_unsigned,
    word_signed,
    word_ieee754,
    word_float,
    word_network,
    word_string
};

/**
 * @brief Data specification
 */
struct data_type {
    static constexpr size_t max_string = 128;
    const word_format type;
    const size_t size;
    const size_t word_size;
    const size_t offset;
    data_type(
        const word_format type, const size_t size,
        const size_t word_size, const size_t offset);
    bool operator==(const data_type& rhs) const;
    bool operator!=(const data_type& rhs) const;
    size_t bytes() const;
    void output(std::ostream& out) const;
};

/*
 * Key types
 */
using index_type = size_t;
using index_types = std::vector<index_type>;

static constexpr index_type invalid_id = std::numeric_limits<index_type>::max();

/*
 * A map of descriptions names with key
 */
struct id_type {
    enum key_type {
        invalid,
        ctrl_var,
        ctrl_par,
        chan_var,
        chan_par,
        filter
    };

    index_type feature_set;
    key_type key;
    index_type var;
    int channel;

    id_type(
        index_type feature_set, key_type key, index_type var,
        int channel = -1);
    id_type(const std::string& label);
    id_type(const id_type& from);
    id_type();

    id_type& operator=(const id_type& from);

    bool valid() const { return var != invalid_id; }
    bool is_channel() const { return channel >= 0; }
    index_type index() const { return var; }

    scope get_scope() const;

    bool shared();

    operator index_type() const { return var; }

    /*
     * Format:
     *  controller: feature_set:key(index)
     *     channel: feature_set:key[channel](index)
     *
     * Pass to the constructor to create an instance.
     */
    std::string str() const;
};

using ids = std::vector<id_type>;
using id_map = std::map<std::string, id_type>;
using id_maps = std::vector<id_map>;

/**
 * @brief A data structure describing parameters and variables.
 */
struct description {
    using bit_fields = std::map<std::string, uint32_t>;
    using tags_type = std::vector<std::string>;

    const index_type id;
    const scope which;
    const rwrowr mode;
    const sync_mode smode;
    const enabledisable state;
    const data_type data;
    const std::string var_name;
    const std::string name;
    const std::string desc;
    const std::string group;
    const tags_type tags;
    const bit_fields fields;
    const std::string unit;

    size_t refs;

    description(
        const index_type id, const scope which, const enabledisable state,
        const rwrowr mode, const sync_mode smode, const data_type& data,
        const std::string var_name, const std::string name,
        const std::string desc, const std::string group,
        const tags_type tags, const bit_fields fields,
        const std::string unit);
    bool operator==(const description& rhs) const;
    bool operator!=(const description& rhs) const;
    bool enabled() const;
    bool readable() const;
    bool writeable() const;
    bool write_once() const;
    void output(std::ostream& out) const;
};

/*
 * A set of descriptions
 */
using descriptions = std::vector<description>;
using descriptions_ptr = std::shared_ptr<descriptions>;

/*
 * Feature sets, parameters can be made from more than one feature
 * set.
 */
using feature_set_names = std::vector<std::string>;

/*
 * Forward decal
 */
struct parameters;
using parameters_ptr = std::shared_ptr<parameters>;

/*
 * Hold a handle to access a descriptor
 */
struct description_handle {
    description_handle(
        const parameters_ptr params, const description& desc);
    inline const description& get() const;
    inline operator const description&() const;
    inline const description* operator->() const;
    inline bool operator==(const description& desc) const;
private:
    const parameters_ptr params;
    const description& desc;
};

using description_handles = std::vector<description_handle>;

/**
 * Guard event calls so any calls to set and get from the event do not
 * result in the event call being taken again. The node is not locked
 * when in an event call but locked when not.
 */
template<class M> struct event_call_guard {
    M& m;
    bool& b;
    event_call_guard(M& m_, bool& b_)
        : m(m_), b(b_) {
        b = true;
        m.unlock();
    }
    ~event_call_guard() {
        m.lock();
        b = false;
    }
};

/**
 * @brief The type varaibles hold for the data.
 */
using type = util::data::type;
using integer = util::data::integer;
using uinteger = util::data::uinteger;
using real = util::data::real;
using value_type = util::data::variable;

/**
 * @brief A variable is an object that combines descriptors with values.
 */
struct variable {
    /**
     * @brief Structure to describe the data a variable manages.
     */
    struct data {
        bool written_once;
        bool dirty;
        value_type value;
        data(type type_);
        data(const data& orig);
        data& operator=(const data& val);
        bool operator==(const data& val);
        bool operator!=(const data& val);
    };

    enum struct event { set, get, timer };

    using lock_type = std::recursive_mutex;
    using lock_guard = std::lock_guard<lock_type>;
    using values = std::vector<data>;
    using event_handler_type = std::function<void(event, variable&, size_t)>;
    using change_handler_type = std::function<void(const variable&, size_t)>;
    using event_handlers = std::vector<event_handler_type>;
    using change_handlers = std::vector<change_handler_type>;

    const description& desc;
    const hw::sync_mode smode;
    const int controller;
    const int channel;
    lock_type lock;
    id_type id;
    id_type par_var;
    bool in_event_call;
    values value;
    values snapshot;

    variable(
        const description& desc_, const int controller = -1,
        const int channel = -1);
    variable(variable&& from);

    template<typename T> T get(const size_t offset = 0);
    std::string gets(const size_t offset = 0);
    template<typename T>
    void set(const T& val, const size_t offset = 0, bool force = false);
    inline void set(
        const std::string& val, const size_t offset = 0, bool force = false);
    inline void set(
        const char* val, const size_t offset = 0, bool force = false);

    inline void clean(const size_t offset = 0);

    void insert(event_handler_type handler);
    void insert_if_empty(event_handler_type handler);
    void insert(change_handler_type handler);
    void insert_if_empty(change_handler_type handler);
    inline void dispatch_event(event evt, size_t offset = 0);

    type get_type() const;

private:
    event_handlers events;
    change_handlers changes;
    static type get_type(const word_format word_type);

    void check(size_t offset);
    void check_read_write(size_t offset, size_t size);
    void check_read(size_t offset, size_t size);
    void check_write(size_t offset, size_t size);
};

/*
 * Variables
 */
using variables = std::vector<variable>;

/**
 * Variable lock guard
 */
struct variable_lock_guard {
    variable& var;
    variable_lock_guard(variable& var_) : var(var_) {
        var.lock.lock();
    }
    ~variable_lock_guard() {
        var.lock.unlock();
    }
};

/**
 * @brief Variable data guard.
 */
struct value_guard {
    bool revert;
    variable& var;

    value_guard(variable& var);
    ~value_guard();

    bool changed() const;
};

/**
 * @brief Copies filter variables from one variable set to
 *        another.
 */
struct copy_filter_var {
    using mask_type = uint64_t;
    const index_type id;
    const mask_type mask;
    copy_filter_var(index_type id, mask_type mask = 0);
};

struct copy_filter {
    using copy_filter_vars = std::vector<copy_filter_var>;
    scope which;
    copy_filter_vars vars;
    copy_filter(scope which);
    copy_filter();
};

/*
 * Parameters are parameters and variables and the ID maps.
 */
struct parameters {
    feature_set_names feature_sets;

    variables vars;
    variables pars;

    id_map var_ids;
    id_map par_ids;

    parameters();
    ~parameters();

    bool empty() const;

    void insert(
        const std::string& feature_set, const int controller,
        bool par_only, const int channel = -1);
    void clear();

    inline variable& var(const std::string& label);
    inline variable& var(const char* label);
    inline variable& var(const id_type& id);
    inline variable& par(const std::string& label);
    inline variable& par(const char* label);
    inline variable& par(const id_type& id);

    bool contains_var(const std::string& label);
    id_type find_var(const std::string& label);
    id_type find_var(const char* label);
    description& get_var_desc(const std::string& label);

    bool contains_par(const std::string& label);
    id_type find_par(const std::string& label);
    id_type find_par(const char* label);
    description& get_par_desc(const std::string& label);

    void check_var(const id_type& var);
    void check_par(const id_type& par);

    void snapshot_var();
    void snapshot_par();
    void rollback_var();
    void rollback_par();

    void generate_event_var(variable::event event);
    void generate_event_par(variable::event event);
};

using parameters_ptrs = std::vector<parameters_ptr>;

/*
 * A parameter set collects the controller and channel parameters.
 * Channels are always 1:1 to a feature set can beshared while
 * controller parameters are merged from the feature sets a controller
 * has to manage.
 */
struct parameter_set {
    using lock_type = std::recursive_mutex;
    using lock_guard = std::lock_guard<lock_type>;

    parameter_set();
    parameter_set(const parameter_set& from);

    parameter_set& operator=(parameter_set& from);
    parameter_set& operator=(parameter_set&& from);

    bool empty();

    void insert(
        const std::string& feature_set, const int controller,
        bool par_only = false);
    void insert(
        const std::string& feature_set, const int controller,
        const int channel, bool par_only = false);
    void clear();

    feature_set_names get_feature_sets();

    void load_settings(const format::json& settings);
    void unload_settings(format::json& settings);

    void load_settings(const YAML::Node& settings);

    void snapshot();
    void rollback();

    void generate_event(variable::event event);
    void generate_event_var(variable::event event);
    void generate_event_par(variable::event event);

    /*
     * Get the parameters from the Id.
     */
    inline parameters_ptr get(const id_type& id, bool raise = true);

    /*
     * Controller
     */
    inline parameters_ptr get_controller(bool raise = true);

    /* Do not hold the reference without holding the parameter set */
    inline variable& var(const std::string& label);
    inline variable& var(const char* label);
    inline variable& par(const std::string& label);
    inline variable& par(const char* label);

    id_type find_var(const std::string& label, bool raise = true);
    id_type find_var(const char* label, bool raise = true);
    id_type find_par(const std::string& label, bool raise = true);
    id_type find_par(const char* label, bool raise = true);

    const description_handle find_var_description(const std::string& label);
    const description_handle find_var_description(const char* label);
    const description_handle find_par_description(const std::string& label);
    const description_handle find_par_description(const char* label);

    void snapshot_var();
    void snapshot_par();
    void rollback_var();
    void rollback_par();

    /*
     * Channel
     */
    template<typename T> parameters_ptr get_channel(const T channel);
    size_t num_channels();

    /* Do not hold the reference without holding the parameter set */
    inline variable& var(const std::string& label, const int channel);
    inline variable& var(const char* label, const int channel);
    inline variable& par(const std::string& label, const int channel);
    inline variable& par(const char* label, const int channel);

    id_type find_var(
        const std::string& label, const int channel, bool raise = true);
    id_type find_var(
        const char* label, const int channel, bool raise = true);
    id_type find_par(
        const std::string& label, const int channel, bool raise = true);
    id_type find_par(
        const char* label, const int channel, bool raise = true);

    const description_handle find_var_description(
        const std::string& label, const int channel);
    const description_handle find_var_description(
        const char* label, const int channel);
    const description_handle find_par_description(
        const std::string& label, const int channel);
    const description_handle find_par_description(
        const char* label, const int channel);

    void snapshot_var(const int channel);
    void snapshot_par(const int channel);
    void rollback_var(const int channel);
    void rollback_par(const int channel);

    void generate_event_var(const int channel, variable::event event);
    void generate_event_par(const int channel, variable::event event);

    using for_each_func = std::function<void(parameters_ptr)>;
    inline void for_each(for_each_func f);

    /*
     * Ids know if they are for the controller or a channel
     */
    inline variable& var(const id_type& id);
    inline variable& par(const id_type& id);

    index_type map_control_par_to_var(const id_type& par);

private:
    lock_type lock;

    parameters_ptr controller;
    parameters_ptrs channels;

    id_type find_var_unprotected(
        const char* label, const char* msg, bool raise = true);
    id_type find_par_unprotected(
        const char* label, const char* msg, bool raise = true);
    id_type find_var_unprotected(
        const char* label, const int channel, const char* msg,
        bool raise = true);
    template<typename T>
    id_type find_var_unprotected(
        const char* label, const T channel, const char* msg,
        bool raise = true) {
        return find_var_unprotected(
            label, static_cast<int>(channel), msg, raise);
    }
    id_type find_par_unprotected(
        const char* label, const int channel, const char* msg,
        bool raise = true);
    template<typename T>
    id_type find_par_unprotected(
        const char* label, const T channel, const char* msg,
        bool raise = true) {
        return find_par_unprotected(
            label, static_cast<int>(channel), msg, raise);
    }
    bool valid_channel(const int channel);
    bool check_controller(const char* msg, bool raise = true);
    bool check_channel(const int channel, const char* msg, bool raise = true);
    template<typename T>
    bool check_channel(const T channel, const char* msg, bool raise = true) {
        return check_channel(static_cast<int>(channel), msg, raise);
    }
};

const description& description_handle::get() const {
    return desc;
}

description_handle::operator const description&() const {
    return desc;
}

const description* description_handle::operator->() const {
    return &get();
}

bool description_handle::operator==(const description& other) const {
    return desc == other;
}

template<typename T> T variable::get(const size_t offset) {
    check(offset);
    auto size = sizeof(T);
    auto& val = value[offset];
    if constexpr (std::is_same_v<T, std::string>) {
        size = val.value.get<std::string>().size();
    }
    check_read(offset, size);
    lock_guard guard(lock);
    dispatch_event(event::get, offset);
    return val.value.get<T>();
}

template<typename T> void variable::set(
    const T& val, const size_t offset, bool force) {
    check(offset);
    value_guard v_guard(*this);
    auto size = sizeof(T);
    if constexpr (std::is_same_v<T, std::string>) {
        size = val.size();
    }
    if (force) {
        check_read_write(offset, size);
    } else {
        check_write(offset, size);
    }
    lock_guard guard(lock);
    auto& var = value[offset];
    if (force || !desc.write_once() || !var.written_once) {
        var.value.set<T>(val);
        if (v_guard.changed()) {
            var.written_once = true;
            if (!force) {
                var.dirty = true;
            }
            dispatch_event(event::set, offset);
        }
    }
    v_guard.revert = false;
}

void variable::set(
    const std::string& val, const size_t offset, bool force) {
    set(val.c_str(), offset, force);
}

void variable::set(
    const char* val, const size_t offset, bool force) {
    check(offset);
    value_guard v_guard(*this);
    auto size = desc.data.bytes();
    if (desc.data.type == word_format::word_string) {
        size = ::strnlen(val, 1024);
    }
    if (force) {
        check_read_write(offset, size);
    } else {
        check_write(offset, size);
    }
    lock_guard guard(lock);
    auto& var = value[offset];
    if (force || !desc.write_once() || !var.written_once) {
        var.value.set(val);
        if (v_guard.changed()) {
            var.written_once = true;
            if (!force) {
                var.dirty = true;
            }
            dispatch_event(event::set, offset);
        }
    }
    v_guard.revert = false;
}

void variable::clean(const size_t offset) {
    check(offset);
    value[offset].dirty = false;
}

void variable::dispatch_event(event evt, size_t offset) {
    if (!events.empty() && !in_event_call) {
        event_call_guard event_guard(lock, in_event_call);
        for (auto handler : events) {
            handler(evt, *this, offset);
        }
    }
    if (!changes.empty() && evt == event::set) {
        for (auto handler : changes) {
            handler(*this, offset);
        }
    }
}

variable& parameters::var(const std::string& label) {
    return var(label.c_str());
}

variable& parameters::var(const char* label) {
    return var(find_par(label));
}

variable& parameters::var(const id_type& id) {
    if (!id.valid() || id.index() >= vars.size()) {
       throw error(
           error::code::controller_invalid_param,
           "param: var: invalid id: " + id.str());
    }
    return vars[id.index()];
}

variable& parameters::par(const std::string& label) {
    return par(label.c_str());
}

variable& parameters::par(const char* label) {
    return par(find_par(label));
}

variable& parameters::par(const id_type& id) {
    if (!id.valid() || id.index() >= pars.size()) {
       throw error(
           error::code::controller_invalid_param,
           "param: par: invalid id: " + id.str());
    }
    return pars[id.index()];
}

parameters_ptr parameter_set::get(const id_type& id, bool raise) {
    if (!id.valid()) {
        if (raise) {
            throw error(
                error::code::controller_invalid_param,
                "param: par: invalid id: " + id.str());
        }
        return parameters_ptr();
    }
    if (id.is_channel()) {
        if (!check_channel(id.channel, "par get", raise)) {
            return parameters_ptr();
        }
    }
    return id.is_channel() ? channels[id.channel] : controller;
}

parameters_ptr parameter_set::get_controller(bool raise) {
    check_controller("get-controller", raise);
    return controller;
}

template<typename T>
parameters_ptr parameter_set::get_channel(const T channel) {
    check_channel(static_cast<int>(channel), "get-controller");
    return channels[channel];
}

variable& parameter_set::var(const std::string& label) {
    return var(label.c_str());
}

variable& parameter_set::var(const char* label) {
    return var(find_var(label));
}

variable& parameter_set::par(const std::string& label) {
    return par(label.c_str());
}

variable& parameter_set::par(const char* label) {
    return par(find_par(label));
}

variable& parameter_set::var(const std::string& label, const int channel) {
    return var(label.c_str(), channel);
}

variable& parameter_set::var(const char* label, const int channel) {
    return var(find_var(label, channel));
}

variable& parameter_set::par(const std::string& label, const int channel) {
    return par(label.c_str(), channel);
}

variable& parameter_set::par(const char* label, const int channel) {
    return par(find_par(label, channel));
}

void parameter_set::for_each(for_each_func f) {
    lock_guard guard(lock);
    for (size_t chan = 0; chan < channels.size(); ++chan) {
        auto chan_params = get_channel(chan);
        f(chan_params);
    }
}

variable& parameter_set::var(const id_type& id) {
    if (!id.valid()) {
       throw error(
           error::code::controller_invalid_param, "param: var: invalid id");
    }
    if (id.is_channel()) {
        check_channel(id.channel, "var get");
    }
    auto& pars_vars = id.is_channel() ? channels[id.channel] : controller;
    if (id.index() >= pars_vars->vars.size()) {
       throw error(
           error::code::controller_invalid_param,
           "param: var: invalid index: " + id.str());
     }
    return pars_vars->vars[id.index()];
}

variable& parameter_set::par(const id_type& id) {
    if (!id.valid()) {
       throw error(
           error::code::controller_invalid_param, "param: par: invalid id");
    }
    if (id.is_channel()) {
        check_channel(id.channel, "par get");
    }
    auto& pars_vars = id.is_channel() ? channels[id.channel] : controller;
    if (id.index() >= pars_vars->pars.size()) {
       throw error(
           error::code::controller_invalid_param,
           "param: par: invalid index: " + id.str());
     }
    return pars_vars->pars[id.index()];
}

/**
 * Hardware synchronization handlers. Scan the variables and any for
 * hardware and dirty push out the fixture's interface.
 */
using sync_hw_handler =
    std::function<void(param::sync_mode, param::variables&)>;

/*
 * Get a reference to the defaults.
 */
const descriptions_ptr get_var_descriptors(
    const std::string& feature_set, const scope which);
const descriptions_ptr get_par_descriptors(
    const std::string& feature_set, const scope which);

/*
 * Do we have a feature set loaded?
 */
bool have_feature_set();
bool have_feature_set(const std::string& model);

/*
 * Clear the descriptors for all loaded feature sets
 */
void clear();

/*
 * Dispatch the event to all the variables and all offsets
 */
void generate_event(variables& vars, variable::event event);

/*
 * Load the feature set.
 */
void load(const std::string& name, const std::string& feature_set);
void load(const std::string& name, std::istream& feature_set);
void load(const std::string& name, format::json& feature_set);

/**
 * @brief Return the rwrowr label.
 */
const char* label(rwrowr mode);

/**
 * @brief Return the enabledisable label.
 */
const char* label(enabledisable state);

/**
 * @brief Return the scope label.
 */
const char* label(scope which);

/**
 * @brief Return the sync mode.
 */
const char* label(sync_mode smode);

/**
 * @brief Return the word format.
 */
const char* label(word_format fmt);

/**
 * @brief Create descriptor MIB nodes for all feature sets.
 */
void create_descriptor_mibs();

/**
 * @brief Remove descriptor MIB nodes for all feature sets.
 */
void remove_descriptor_mibs();
};  // namespace param
};  // namespace pixie
};  // namespace xia

std::ostream& operator<<(
    std::ostream& out, const xia::pixie::param::id_type& id);
std::ostream& operator<<(
    std::ostream& out, const xia::pixie::param::description& desc);
#endif  // PIXIE_PARAM_H
