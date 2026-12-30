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

/** @file data.hpp
 * @brief Data type to hold data of various types
 */

#ifndef PIXIESDK_UTIL_DATA_H
#define PIXIESDK_UTIL_DATA_H

#include <atomic>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <type_traits>
#include <vector>

#include <pixie/error.hpp>
#include <pixie/format.hpp>
#include <pixie/os_compat.h>

namespace xia {
namespace util {
namespace data {
using error = xia::pixie::error::error;

/**
 * The data types
 */
enum struct type {
    string,         /**< ASCII nul terminated string */
    boolean,        /**< True or false logic value */
    integer,        /**< Signed integer at least 64 bits in size*/
    uinteger,       /**< Unsigned integer at least 64 bits in size  */
    real,           /**< Real number */
    timestamp       /**< Time stamp in nanoseconds */
};

/**
 * String formating hints. Only one hint.
 */
struct hint {
    enum hint_flag {
        fmt_defaults,   /**< Use the default format for the MIB type */
        fmt_no_quotes,  /**< If string do not wrap in quoutes, default is quotes */
        fmt_boolnum,    /**< If boolean use 0 or 1, default is boolalpha */
        fmt_dec,        /**< If integer or uinteger use decimal, default is decimal */
        fmt_oct,        /**< If integer or uinteger use octal */
        fmt_hex,        /**< If integer or uinteger use hexadecimal */
        fmt_fixed,      /**< If real use fixed point, default is fixed point */
        fmt_iso8601     /**< If timestamp use ISO8601 format */
    };

    using flags_type = uint64_t;

    flags_type flags;

    hint();
    ~hint() = default;

    void set(hint_flag flag);
    bool is_set(hint_flag flag);

    void set(size_t width);
    size_t get() const;

    hint& operator=(hint::hint_flag hint_);

};

/**
 * The type of the types for a MIB
 */
using string = std::string;
using stringp = const char*;
using boolean = bool;
using integer = int64_t;
using uinteger = uint64_t;
using real = double;
struct timestamp {
    uint64_t nsecs;
    timestamp(const uint64_t ns) : nsecs(ns) {}
    timestamp(const timestamp& other) : nsecs(other.nsecs) {}
    timestamp& operator=(const timestamp& other) {
        nsecs = other.nsecs;
        return *this;
    }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_integral_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    timestamp& operator=(const T val) {
        nsecs = static_cast<uint64_t>(val);
        return *this;
    }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_integral_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    operator T() { return static_cast<T>(nsecs); }
};

/**
 * Get the type as a string
 */
const std::string get_type_name(const char* type_name);
const char* get_type_label(type type_);

/**
 * Helper trait to detect if the type os atomic
 */
template<typename T> auto constexpr is_atomic = false;
template<typename T> auto constexpr is_atomic<std::atomic<T>> = true;

/**
 * Get the type from the typename
 */
template<typename T> type get_type_t() {
    if (std::is_same_v<T, string> ||
        std::is_same_v<T, stringp> ||
        std::is_convertible_v<T, stringp>) {
        return type::string;
    } else if (std::is_same_v<T, boolean>) {
        return type::boolean;
    } else if (!std::is_same_v<T, boolean> &&
               std::is_integral_v<T> &&
               std::is_arithmetic_v<T>) {
        if (std::is_signed_v<T> &&
            std::is_convertible_v<T, integer>) {
            return type::integer;
        } else if (std::is_unsigned_v<T> &&
                   std::is_convertible_v<T, uinteger>) {
            return type::uinteger;
        }
    } else if (std::is_same_v<T, real> ||
               std::is_floating_point_v<T>) {
        return type::real;
    } else if (std::is_same_v<T, timestamp>) {
        return type::timestamp;
    }
    std::string s("util::data::type: unknown data type: ");
    throw error(error::code::invalid_value, s + typeid(T).name());
}

/*
 * GCC does not define value_type in atomics until somewhere between
 * version 9 and version 11 of the compiler. Hack around the issue.
 *
 * On gcc that support value_type any atomic type is supported while
 * on gcc 8 only internal and double are suppored.
 */
#if defined(__GNUC__) && !defined(__clang__) && !defined(__rtems__)
#  include <features.h>
#  if __GNUC_PREREQ(10,0)
#define ATOMIC_VALUE_TYPE_SUPPORTED 1
#define T_value_type T::value_type
#  else
#define ATOMIC_VALUE_TYPE_SUPPORTED 0
#define T_value_type T::__integral_type
#  endif
#else
#define ATOMIC_VALUE_TYPE_SUPPORTED 1
#define T_value_type T::value_type
#endif

template<typename T,
         std::enable_if_t<
             is_atomic<T> &&
             !std::is_same_v<T, std::atomic<double>>, bool> = true>
type get_type() {
    return get_type_t<typename T_value_type>();
}
template<typename T,
         std::enable_if_t<std::is_same_v<T, std::atomic<double>>, bool> = true>
type get_type() {
    return get_type_t<real>();
}
template<typename T, std::enable_if_t<!is_atomic<T>, bool> = true>
type get_type() {
    return get_type_t<T>();
}

/**
 * Data type
 *
 * Integer data is stored as unsigned.
 */
struct variable {
private:
    const type type_;
public:
    union ud {
        string s;
        boolean b;
        uinteger u;
        real r;
        timestamp t;
        ud() : s() {}
        ~ud() {}
    } d;

    variable(const type type__);
    variable(const variable& orig);
    ~variable();

    type type_is() const;
    bool type_valid(type type_) const;
    template<typename T> bool type_valid() const;
    template<typename T> void check_type() const;

    void set(const std::string& val);
    void set(const char* val);
    std::string get() const;
    std::string get(const hint& hints) const;

    variable& operator=(const variable& var);
    bool operator==(const variable& var);
    bool operator!=(const variable& var);

    template<typename T> variable& operator=(const T& val);
    template<typename T> bool operator==(const T& val) const;
    template<typename T> bool operator!=(const T& val) const;
    template<typename T> bool operator<(const T& val) const;
    template<typename T> bool operator>(const T& val) const;
    template<typename T> bool operator<=(const T& val) const;
    template<typename T> bool operator>=(const T& val) const;

    operator string();
    operator boolean();
    operator integer();
    operator uinteger();
    operator real();
    operator timestamp();

    /*
     * Support direct size_t on 32bit systems.
     */
    #if __SIZEOF_SIZE_T__ == 4
    operator size_t();
    #endif

    /*
     * Use traits to select the approriate function.
     */

    /*
     * Set
     */
    template<
        typename T, std::enable_if_t<std::is_same_v<T, string> ||
                                     std::is_same_v<T, stringp> ||
                                     std::is_convertible_v<T, stringp>, bool> = true>
    void set(const T& val) { d.s = val; }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, boolean>, bool> = true>
    void set(const T& val) { d.b = val; }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_integral_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    void set(const T& val) { d.u = static_cast<uinteger>(val); }
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         !std::is_same_v<U, boolean> &&
                         std::is_integral_v<U> &&
                         std::is_arithmetic_v<U>, bool> = true>
    void set(const T& val) { d.u = static_cast<uinteger>(val.load()); }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, real> ||
                                     std::is_floating_point_v<T>, bool> = true>
    void set(const T& val) { d.r = val; }
    #if ATOMIC_VALUE_TYPE_SUPPORTED
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<U, real> ||
                          std::is_floating_point_v<U>), bool> = true>
    void set(const T& val) { d.r = val.load(); }
    #else
    template<
        typename T,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<T, std::atomic<real>> ||
                          std::is_floating_point_v<T>), bool> = true>
    void set(const T& val) { d.r = val.load(); }
    #endif
    template<
        typename T, std::enable_if_t<std::is_same_v<T, timestamp>, bool> = true>
    void set(const T& val) { d.t = val; }

    /*
     * Get
     */
    template<
        typename T, std::enable_if_t<std::is_same_v<T, string> ||
                                     std::is_same_v<T, stringp>, bool> = true>
    T get() const { return d.s; }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, boolean>, bool> = true>
    T get() const { return d.b; }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_integral_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    T get() const { return static_cast<T>(d.u); }
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         !std::is_same_v<U, boolean> &&
                         std::is_integral_v<U> &&
                         std::is_arithmetic_v<U>, bool> = true>
    U get() const { return static_cast<U>(d.u); }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, real> ||
                                     std::is_floating_point_v<T>, bool> = true>
    T get() const { return d.r; }
    #if ATOMIC_VALUE_TYPE_SUPPORTED
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<U, real> ||
                          std::is_floating_point_v<U>), bool> = true>
    U get() const { return d.r; }
    #else
    template<
        typename T,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<T, std::atomic<real>> ||
                          std::is_floating_point_v<T>), bool> = true>
    real get() const { return d.r; }
    #endif
    template<
        typename T, std::enable_if_t<std::is_same_v<T, timestamp>, bool> = true>
    T get() const { return d.t; }

    /*
     * Compare
     */
    template<
        typename T, std::enable_if_t<std::is_same_v<T, string> ||
                                     std::is_same_v<T, stringp> ||
                                     std::is_convertible_v<T, stringp>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return d.s < val; }
        if (op == '>') { return d.s > val; }
        return d.s == val;
    }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, boolean>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return d.b < val; }
        if (op == '>') { return d.b > val; }
        return d.b == val;
    }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_integral_v<T> &&
                                     std::is_signed_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    bool cmp(const T& val, const char op) const {
        integer i = static_cast<integer>(d.u);
        if (op == '<') { return i < val; }
        if (op == '>') { return i > val; }
        return i == val;
    }
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         !std::is_same_v<U, boolean> &&
                         std::is_integral_v<U> &&
                         std::is_signed_v<U> &&
                         std::is_arithmetic_v<U>, bool> = true>
    bool cmp(const T& val, const char op) const {
        integer i = static_cast<integer>(d.u);
        if (op == '<') { return i < val.load(); }
        if (op == '>') { return i > val.load(); }
        return i == val.load();
    }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_same_v<T, T> &&
                                     std::is_unsigned_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return d.u < val; }
        if (op == '>') { return d.u > val; }
        return d.u == val;
    }
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         !std::is_same_v<U, boolean> &&
                         std::is_integral_v<U> &&
                         std::is_unsigned_v<U> &&
                         std::is_arithmetic_v<U>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return d.u < val.load(); }
        if (op == '>') { return d.u > val.load(); }
        return d.u == val.load();
    }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, real> ||
                                     std::is_floating_point_v<T>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return d.r < val; }
        if (op == '>') { return d.r > val; }
        return d.r == val;
    }
    #if ATOMIC_VALUE_TYPE_SUPPORTED
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<U, real> ||
                          std::is_floating_point_v<U>), bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return d.r < val.load(); }
        if (op == '>') { return d.r > val.load(); }
        return d.r == val.load();
    }
    #else
    template<
        typename T,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<T, std::atomic<real>> ||
                          std::is_floating_point_v<T>), bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return d.r < val.load(); }
        if (op == '>') { return d.r > val.load(); }
        return d.r == val.load();
    }
    #endif
    template<
        typename T, std::enable_if_t<std::is_same_v<T, timestamp>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return d.t.nsecs < val.nsecs; }
        if (op == '>') { return d.t.nsecs > val.nsecs; }
        return d.t.nsecs == val.nsecs;
    }
};

template<typename T> bool variable::type_valid() const {
    return type_valid(get_type<T>());
}

template<typename T> void variable::check_type() const {
    if (!type_valid<T>()) {
        /* Use `c++filt -t` to demangle the type name */
        std::string s("util::data::type: invalid data type: ");
        s = s + get_type_name(typeid(T).name()) + " for " + get_type_label(type_);
        throw error(error::code::invalid_value, s);
    }
}

template<typename T> variable& variable::operator=(const T& val) {
    check_type<T>();
    set(val);
    return *this;
}

template<typename T> bool variable::operator==(const T& val) const {
    check_type<T>();
    return cmp(val, '=');
}

template<typename T> bool variable::operator!=(const T& val) const {
    check_type<T>();
    return !cmp(val, '=');
}

template<typename T> bool variable::operator<(const T& val) const {
    check_type<T>();
    return cmp(val, '<');
}

template<typename T> bool variable::operator>(const T& val) const {
    check_type<T>();
    return cmp(val, '>');
}

template<typename T> bool variable::operator<=(const T& val) const {
    check_type<T>();
    return !cmp(val, '>');
}

template<typename T> bool variable::operator>=(const T& val) const {
    check_type<T>();
    return !cmp(val, '<');
}
} // data
} // util
} // xia

std::ostream& operator<<(std::ostream& out, const xia::util::data::variable& var);
#endif // PIXIESDK_UTIL_DATA_H
