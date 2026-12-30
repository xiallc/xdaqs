/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright (C) 2022 Contemporary Software Pty Ltd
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

#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include <cs/config.hpp>

#include <yaml-cpp/yaml.h>

namespace cs {
namespace config {
/*
 * YAML Loading support
 */
struct yaml_parser {
    store& store_;
    store::data_type& data;

    std::string source;
    std::string path;

    bool trace;

    yaml_parser(store& store_, store::data_type& data, bool trace);
    ~yaml_parser();

    void parse_file(const std::string& file, bool mandatory);
    void parse_string(const std::string& text);

    void parse(const YAML::Node& node, const bool is_seq);
    void parse_scalar(const YAML::Node& scalar, const bool is_seq);

    void add_value(const std::string& val, const bool is_seq);

    void up();
    void down(const std::string& node);

    static constexpr bool debug_trace = true;
};

yaml_parser::yaml_parser(store& store__, store::data_type& data_, bool trace_)
    : store_(store__), data(data_), trace(trace_) {
}

yaml_parser::~yaml_parser() {
}

void yaml_parser::parse_file(const std::string& file, bool mandatory) {
    try {
        auto config = YAML::LoadFile(file);
        source = file;
        path.clear();
        parse(config, false);
    } catch (YAML::BadFile& e) {
        if (mandatory) {
            std::string s("config");
            throw std::runtime_error(s + ": " + file + ": " + e.what());
        }
    } catch (YAML::Exception& e) {
        std::string s("config: ");
        throw std::runtime_error(s + ": " + file + ": " + e.what());
    } catch (...) {
        throw;
    }
}

void yaml_parser::parse_string(const std::string& text) {
    try {
        auto config = YAML::Load(text);
        source = "source";
        path.clear();
        parse(config, false);
    } catch (YAML::Exception& e) {
        std::string s("config: ");
        throw std::runtime_error(s + e.what());
    } catch (...) {
        throw;
    }
}

void yaml_parser::parse(const YAML::Node& node, const bool is_seq) {
    switch (node.Type()) {
        case YAML::NodeType::Null:
            break;
        case YAML::NodeType::Scalar:
            parse_scalar(node, is_seq);
            break;
        case YAML::NodeType::Sequence:
            for (size_t s = 0; s < node.size(); ++s) {
                parse(node[s], true);
            }
            break;
        case YAML::NodeType::Map:
            for(auto ni = node.begin(); ni != node.end(); ++ni) {
                const auto key = ni->first;
                const auto val = ni->second;
                down(key.as<std::string>());
                parse(val, false);
                up();
            }
            break;
        case YAML::NodeType::Undefined:
            break;
    }
}

void yaml_parser::parse_scalar(const YAML::Node& scalar, const bool is_seq) {
    std::ostringstream oss;
    oss << scalar;
    add_value(oss.str(), is_seq);
    if (store_.trace) {
        auto mark = scalar.Mark();
        std::cout << "config::add: " << path << " = " << oss.str()
                  << " (" << source << ':'
                  << mark.line + 1 << ':' << mark.column + 1 << ')'
                  << std::endl;
    }
}

void yaml_parser::add_value(const std::string& val, const bool is_seq) {
    store_.update_trace(path, val);
    auto vi = data.try_emplace(path);
    auto& vals = (*std::get<0>(vi)).second;
    if (!vals.empty() && (vals[0].is_seq != is_seq)) {
        std::string s("config::add: mixed scalar and array: ");
        throw std::runtime_error(s + path);
    }
    vals.emplace_back(value(val, is_seq));
}

void yaml_parser::up() {
    auto const last_dot = path.find_last_of('.');
    if (last_dot == std::string::npos) {
        path.clear();
    } else {
        path.erase(last_dot);
    }
}

void yaml_parser::down(const std::string& node) {
    if (!path.empty()) {
        path += '.';
    }
    path += node;
}

static void merge_data(store::data_type& data, store::data_type& overlay) {
    for (auto n : overlay) {
        auto& path = std::get<0>(n);
        auto& ovals = std::get<1>(n);
        auto vi = data.find(path);
        if (vi == data.end()) {
            auto nvi = data.try_emplace(path);
            vi = std::get<0>(nvi);
        }
        auto& dvals = std::get<1>(*vi);
        if (!ovals.empty() && !dvals.empty() &&
            (ovals[0].is_seq != dvals[0].is_seq)) {
            std::string s("config::merge: mixed scalar and array: ");
            throw std::runtime_error(s + path);
        }
        if (ovals[0].is_seq || dvals.empty()) {
            for (auto& val : ovals) {
                dvals.emplace_back(value(val));
            }
        } else {
            /* Values contain only conts data */
            dvals.clear();
            dvals.emplace_back(ovals[0]);
        }
    }
}

static value::boolean make_boolean(const char* val_str) {
    value::boolean val = val_str != nullptr;
    if (val) {
        if (std::strcmp(val_str, "true") != 0 &&
            std::strcmp(val_str, "True") != 0 &&
            std::atoi(val_str) != 1) {
            val = false;
        }
    }
    return val;
}

static value::uinteger make_integer(const char* val_str) {
    value::integer val = 0;
    if (val_str != nullptr) {
        if (std::strcmp(val_str, "true") == 0 ||
            std::strcmp(val_str, "True") == 0) {
            val = 1LL;
        } else {
            char* end = nullptr;
            val = ::strtoll(val_str, &end, 0);
            if (end != nullptr && *end != '\0' && *end != '.') {
                val = 0LL;
            }
        }
    }
    return val;
}

static value::uinteger make_uinteger(const char* val_str) {
    value::uinteger val = 0;
    if (val_str != nullptr) {
        if (std::strcmp(val_str, "true") == 0 ||
            std::strcmp(val_str, "True") == 0) {
            val = 1ULL;
        } else {
            char* end = nullptr;
            val = ::strtoull(val_str, &end, 0);
            if (end != nullptr && *end != '\0' && *end != '.') {
                val = 0ULL;
            }
        }
    }
    return val;
}

static value::real make_real(const char* val_str) {
    value::real val = 0;
    if (val_str != nullptr) {
        if (std::strcmp(val_str, "true") == 0 ||
            std::strcmp(val_str, "True") == 0) {
            val = 1.0;
        } else {
            char* end = nullptr;
            val = ::strtod(val_str, &end);
            if (end != nullptr && *end != '\0') {
                val = 0.0;
            }
        }
    }
    return val;
}

value::value(const std::string val, const bool is_seq_)
    : is_seq(is_seq_),
      s(val),
      b(make_boolean(val.c_str())),
      i(make_integer(val.c_str())),
      u(make_uinteger(val.c_str())),
      r(make_real(val.c_str())) {
}

value::value(const char* val, const bool is_seq_)
    : is_seq(is_seq_),
      s(val),
      b(make_boolean(val)),
      i(make_integer(val)),
      u(make_uinteger(val)),
      r(make_real(val)) {
}

void value::output(std::ostream& out) const {
    out << "s=" << s
        << ", b=" << (const char*)(b ? "true" : "false")
        << ", i=" << static_cast<int64_t>(i)
        << ", u=" << u
        << ", r=" << r;
}

static void add_value(
    store::data_type& data, const std::string& key, const value& val) {
    auto vi = data.try_emplace(key);
    auto& vals = (*std::get<0>(vi)).second;
    if (!vals.empty() && (vals[0].is_seq != val.is_seq)) {
        std::string s("config::add: mixed scalar and array: ");
        throw std::runtime_error(s + key);
    }
    if (vals.empty() || val.is_seq) {
        vals.emplace_back(val);
    } else {
        /* Values contain only conts data */
        vals.clear();
        vals.emplace_back(val);
    }
}

static bool check(
    store::lock_type& lock, const store::data_type& data, const char* key) {
    store::lock_guard_type guard(lock);
    return data.find(key) != data.end();
}

store::store(const std::string trace_key_)
    : trace_key(trace_key_), trace(false) {
}

store::store() : trace_key("cs.config.trace"), trace(false) {
}

void store::load(const std::string file, bool mandatory) {
    yaml_parser yaml(*this, data, true);
    yaml.parse_file(file, mandatory);
}

void store::load_string(const std::string text) {
    yaml_parser yaml(*this, data, true);
    yaml.parse_string(text);
}

void store::load_overlay(const std::string file) {
    data_type overlay;
    yaml_parser yaml(*this, overlay, true);
    yaml.parse_file(file, false);
    merge_data(data, overlay);
}

void store::load_overlay_text(const std::string text) {
    data_type overlay;
    yaml_parser yaml(*this, overlay, true);
    yaml.parse_string(text);
    merge_data(data, overlay);
}

void store::destroy() {
    data.clear();
}

void store::add(const std::string& key, const value& val) {
    lock_guard_type guard(lock);
    add_value(data, key, val);
}

bool store::exists(const std::string key) {
    return check(lock, data, key.c_str());
}

bool store::exists(const char* key) {
    return check(lock, data, key);
}

bool store::existsf(const char* key, ...) {
    va_list ap;
    va_start(ap, key);
    auto r = existsf(key, ap);
    va_end(ap);
    return r;
}

bool store::existsf(const char* key, va_list ap) {
    char key_str[128];
    size_t len = ::vsnprintf(key_str, sizeof(key_str), key, ap);
    if (len >= sizeof(key_str)) {
        std::string s("config::get: key too big: ");
        throw std::runtime_error(s + key);
    }
    return check(lock, data, key_str);
}

bool store::has(const std::string key) {
    return find(key) != end();
}

bool store::has(const char* key) {
    return find(key) != end();
}

bool store::hasf(const char* key, ...) {
    va_list ap;
    va_start(ap, key);
    auto r = hasf(key, ap);
    va_end(ap);
    return r;
}

bool store::hasf(const char* key, va_list ap) {
    char key_str[128];
    size_t len = ::vsnprintf(key_str, sizeof(key_str), key, ap);
    if (len >= sizeof(key_str)) {
        std::string s("config::has: key too big: ");
        throw std::runtime_error(s + key);
    }
    return has(key_str);
}

const value& store::get(const std::string key) {
    return get(key.c_str());
}

const value& store::get(const char* key) {
    auto& r = gets(key);
    return r[0];
}

const value& store::getf(const char* key, ...) {
    va_list ap;
    va_start(ap, key);
    auto& r = getf(key, ap);
    va_end(ap);
    return r;
}

const value& store::getf(const char* key, va_list ap) {
    char key_str[128];
    size_t len = ::vsnprintf(key_str, sizeof(key_str), key, ap);
    if (len >= sizeof(key_str)) {
        std::string s("config::get: key too big: ");
        throw std::runtime_error(s + key);
    }
    return get(key_str);
}

const values& store::gets(const std::string key) {
    return gets(key.c_str());
}

const values& store::gets(const char* key) {
    lock_guard_type guard(lock);
    auto di = data.find(key);
    if (di == data.end()) {
        std::string s("config::store: invalid key: ");
        throw std::runtime_error(s + key);
    }
    return (*di).second;
}

const values& store::getsf(const char* key, ...) {
    va_list ap;
    va_start(ap, key);
    auto& r = getsf(key, ap);
    va_end(ap);
    return r;
}

const values& store::getsf(const char* key, va_list ap) {
    char key_str[128];
    size_t len = ::vsnprintf(key_str, sizeof(key_str), key, ap);
    if (len >= sizeof(key_str)) {
        std::string s("config::get: key too big: ");
        throw std::runtime_error(s + key);
    }
    return gets(key_str);
}

store::iterator::iterator(
    const data_type& data_, const std::string str, bool is_regex)
    : data(data_.begin()), data_end(data_.end()), has_regex(false) {
    if (!str.empty()) {
        if (!is_regex) {
            start_of_key = str;
        } else {
            has_regex = true;
            key_match = str;
        }
        find_next();
    }
}

store::iterator::iterator(
    const store::iterator::data_iterator& begin,
    const store::iterator::data_iterator& end)
    : data(begin), data_end(end), has_regex(false) {
}

store::iterator::reference store::iterator::operator*() const {
    return *data;
}

store::iterator::pointer store::iterator::operator->() {
    return &(*data);
}

store::iterator& store::iterator::operator++() {
    data++;
    find_next();
    return *this;
}

store::iterator store::iterator::operator++(int) {
    iterator pre = *this;
    data++;
    find_next();
    return pre;
}

void store::iterator::find_next() {
    if (!start_of_key.empty()) {
        while (data != data_end) {
            auto& key = std::get<0>(*data);
            if (key.find(start_of_key, 0) == 0) {
                break;
            }
            ++data;
        }
    } else if (has_regex) {
        while (data != data_end) {
            auto& name = std::get<0>(*data);
            if (std::regex_search(name, key_match)) {
                break;
            }
            ++data;
        }
    }
}

store::iterator store::find(const std::string start_of_key) {
    return iterator(data, start_of_key);
}

store::iterator store::search(const std::string regex) {
    return iterator(data, regex, true);
}

void store::update_trace(const std::string& key, const std::string& val) {
    if (key == trace_key) {
        if (val == "true" || val == "1") {
            trace = true;
        } else if (val == "false" || val == "0") {
            trace = false;
        }
    }
}
}  // namespace config
}  // namespace cs

std::ostream& operator<<(std::ostream& out, const cs::config::value& value) {
    value.output(out);
    return out;
}

std::ostream& operator<<(std::ostream& out, const cs::config::values& values) {
    bool first = true;
    for (const auto& value : values) {
        if (!first) {
            out << ',';
        }
        first = false;
        out << '(';
        value.output(out);
        out << ')';
    }
    return out;
}
