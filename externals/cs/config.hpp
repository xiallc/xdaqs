/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright (C) 2024 Contemporary Software Pty Ltd
 * All rights reserved.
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

#ifndef CS_CONFIG_HPP
#define CS_CONFIG_HPP

#include <atomic>
#include <iterator>
#include <map>
#include <mutex>
#include <regex>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace cs {
namespace config {

/**
 * Helper trait to detect if the type os atomic
 */
template<typename T> auto constexpr is_atomic = false;
template<typename T> auto constexpr is_atomic<std::atomic<T>> = true;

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

/**
 * @brief Configuration value
 */
struct value {
    enum struct type {
        string,         /**< ASCII nul terminated string */
        boolean,        /**< True or false logic value */
        integer,        /**< Signed integer at least 64 bits in size*/
        uinteger,       /**< Unsigned integer at least 64 bits in size  */
        real            /**< Real number */
    };

    using string = std::string;
    using string_view = std::string_view;
    using stringp = const char*;
    using boolean = bool;
    using integer = int64_t;
    using uinteger = uint64_t;
    using real = double;

    value(const std::string value, const bool is_seq = false);
    value(const char* value, const bool is_seq = false);

    /*
     * Is this value is part of an array?
     */
    const bool is_seq;

    /*
     * All values are set. You need to know which is valid for the
     * key.
     */
    const string s;
    const boolean b;
    const integer i;
    const uinteger u;
    const real r;

    void output(std::ostream& out) const;

    template<typename T> bool operator==(const T& val) const;
    template<typename T> bool operator!=(const T& val) const;
    template<typename T> bool operator<(const T& val) const;
    template<typename T> bool operator>(const T& val) const;
    template<typename T> bool operator<=(const T& val) const;
    template<typename T> bool operator>=(const T& val) const;

    /*
     * Get
     */
    template<
        typename T, std::enable_if_t<std::is_same_v<T, string>, bool> = true>
    T get() const { return s; }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, string_view>, bool> = true>
    T get() const { return s; }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, stringp>, bool> = true>
    T get() const { return s.c_str(); }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, boolean>, bool> = true>
    T get() const { return b; }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_integral_v<T> &&
                                     std::is_signed_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    T get() const { return i; }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_integral_v<T> &&
                                     std::is_unsigned_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    T get() const { return u; }
    #if 0
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         !std::is_same_v<U, boolean> &&
                         std::is_integral_v<U> &&
                         std::is_arithmetic_v<U>, bool> = true>
    U get() const { return static_cast<U>(u); }
    #endif
    template<
        typename T, std::enable_if_t<std::is_same_v<T, real> ||
                                     std::is_floating_point_v<T>, bool> = true>
    T get() const { return r; }
    #if ATOMIC_VALUE_TYPE_SUPPORTED
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<U, real> ||
                          std::is_floating_point_v<U>), bool> = true>
    U get() const { return r; }
    #else
    template<
        typename T,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<T, std::atomic<real>> ||
                          std::is_floating_point_v<T>), bool> = true>
    real_type get() const { return r; }
    #endif

    /*
     * Compare
     */
    template<
        typename T, std::enable_if_t<std::is_same_v<T, string> ||
                                     std::is_same_v<T, string_view> ||
                                     std::is_same_v<T, stringp> ||
                                     std::is_convertible_v<T, stringp>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return s < val; }
        if (op == '>') { return s > val; }
        return s == val;
    }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, boolean>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return b < val; }
        if (op == '>') { return b > val; }
        return b == val;
    }
    template<
        typename T, std::enable_if_t<!std::is_same_v<T, boolean> &&
                                     std::is_integral_v<T> &&
                                     std::is_signed_v<T> &&
                                     std::is_arithmetic_v<T>, bool> = true>
    bool cmp(const T& val, const char op) const {
        integer i = static_cast<integer>(u);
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
        integer i = static_cast<integer>(u);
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
        if (op == '<') { return u < val; }
        if (op == '>') { return u > val; }
        return u == val;
    }
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         !std::is_same_v<U, boolean> &&
                         std::is_integral_v<U> &&
                         std::is_unsigned_v<U> &&
                         std::is_arithmetic_v<U>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return u < val.load(); }
        if (op == '>') { return u > val.load(); }
        return u == val.load();
    }
    template<
        typename T, std::enable_if_t<std::is_same_v<T, real> ||
                                     std::is_floating_point_v<T>, bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return r < val; }
        if (op == '>') { return r > val; }
        return r == val;
    }
    #if ATOMIC_VALUE_TYPE_SUPPORTED
    template<
        typename T, typename U = typename T_value_type,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<U, real> ||
                          std::is_floating_point_v<U>), bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return r < val.load(); }
        if (op == '>') { return r > val.load(); }
        return r == val.load();
    }
    #else
    template<
        typename T,
        std::enable_if_t<is_atomic<T> &&
                         (std::is_same_v<T, std::atomic<real>> ||
                          std::is_floating_point_v<T>), bool> = true>
    bool cmp(const T& val, const char op) const {
        if (op == '<') { return r < val.load(); }
        if (op == '>') { return r > val.load(); }
        return r == val.load();
    }
    #endif
};

template<typename T> bool value::operator==(const T& val) const {
    return cmp<T>(val, '=');
}

template<typename T> bool value::operator!=(const T& val) const {
    return !cmp<T>(val, '=');
}

template<typename T> bool value::operator<(const T& val) const {
    return cmp<T>(val, '<');
}

template<typename T> bool value::operator>(const T& val) const {
    return cmp<T>(val, '>');
}

template<typename T> bool value::operator<=(const T& val) const {
    return !cmp<T>(val, '>');
}

template<typename T> bool value::operator>=(const T& val) const {
    return !cmp<T>(val, '<');
}

using values = std::vector<value>;

#if defined(_MSC_VER) && defined(_WIN32)
#define CONFIG_FORMAT(_fmtpos, _appos)
#else
#define CONFIG_FORMAT(_fmtpos, _appos) \
          __attribute__((__format__(__printf__, _fmtpos + 1, _appos + 1)))
#endif

/**
 * @brief Configuration store
 *
 * The data store is a map of values to support scalars.
 */
struct store {
    using lock_type = std::mutex;
    using lock_guard_type =std::lock_guard<lock_type>;

    using key_type = const std::string;
    using data_type = std::map<key_type, values>;

    lock_type lock;
    data_type data;

    const std::string trace_key;
    bool trace;

    store(const std::string trace_key);
    store();

    void load(const std::string file, bool mandatory = true);
    void load_string(const std::string text);

    void load_overlay(const std::string file);
    void load_overlay_text(const std::string text);

    void destroy();

    void add(const std::string& key, const value& val);

    bool exists(const std::string key);
    bool exists(const char* key);
    bool existsf(const char* key, ...) CONFIG_FORMAT(1, 2);
    bool existsf(const char* key, va_list ap);

    bool has(const std::string key);
    bool has(const char* key);
    bool hasf(const char* key, ...) CONFIG_FORMAT(1, 2);
    bool hasf(const char* key, va_list ap);

    const value& get(const std::string key);
    const value& get(const char* key);
    const value& getf(const char* key, ...) CONFIG_FORMAT(1, 2);
    const value& getf(const char* key, va_list ap);

    const values& gets(const std::string key);
    const values& gets(const char* key);
    const values& getsf(const char* key, ...) CONFIG_FORMAT(1, 2);
    const values& getsf(const char* key, va_list ap);

    /*
     * Iterator with a regular expression
     */
    struct iterator {
        using iterator_category = std::forward_iterator_tag;
        using difference_type = int;
        using value_type = data_type::value_type;
        using pointer = const value_type*;
        using reference = const value_type&;
        using data_iterator = data_type::const_iterator;

        iterator(
            const data_type& data,
            const std::string str = "",
            bool is_regex = false);
        iterator(
            const data_iterator& begin, const data_iterator& end);
        reference operator*() const;
        pointer operator->();
        iterator& operator++();
        iterator operator++(int);
        friend bool operator==(const iterator& a, const iterator& b) {
            return a.data == b.data;
        }
        friend bool operator!=(const iterator& a, const iterator& b) {
            return a.data != b.data;
        }

    private:

        void find_next();

        data_iterator data;
        data_iterator data_end;
        std::string start_of_key;
        bool has_regex;
        std::regex key_match;
    };

    inline iterator begin();
    inline iterator end();
    iterator find(const std::string start_of_key);
    iterator search(const std::string regex);

    void update_trace(const std::string& key, const std::string& val);
};

store::iterator store::begin() {
    return iterator(data.begin(), data.end());
}

store::iterator store::end() {
    return iterator(data.end(), data.end());
}
}  // namespace config
}  // namespace cs

std::ostream& operator<<(std::ostream& out, const cs::config::value& value);
std::ostream& operator<<(std::ostream& out, const cs::config::values& values);

#endif /* CS_CONFIG_HPP */
