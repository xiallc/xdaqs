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

/** @file mib.cpp
 * @brief Implements functions and data structures for the MIB
 */

#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <regex>

#include <pixie/commands.hpp>
#include <pixie/log.hpp>
#include <pixie/mib.hpp>
#include <pixie/utils/string.hpp>
#include <pixie/utils/time.hpp>

#if defined(__rtems__)
extern "C" { time_t timegm(struct tm *tm); }
#endif

namespace xia {
namespace mib {

static bool is_number(const char* s, size_t len) {
    while (*s != '\0' && len != 0) {
        if (!std::isdigit(*s)) {
            return false;
        }
        s++;
        len--;
    }
    return true;
}

static long get_number(const char* s) {
    return std::strtol(s, nullptr, 10);
}

static void next_field(
    const std::string& str, size_t& pos, size_t& end, size_t& len) {
    end = str.find(mibsep, pos);
    if (end == std::string::npos) {
        end = str.size();
    }
    len = end - pos;
}

/**
 * The MIB is held in a single map with each MIB node holding its
 * complete path. With the low number of nodes and the size of the
 * full paths it is simpler than adding complexity to hold the MIB as
 * a tree structure.
 */
struct mib_nodes {
    struct name_cmp {
        bool operator()(const name_type& lhs, const name_type& rhs) const {
            auto l_pieces =
                std::count_if(lhs.begin(), lhs.end(), [](char c) {
                    return c == mibsep; }) + 1;
            auto r_pieces =
                std::count_if(rhs.begin(), rhs.end(), [](char c) {
                    return c == mibsep; }) + 1;
            size_t l_p = 0;
            size_t r_p = 0;
            size_t pieces = std::min(l_pieces, r_pieces);
            for (size_t p = 0; p < pieces; ++p) {
                size_t l_end = 0;
                size_t l_len = 0;
                size_t r_end = 0;
                size_t r_len = 0;
                const char* ls = lhs.c_str() + l_p;
                const char* rs = rhs.c_str() + r_p;
                next_field(lhs, l_p, l_end, l_len);
                next_field(rhs, r_p, r_end, r_len);
                bool no_match = true;
                if (l_len == r_len) {
                    no_match = std::strncmp(ls, rs, l_len) != 0;
                }
                if (no_match) {
                    bool l_isnum = is_number(ls, l_len);
                    bool r_isnum = is_number(rs, r_len);
                    if (!l_isnum && !r_isnum) {
                        auto min = std::min(l_len, r_len);
                        auto result = std::strncmp(ls, rs, min);
                        if (result != 0) {
                            return result < 0;
                        }
                        return l_len <= r_len;
                    } else if (l_isnum && r_isnum) {
                        return get_number(ls) < get_number(rs);
                    } else if (l_isnum) {
                        return true;
                    } else {
                        return false;
                    }
                }
                l_p = l_end + 1;
                r_p = r_end + 1;
            }
            return l_pieces < r_pieces;
        }
    };

    using nodes_type = std::map<name_type, node_base_ptr, name_cmp>;
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;

    lock_type lock;
    nodes_type nodes;

    mib_nodes();
    ~mib_nodes() = default;

    mib_nodes(const mib_nodes& ) = delete;
    mib_nodes(const mib_nodes&& ) = delete;
    mib_nodes& operator=(const mib_nodes& ) = delete;

    node_base_ptr add(const name_type& name, const type type_, const bool enabled);
    node_base_ptr add(const char* name, const type type_, const bool enabled);
    template<typename T> node_base_ptr add(
        const name_type& name, const T& val, const bool enabled);
    void remove(node_base_ptr& base);
    bool exists(const name_type& name);
    bool exists(const char* name);
    node_base_ptr find(const name_type& name);
    node_base_ptr find(const char* name);
    bool contains(const name_type& name);
    bool contains(const char* name);
    void walk(mib_walk_func& walk_func);

    void destroy();
};

/*
 * Access the mib as a pointer, ie `mib->` and no check needed. All
 * functions accessing the pointer must be declared in mib.hpp.
 */
mib_nodes_ptr mib;

PIXIE_EXPORT mib_nodes_ptr PIXIE_API make_mib_nodes() {
    if (!mib) {
        mib = std::make_shared<mib_nodes>();
    }
    return mib;
}

mib_nodes::mib_nodes() {}

node_base_ptr mib_nodes::add(const name_type& name, const type type_, const bool enabled) {
    if (name.empty()) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    lock_guard guard(lock);
    auto ni = nodes.emplace(name, std::make_shared<node_base>(name, type_, enabled));
    if (!ni.second) {
        throw error(
          error::code::invalid_value,
          "mib::add: mib already registered: " + name);
    }
    return (*ni.first).second;
}

node_base_ptr mib_nodes::add(const char* name, const type type_, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    return mib->add(name_type(name), type_, enabled);
}

template<typename T>
node_base_ptr mib_nodes::add(const name_type& name, const T& val, const bool enabled) {
    if (name.empty()) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    lock_guard guard(lock);
    auto ni = nodes.emplace(name, std::make_shared<node_base>(name, val, enabled));
    if (!ni.second) {
        throw error(
          error::code::invalid_value,
          "mib::add: mib already registered: " + name);
    }
    return (*ni.first).second;
}

void mib_nodes::remove(node_base_ptr& base) {
    lock_guard guard(lock);
    base->lock.lock();
    auto ni = nodes.find(base->name);
    if (ni == nodes.end()) {
        base->lock.unlock();
        return;
    }
    /*
     * Check if the base passed in is the one in the container. It
     * should never be possible but changes could let it happen.
     */
    if (base.use_count() > 2 ||
        (&base == &(*ni).second && base.use_count() > 1)) {
        base->lock.unlock();
        throw error(
            error::code::internal_failure,
            "mib::remove: mib base has references: " + base->name);
    }
    nodes.erase(ni);
    base->lock.unlock();
    base.reset();
}

bool mib_nodes::exists(const name_type& name) {
    if (name.empty()) {
        return false;
    }
    lock_guard guard(lock);
    auto ni = nodes.find(name);
    return ni != nodes.end();
}

bool mib_nodes::exists(const char* name) {
    if (name == nullptr) {
        return false;
    }
    return exists(std::string(name));
}

node_base_ptr mib_nodes::find(const name_type& name) {
    if (name.empty()) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    lock_guard guard(lock);
    auto ni = nodes.find(name);
    if (ni == nodes.end()) {
        throw error(error::code::invalid_value, "mib::find: mib not found: " + name);
    }
    return (*ni).second;
}

node_base_ptr mib_nodes::find(const char* name) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    return find(std::string(name));
}

bool mib_nodes::contains(const name_type& name) {
    if (name.empty()) {
        return false;
    }
    return contains(name.c_str());
}

bool mib_nodes::contains(const char* name) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    lock_guard guard(lock);
    auto ni = nodes.find(name);
    return ni != nodes.end();
}

void mib_nodes::walk(mib_walk_func& walk_func) {
    lock_guard guard(lock);
    for (auto& [key, base] : nodes) {
        auto n = node(base);
        if (n.is_enabled()) {
            walk_func(n);
        }
   }
}

void mib_nodes::destroy() {
    lock_guard guard(lock);
    nodes.clear();
}

node_base::node_base(const name_type& name_, const type type_, const bool enabled_)
    : name(name_), read_only(false), write_lock(false),
      enabled(enabled_), v(type_), in_event_call(false) {
}

node_base::~node_base() {
}

bool node_base::operator==(const node_base& other) const {
    return name == other.name;
}

bool node_base::operator<(const node_base& other) const {
    return name < other.name;
}

void node_base::enable() {
    lock_guard guard(lock);
    enabled = true;
}

void node_base::disable() {
    lock_guard guard(lock);
    enabled = false;
}

bool node_base::is_enabled() {
    lock_guard guard(lock);
    return enabled;
}

void node_base::set_value(const std::string& val) {
    set_value(val.c_str());
}

void node_base::set_value(const char* val) {
    lock_guard guard(lock);
    try {
        v.set(val);
    } catch (error& e) {
        if (e.type != error::code::invalid_value) {
            throw;
        }
        throw error(
            error::code::invalid_value,
            "mib::node: set: invalid value: " + name + ": " + val);
    }
    call_set_event_func();
}

void node_base::check(const type type_) {
  if (!v.type_valid(type_)) {
        std::ostringstream oss;
        oss << "mib::node::check: " << name
            << ": invalid type: " << int(v.type_is()) << '/' << int(type_);
        throw error(error::code::invalid_value, oss.str());
    }
}

void node_base::set_event_func(event evt, event_func& func) {
    lock_guard guard(lock);
    if (read_only) {
        throw error(
            error::code::internal_failure,
            "mib::node::event: cannot set events on read-only MIBs:" +
            name);
    }
    switch (evt) {
    case event::set:
        if (set_event) {
            throw error(
                error::code::internal_failure,
                "mib::node::event: set event handler already set: " +
                name);
        }
        set_event = func;
        break;
    case event::get:
        if (get_event) {
            throw error(
                error::code::internal_failure,
                "mib::node::event: get event handler already set: " +
                name);
        }
        get_event = func;
        break;
    case event::timer:
        if (timer_event) {
            throw error(
                error::code::internal_failure,
                "mib::node::event: timer event handler already set: " +
                name);
        }
        timer_event = func;
        break;
    default:
        throw error(
            error::code::internal_failure,
            "mib::node::event: invalid event type: " + name);
    }
}

void node_base::clear_event_func(event evt) {
    lock_guard guard(lock);
    if (read_only) {
        throw error(
            error::code::internal_failure,
            "mib::node::event: cannot set events on read-only MIBs: " +
            name);
    }
    switch (evt) {
    case event::set:
        set_event = nullptr;
        break;
    case event::get:
        get_event = nullptr;
        break;
    case event::timer:
        timer_event = nullptr;
        break;
    default:
        throw error(
            error::code::internal_failure,
            "mib::node::event: invalid event type: " + name);
    }
}

bool node_base::has_event_func(event evt) {
    lock_guard guard(lock);
    if (read_only) {
        throw error(
            error::code::internal_failure,
            "mib::node::event: cannot set events on reead-only MIBs: " + name);
    }
    bool has;
    switch (evt) {
    case event::set:
        has = (bool) set_event;
        break;
    case event::get:
        has = (bool) get_event;
        break;
    case event::timer:
        has = (bool) timer_event;
        break;
    default:
        throw error(
            error::code::internal_failure,
            "mib::node::event: invalid event type: " + name);
    }
    return has;
}

void node_base::call_set_event_func() {
    if (set_event && !in_event_call) {
        event_call_guard event_guard(lock, in_event_call);
        set_event(event::set, v.type_is(), v);
    }
}

void node_base::call_get_event_func() {
    if (get_event && !in_event_call) {
        event_call_guard event_guard(lock, in_event_call);
        get_event(event::get, v.type_is(), v);
    }
}

void node_base::call_timer_event_func() {
    if (timer_event && !in_event_call) {
        event_call_guard event_guard(lock, in_event_call);
        timer_event(event::timer, v.type_is(), v);
    }
}

std::string node_base::str(bool attributes) {
    lock_guard guard(lock);
    call_get_event_func();
    std::ostringstream oss;
    oss << v.get(hints);
    if (attributes) {
        oss << " (";
        if (read_only) {
            oss << "ro";
        } else {
            oss << "rw ";
            if (write_lock) {
                oss << "locked";
            } else {
                oss << "unlocked";
            }
        }
        oss << ')';
    }
    return oss.str();
}

void node_base::set_hint(hint hint_) {
    lock_guard guard(lock);
    hints.set(hint_);
}

bool node_base::get_hint(hint hint_) {
    lock_guard guard(lock);
    return hints.is_set(hint_);
}

node& node::operator=(hint hint_) {
    set_hint(hint_);
    return *this;
}

void node::check_base() const {
    if (!valid()) {
        throw error(error::code::read_only, "mib::node::check: not a valid node");
    }
}

void node::attach(const char* name, const type type_, const bool enabled) {
    if (mib->contains(name)) {
        base = mib->find(name);
        if (base->v.type_is() != type_) {
            throw error(
                error::code::invalid_value,
                "mib::node::check: node exists with different type");
        }
        if (enabled) {
            enable();
        } else {
            disable();
        }
    } else {
        base = mib->add(name, type_, enabled);
    }
}
node::node(const name_type& name, const type type_, const bool enabled) {
    if (name.empty()) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    attach(name.c_str(), type_, enabled);
}

node::node(const char* name, const type type_, const bool enabled) {
    attach(name, type_, enabled);
}

node::node(const name_type& name)
    : base(mib->find(name)) {
}

node::node(const char* name)
    : base(mib->find(name)) {
}

node::node() {}

node::node(const node& orig)
    : base(orig.base) {
}

node::node(node_base_ptr base_)
    : base(base_) {
}

void node::remove() {
    if (valid()) {
        mib->remove(base);
    }
}

void node::reset() {
    base.reset();
}

node& node::operator=(const node& other) {
    base = other.base;
    return *this;
}

std::string node::name() const {
    check_base();
    node_base::lock_guard guard(base->lock);
    return base->name;
}

type node::type_is() const {
    check_base();
    return base->v.type_is();
}

bool node::read_only() const {
    check_base();
    node_base::lock_guard guard(base->lock);
    return base->read_only;
}

bool node::write_locked() const {
    check_base();
    node_base::lock_guard guard(base->lock);
    return base->read_only || base->write_lock;
}

void node::lock_writes() {
    check_base();
    node_base::lock_guard guard(base->lock);
    if (base->read_only) {
        throw error(
            error::code::read_only,
            "mib::node::lock-write: MIB is read-only: " + base->name);
    }
    base->write_lock = true;
 }

void node::unlock_writes() {
    check_base();
    node_base::lock_guard guard(base->lock);
    base->write_lock = false;
}

void node::enable() {
    check_base();
    base->enable();
}

void node::disable() {
    check_base();
    base->disable();
}

bool node::is_enabled() const {
    check_base();
    return base->is_enabled();
}

void node::set_event_func(event evt, event_func& func) {
    check_base();
    base->set_event_func(evt, func);
}

void node::clear_event_func(event evt) {
    check_base();
    base->clear_event_func(evt);
}

bool node::has_event_func(event evt) const {
    check_base();
    return base->has_event_func(evt);
}

node::operator string() {
    check_base();
    return base->get<string>();
}

node::operator boolean() {
    check_base();
    return base->get<boolean>();
}

node::operator integer() {
    check_base();
    return base->get<integer>();
}

node::operator uinteger() {
    check_base();
    return base->get<uinteger>();
}

node::operator real() {
    check_base();
    return base->get<real>();
}

node::operator timestamp() {
    check_base();
    return base->get<timestamp>();
}

#if __SIZEOF_SIZE_T__ == 4
node::operator size_t() {
    check_base();
    auto val = base->get<uinteger>();
    if ((val & 0xffffffff00000000ULL) != 0) {
        throw error(
            error::code::invalid_value,
            "mib::node::size_t: upper 32bit not 0: " + base->name);
    }
    return static_cast<size_t>(val);
}
#endif /* __SIZEOF_SIZE_T__ != _SIZEOF_LONG_LONG__ */

void node::set_value(const std::string& val) {
    set_value(val.c_str());
}

void node::set_value(const char* val) {
    check_base();
    base->set_value(val);
}

std::string node::str(bool attributes) {
    check_base();
    return base->str(attributes);
}

void node::set_hint(hint hint_) {
    check_base();
    base->set_hint(hint_);
}

bool node::get_hint(hint hint_) const {
    check_base();
    return base->get_hint(hint_);
}

void add(const name_type& name, const type type_, const bool enabled) {
    mib->add(name, type_, enabled);
}

void add(const char* name, const type type_, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    mib->add(name_type(name), type_, enabled);
}

void add_ro_str(const name_type& name, const string& val, const bool enabled) {
    mib->add(name, val, enabled);
}

void add_ro_str(const char* name, const string& val, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    mib->add(name_type(name), val, enabled);
}

void add_ro_str(const name_type& name, const stringp val, const bool enabled) {
    if (val == nullptr) {
        throw error(error::code::invalid_value, "mib::add: value empty");
    }
    mib->add(name, val, enabled);
}

void add_ro_str(const char* name, const stringp val, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    if (val == nullptr) {
        throw error(error::code::invalid_value, "mib::add: value empty");
    }
    mib->add(name_type(name), val, enabled);
}

void add_ro_bool(const name_type& name, const boolean val, const bool enabled) {
    mib->add(name, val, enabled);
}

void add_ro_bool(const char* name, const boolean val, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    mib->add(name_type(name), val, enabled);
}

void add_ro_int(const name_type& name, const integer val, const bool enabled) {
    mib->add(name, val, enabled);
}

void add_ro_int(const char* name, const integer val, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    mib->add(name_type(name), val, enabled);
}

void add_ro_uint(const name_type& name, const uinteger val, const bool enabled) {
    mib->add(name, val, enabled);
}

void add_ro_uint(const char* name, const uinteger val, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    mib->add(name_type(name), val, enabled);
}

void add_ro_real(const name_type& name, const real val, const bool enabled) {
    mib->add(name, val, enabled);
}

void add_ro_real(const char* name, const real val, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    mib->add(name_type(name), val, enabled);
}

void add_ro_timestamp(const name_type& name, const timestamp& val, const bool enabled) {
    mib->add(name, val, enabled);
}

void add_ro_timestamp(const char* name, const timestamp& val, const bool enabled) {
    if (name == nullptr) {
        throw error(error::code::invalid_value, "mib::add: name empty");
    }
    mib->add(name_type(name), val, enabled);
}

void remove(const name_type& name) {
    node(name).remove();
}

void remove(const char* name) {
    node(name).remove();
}

void remove_if(const name_type& name) {
    if (mib->exists(name)) {
        node(name).remove();
    }
}

void remove_if(const char* name) {
    if (mib->exists(name)) {
        node(name).remove();
    }
}

bool exists(const name_type& name) {
    return mib->exists(name);
}

bool exists(const char* name) {
    return  mib->exists(name);
}

node find(const name_type& name) {
    return node(name);
}

node find(const char* name) {
    return node(name);
}

void enable(const name_type& name) {
    auto n = node(name);
    n.enable();
}

void enable(const char* name) {
    enable(name_type(name));
}

void disable(const name_type& name) {
    auto n = node(name);
    n.disable();
}

void disable(const char* name) {
    disable(name_type(name));
}

bool is_enabled(const name_type& name) {
    auto n = node(name);
    return n.is_enabled();
}

bool is_enabled(const char* name) {
    return is_enabled(name_type(name));
}

bool contains(const name_type& name) {
    return mib->contains(name);
}

bool contains(const char* name) {
    if (name == nullptr) {
        return false;
    }
    return mib->contains(std::string(name));
}

void walk(mib_walk_func& walk_func) {
    mib->walk(walk_func);
}

void mib_to_json(
  xia::pixie::format::json& mib_json, std::string val, std::string names) {
    if (!names.empty()) {
        auto n = names.find_first_of(mib::mibsep);
        if (n == std::string::npos) {
            xia::util::string::dequote(val);
            mib_json[names] = val;
        } else {
            auto name = names.substr(0, n);
            names = names.substr(n + 1);
            mib_to_json(mib_json[name], val, names);
        }
    }
}

static void mib_control(command::context& context) {
    auto& out = context.opts.out;
    auto json_opt = context.cmd.get_option("-j");
    std::string value_opt;
    auto mib_opt = context.cmd.get_arg();
    if (!mib_opt.empty()) {
        auto equals_opt = context.cmd.get_arg();
        if (!equals_opt.empty()) {
            value_opt = context.cmd.get_arg();
            if (equals_opt != "=" || value_opt.empty()) {
                throw std::runtime_error("mib: malform MIB set command");
            }
        }
    }
    std::regex mib_match(mib_opt);
    bool attributes = false;
    bool json_mode = json_opt == "true";
    xia::pixie::format::json json_out;
    xia::mib::mib_walk_func walker =
        [&out, &mib_opt, &value_opt, &mib_match, attributes, json_mode,
         &json_out](xia::mib::node& nod) {
            auto name = nod.name();
            if (mib_opt.empty() || std::regex_search(name, mib_match)) {
                if (!value_opt.empty()) {
                    nod.set_value(value_opt);
                }
                if (json_mode) {
                    mib::mib_to_json(json_out, nod.str(attributes), name);
                } else {
                    out << name << " = " << nod.str(attributes)
                        << std::endl;
                }
            }
        };
    xia::mib::walk(walker);
    if (json_mode) {
        out << json_out.dump(4) << std::endl;
    }
}

static void mib_control_comp(command::context& , command::completion& ) {
}

static const command::definition mib_control_cmd = {
    false,
    "System", "/sys/mib",
    command_handers(mib_control),
    {"init", "probe"},
    0, 4, 0,
    {command_opt_decl("j")},
    "[-j] [mib]",
    "Read/write the MIB"
};

static command::registar mib_control_register(mib_control_cmd);

void destroy() {
    mib->destroy();
}
}  // namespace mib
}  // namespace xia

std::ostream& operator<<(std::ostream& out, xia::mib::node& node) {
    (void) node;
    return out;
}
