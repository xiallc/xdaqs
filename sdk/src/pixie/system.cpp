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

#include <algorithm>
#include <filesystem>

#include <stdarg.h>

#include <pixie/commands.hpp>
#include <pixie/log.hpp>
#include <pixie/system.hpp>
#include <pixie/utils/error.hpp>

#include <iostream>

namespace xia {
namespace pixie {
namespace system {
namespace config {

static store data("system.config.trace");

void load() {
    data.load("/active/config.yaml");
    xia::logging::set_level();
}

void load_confs() {
    util::error::output out = [](const std::string& s) {
        std::cerr << "error: load_confs: " << s << std::endl;
        xia_log(xia::log::error) << "load_confs: " << s;
    };

    auto loader = []() {
        const auto& active = get("system.config.cfw.path").get<std::string>();
        std::vector<std::string> cfws;
        if (std::filesystem::exists(active)) {
            for (const auto& item : std::filesystem::directory_iterator(active)) {
                cfws.push_back(item.path().string());
            }
            std::sort(cfws.begin(), cfws.end());
            for (auto& cfw : cfws) {
                data.load_overlay(cfw);
            }
        }
    };
    util::error::handler(loader, util::error::handle::all, out);
    xia::logging::set_level();
}

void load_user() {
    /*
     * This is to be called after the system config has been loaded
     */
    if (!data.data.empty()) {
        std::filesystem::path path = "user-config.yaml";
        if (has("system.config.user-config")) {
            if (exists("system.config.user-config.name")) {
                path = get("system.config.user-config.name").get<std::string>();
            }
            if (exists("platform.root")) {
                path = get("platform.root").get<std::string>() / path;
            }
        }
        data.load_overlay(path.string());
    }
    xia::logging::set_level();
}

void load_overlay(const std::string text) {
    if (!text.empty()) {
        data.load_overlay_text(text);
    }
}

bool exists(const std::string name) {
    return data.exists(name);
}

bool exists(const char* name) {
    return data.exists(name);
}

bool existsf(const char* name, ...) {
    va_list ap;
    va_start(ap, name);
    auto r = data.existsf(name, ap);
    va_end(ap);
    return r;
}

bool existsf(const char* name, va_list ap) {
    return data.existsf(name, ap);
}

bool has(const std::string name) {
    return data.has(name);
}

bool has(const char* name) {
    return data.has(name);
}

bool hasf(const char* name, ...) {
    va_list ap;
    va_start(ap, name);
    auto r = data.hasf(name, ap);
    va_end(ap);
    return r;
}

bool hasf(const char* name, va_list ap) {
    return data.hasf(name, ap);
}

const value& get(const std::string name) {
    return get(name.c_str());
}

const value& get(const char* name) {
    return data.get(name);
}

const value& getf(const char* name, ...) {
    va_list ap;
    va_start(ap, name);
    auto& r = data.getf(name, ap);
    va_end(ap);
    return r;
}

const value& getf(const char* name, va_list ap) {
    return data.getf(name, ap);
}

const values& gets(const std::string name) {
    return gets(name.c_str());
}

const values& gets(const char* name) {
    return data.gets(name);
}

const values& getsf(const char* name, ...) {
    va_list ap;
    va_start(ap, name);
    auto& r = data.getsf(name, ap);
    va_end(ap);
    return r;
}

const values& getsf(const char* name, va_list ap) {
    return data.getsf(name, ap);
}

store::iterator begin() {
    return data.begin();
}

store::iterator end() {
    return data.end();
}

store::iterator find(const std::string partial) {
    return data.find(partial);
}

store::iterator search(const std::string regex) {
    return data.search(regex);
}

void config_to_json(
    xia::pixie::format::json& config_json, std::string val, std::string names) {
    if (!names.empty()) {
        auto n = names.find_first_of(mib::mibsep);
        if (n == std::string::npos) {
            xia::util::string::dequote(val);
            config_json[names] = val;
        } else {
            auto name = names.substr(0, n);
            names = names.substr(n + 1);
            config_to_json(config_json[name], val, names);
        }
    }
}

void destroy() {
    data.destroy();
}

static void config(command::context& context) {
    auto& out = context.opts.out;
    auto config_opt = context.cmd.get_arg();
    auto items = pixie::system::config::begin();
    if (!config_opt.empty()) {
        items = pixie::system::config::search(config_opt);
    }
    while (items != pixie::system::config::end()) {
        bool list = false;
        out << items->first << ":";
        for (auto item : items->second) {
            if (list) {
                out << ",";
            }
            out << " " << item.get<std::string>();
            list = true;
        }
        out << std::endl;
        items++;
    }
}

static void config_comp(command::context& , command::completion& ) {
}

static const command::definition config_cmd = {
    false,
    "System", "/sys/config",
    command_handers(config),
    {"init", "probe"},
    0, 4, 0,
    {command_opt_decl("j")},
    "[config]",
    "System configuration"
};

static command::registar config_register(config_cmd);
} // config
} // system
} // pixie
} // xia
