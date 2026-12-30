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

/** @file mib.hpp
 * @brief Management Information Base (MUB).
 */

#ifndef PIXIESDK_MIB_H
#define PIXIESDK_MIB_H

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <type_traits>
#include <vector>

#include <pixie/error.hpp>
#include <pixie/format.hpp>
#include <pixie/utils/data.hpp>

#include <pixie/os_compat.h>

namespace xia {
namespace mib {
using error = xia::pixie::error::error;

/**
 * @brief MIB nodes shared pointer, constructed beforeand destructed after any use.
 */
struct mib_nodes;
using mib_nodes_ptr = std::shared_ptr<mib_nodes>;
PIXIE_EXPORT mib_nodes_ptr PIXIE_API make_mib_nodes();
static mib_nodes_ptr mib_nodes_ = make_mib_nodes();

/**
 * MIB separator
 */
static constexpr char mibsep = '.';

/**
 * Name of a MIB, always absolute
 */
using name_type = std::string;

/**
 * User accessable MIB node
 */
struct node;

/**
 * MIB data type
 */
using type = util::data::type;
using string = util::data::string;
using stringp = util::data::stringp;
using boolean = util::data::boolean;
using integer = util::data::integer;
using uinteger = util::data::uinteger;
using real = util::data::real;
using timestamp = util::data::timestamp;
using data_type = util::data::variable;
using hint = util::data::hint::hint_flag;

template<typename T> type get_type() {
    return util::data::get_type<T>();
}

/**
 * Events when a node is written to or read. The node is not locked
 * when the evetn function is called.
 */
enum struct event {
    set,   /**< Called after the value is set */
    get,   /**< Called before the value is read */
    timer  /**< Called when the MIB timer expires */
};

/**
 * Called when an event happens on a MIB. Not supported for read-only
 * MIBs.
 *
 * Capture any references for specific instances in a lambda.
 *
 * @warning There are no type checks when accessing the data
 *          directly. It is assumed you know the type in event handler
 *          and you do not set the wrong entry. Results are
 *          unpredicable if the wrong union element is accessed.
 */
using event_func = std::function<void(event evt, type type_, data_type& data)>;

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
 * A node base lives in the MIB tree. A node references the node base
 * and a node_base can be shared.
 *
 * Integers are stored as unsigned integers and the type::integer is
 * only valid when formatting the data. This lets the assignment and
 * casting operators work using the compiler's implicit rules.
 *
 * Becareful with the union as it contains classes which complicate
 * it.
 */
struct node_base {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;
    using hint_type = util::data::hint;

    lock_type lock;
    const name_type name;
    const bool read_only;
    bool write_lock;
    bool enabled;
    data_type v;
    event_func get_event;
    event_func set_event;
    event_func timer_event;
    bool in_event_call;
    hint_type hints;

    node_base(const name_type& name, const type type_, const bool enabled);
    /*
     * Read only MIBs
     */
    template<typename T> node_base(
        const name_type& name, const T& val, const bool enabled);
    ~node_base();

    bool operator==(const node_base& other) const;
    bool operator<(const node_base& other) const;

    void enable();
    void disable();
    bool is_enabled();

    template<typename T> void set(const T& val);
    template<typename T> T get();
    template<typename T> bool cmp(const T& val, const char op);

    void set_value(const std::string& val);
    void set_value(const char* val);

    void check(const type type_);

    void set_event_func(event evt, event_func& func);
    void clear_event_func(event evt);
    bool has_event_func(event evt);

    void call_set_event_func();
    void call_get_event_func();
    void call_timer_event_func();

    std::string str(bool attributes);
    void set_hint(hint hint_);
    bool get_hint(hint hint_);
};

/**
 * Node base pointers need to reference counted.
 */
using node_base_ptr = std::shared_ptr<node_base>;

/**
 * A node in MIB tree. A node as a single type for it's life time.
 */
struct node {
    /**
     * Add a MIB node
     */
    node(const name_type& name, const type type_, const bool enabled = true);
    node(const char* name, const type type_, const bool enabled = true);
    /**
     * Access a MIB node
     */
    node(const name_type& name);
    node(const char* name);
    /**
     * Empty
     */
    node();
    /**
     * Copy
     */
    node(const node& node);
    /**
     * Internal
     */
    node(node_base_ptr base);

    /**
     * Remove the MIB deleting the entry. This makes the node invalid.
     */
    void remove();

    /**
     * Reset the node making it invalid
     */
    void reset();

    node& operator=(const node& other);

    std::string name() const;
    type type_is() const;
    bool read_only() const;

    void enable();
    void disable();
    bool is_enabled() const;

    bool write_locked() const;
    void lock_writes();
    void unlock_writes();

    void set_event_func(event evt, event_func& func);
    void clear_event_func(event evt);
    bool has_event_func(event evt) const;

    template<typename T> node& operator=(const T& val);
    template<typename T> bool operator==(const T& val) const;
    template<typename T> bool operator!=(const T& val) const;
    template<typename T> bool operator<(const T& val) const;
    template<typename T> bool operator>(const T& val) const;
    template<typename T> bool operator<=(const T& val) const;
    template<typename T> bool operator>=(const T& val) const;

    node& operator=(hint hint_);

    operator string();
    operator boolean();
    operator integer();
    operator uinteger();
    operator real();
    operator timestamp();

    /*
     * Support direct size_t on 32bit systems. Only
     */
    #if __SIZEOF_SIZE_T__ == 4
    operator size_t();
    #endif

    template<typename T> void set(const T& val);
    template<typename T> T get() const;

    /**
     * Set the node converting the string into the node's type.
     */
    void set_value(const std::string& val);
    void set_value(const char* val);

    std::string str(bool attributes = false);
    void set_hint(hint hint_);
    bool get_hint(hint hint_) const;

    bool valid() const { if (base) return true; return false; }

private:
    void attach(const char* name, const type type_, const bool enabled);
    void check_base() const;
    node_base_ptr base;
};

/**
 * Read/write references to data. You need to handle locking
 */
enum struct rw_mode { ro, wo, rw };
template<typename T> struct read_write {
    rw_mode mode;
    node nod;
    T& val;
    read_write(const name_type& name, T& val_, rw_mode mode_ = rw_mode::ro)
        : mode(mode_), nod(name, get_type<T>()), val(val_) {
        set_handlers();
    }
    read_write(read_write&& from)
        : mode(from.mode), nod(from.nod), val(from.val) {
        from.nod.clear_event_func(event::set);
        from.nod.clear_event_func(event::get);
        from.nod.reset();
        set_handlers();
    }
    read_write() = delete;
    ~read_write() {
        if (nod.valid()) {
            nod.clear_event_func(event::set);
            nod.clear_event_func(event::get);
        }
    }
    node& operator*() { return nod; }
    node* operator->() { return &nod; }
private:
    void set_handlers() {
        event_func handler =
            [&self = *this](mib::event evt, mib::type , data_type& data) {
                if (evt == event::get) {
                    data.set<T>(self.val);
                } else {
                    self.val = data.get<T>();
                }
            };
        if (mode == rw_mode::ro) {
            nod.lock_writes();
        }
        if (mode == rw_mode::wo || mode == rw_mode::rw) {
            nod.set_event_func(event::set, handler);
        }
        if (mode == rw_mode::ro || mode == rw_mode::rw) {
            nod.set_event_func(event::get, handler);
        }
    }
};

/**
 * Read/write references to data. Locking is via the lock you provide.
 */
template<typename T, typename M> struct read_write_lock {
    rw_mode mode;
    node nod;
    T& val;
    M& lock;
    read_write_lock(
        const name_type& name, T& val_, M& lock_, rw_mode mode_ = rw_mode::ro)
        : mode(mode_), nod(name, get_type<T>()), val(val_), lock(lock_) {
        set_handlers();
    }
    read_write_lock(read_write_lock&& from)
        : mode(from.mode), nod(from.nod), val(from.val), lock(from.lock) {
        from.nod.clear_event_func(event::set);
        from.nod.clear_event_func(event::get);
        from.nod.reset();
        set_handlers();
    }
    read_write_lock() = delete;
    ~read_write_lock() {
        if (nod.valid()) {
            nod.clear_event_func(event::set);
            nod.clear_event_func(event::get);
        }
    }
    node& operator*() { return nod; }
    node* operator->() { return &nod; }
private:
    void set_handlers() {
        event_func handler =
            [&self = *this](mib::event evt, mib::type , data_type& data) {
                if (evt == event::get) {
                    data.set<T>(self.val);
                } else {
                    self.val = data.get<T>();
                }
            };
        if (mode == rw_mode::ro) {
            nod.lock_writes();
        }
        if (mode == rw_mode::wo || mode == rw_mode::rw) {
            nod.set_event_func(event::set, handler);
        }
        if (mode == rw_mode::ro || mode == rw_mode::rw) {
            nod.set_event_func(event::get, handler);
        }
    }
};

/**
 * Containers for common types
 */
using nodes = std::vector<node>;
template<typename T> using read_write_nodes = std::vector<read_write<T>>;
using read_write_int_nodes = std::vector<read_write<int>>;
using read_write_uint_nodes = std::vector<read_write<unsigned int>>;
using read_write_uint64_nodes = std::vector<read_write<uint64_t>>;
using read_write_size_t_nodes = std::vector<read_write<size_t>>;
using read_write_double_nodes = std::vector<read_write<double>>;

template<typename M>
using read_write_lock_int_nodes = std::vector<read_write_lock<int, M>>;
template<typename M>
using read_write_lock_uint_nodes = std::vector<read_write_lock<unsigned int, M>>;
template<typename M>
using read_write_lock_size_t_nodes = std::vector<read_write_lock<size_t, M>>;
template<typename M>
using read_write_lock_double_nodes = std::vector<read_write_lock<double, M>>;

template<typename T> node_base::node_base(
    const name_type& name_, const T& val, const bool enabled_)
    : name(name_), read_only(true), write_lock(false),
      enabled(enabled_), v(get_type<T>()), in_event_call(false) {
    v.set<T>(val);
}

template<typename T> void node_base::set(const T& val) {
    lock_guard guard(lock);
    if (read_only) {
        throw error(
            error::code::read_only, "mib::node::set: MIB is read-only: " + name);
    }
    if (write_lock) {
        throw error(
            error::code::read_only, "mib::node::set: MIB is write locked: " + name);
    }
    check(get_type<T>());
    v.set<T>(val);
    call_set_event_func();
}

template<typename T> T node_base::get() {
    lock_guard guard(lock);
    check(get_type<T>());
    call_get_event_func();
    return v.get<T>();
}

template<typename T> bool node_base::cmp(const T& val, const char op) {
    lock_guard guard(lock);
    check(get_type<T>());
    call_get_event_func();
    return v.cmp<T>(val, op);
}

template<typename T> void node::set(const T& val) {
    check_base();
    base->set(val);
}

template<typename T> T node::get() const {
    check_base();
    return base->get<T>();
}

template<typename T> node& node::operator=(const T& val) {
    check_base();
    base->set(val);
    return *this;
}

template<typename T> bool node::operator==(const T& val) const {
    check_base();
    return base->cmp(val, '=');
}

template<typename T> bool node::operator!=(const T& val) const {
    check_base();
    return !base->cmp(val, '=');
}

template<typename T> bool node::operator<(const T& val) const {
    check_base();
    return base->cmp(val, '<');
}

template<typename T> bool node::operator>(const T& val) const {
    check_base();
    return base->cmp(val, '>');
}

template<typename T> bool node::operator<=(const T& val) const {
    check_base();
    return !base->cmp(val, '>');
}

template<typename T> bool node::operator>=(const T& val) const {
    check_base();
    return !base->cmp(val, '<');
}

/**
 * Add a MIB
 */
void add(const name_type& name, const type type_, const bool enabled = true);
void add(const char* name, const type type_, const bool enabled = true);

/**
 * Remove a MIB
 */
void remove(const name_type& name);
void remove(const char* name);
void remove_if(const name_type& name);
void remove_if(const char* name);

/**
 * Find a MIB
 */
bool exists(const name_type& name);
bool exists(const char* name);
node find(const name_type& name);
node find(const char* name);

/**
 * Add a read-only MIB
 */
void add_ro_str(const name_type& name, const string& val, const bool enabled = true);
void add_ro_str(const char* name, const string& val, const bool enabled = true);
void add_ro_str(const name_type& name, const stringp val, const bool enabled = true);
void add_ro_str(const char* name, const stringp val, const bool enabled = true);
void add_ro_bool(const name_type& name, const boolean val, const bool enabled = true);
void add_ro_bool(const char* name, const boolean val, const bool enabled = true);
void add_ro_int(const name_type& name, const integer val, const bool enabled = true);
void add_ro_int(const char* name, const integer val, const bool enabled = true);
void add_ro_uint(const name_type& name, const uinteger val, const bool enabled = true);
void add_ro_uint(const char* name, const uinteger val, const bool enabled = true);
void add_ro_real(const name_type& name, const real val, const bool enabled = true);
void add_ro_real(const char* name, const real val, const bool enabled = true);
void add_ro_timestamp(const name_type& name, const timestamp& val, const bool enabled = true);
void add_ro_timestamp(const char* name, const timestamp& val, const bool enabled = true);

/**
 * Control
 */
void enable(const name_type& name);
void enable(const char* name);
void disable(const name_type& name);
void disable(const char* name);
bool is_enabled(const name_type& name);
bool is_enabled(const char* name);

/**
 * See if the MIB exists?
 */
bool contains(const name_type& name);
bool contains(const char* name);

/**
 * Walk the MIB
 */
using mib_walk_func = std::function<void(node& nod)>;
void walk(mib_walk_func& walk_func);

void mib_to_json(pixie::format::json& mib_json, std::string val, std::string names);

/**
 * Destroy the MIB. Used in tests only.
 */
void destroy();

/**
 * Register MIB command
 */
void register_command();
} // mib
} // xia
#endif // PIXIESDK_MIB_H
