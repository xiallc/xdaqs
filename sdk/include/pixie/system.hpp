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

/** @file system.hpp
 * @brief System interfaces.
 */

#ifndef PIXIE_SYSTEM_H
#define PIXIE_SYSTEM_H

#include <cs/config.hpp>

#include <pixie/format.hpp>

namespace xia {
namespace pixie {
namespace system {
namespace config {
using value = cs::config::value;
using values = cs::config::values;
using store = cs::config::store;

#if defined(_MSC_VER) && defined(_WIN32)
#define SYSCONFIG_FORMAT(_fmtpos, _appos)
#else
#define SYSCONFIG_FORMAT(_fmtpos, _appos) \
          __attribute__((__format__(__printf__, _fmtpos, _appos)))
#endif

void load();
void load_confs();
void load_user();
void load_overlay(const std::string text);

/*
 * Path exists
 */
bool exists(const std::string name);
bool exists(const char* name);
bool existsf(const char* name, ...) SYSCONFIG_FORMAT(1, 2);
bool existsf(const char* name, va_list ap);

/*
 * Has path.
 */
bool has(const std::string name);
bool has(const char* name);
bool hasf(const char* name, ...) SYSCONFIG_FORMAT(1, 2);
bool hasf(const char* name, va_list ap);

const value& get(const std::string name);
const value& get(const char* name);
const value& getf(const char* name, ...) SYSCONFIG_FORMAT(1, 2);
const value& getf(const char* name, va_list ap);

const values& gets(const std::string name);
const values& gets(const char* name);
const values& getsf(const char* name, ...) SYSCONFIG_FORMAT(1, 2);
const values& getsf(const char* name, va_list ap);

store::iterator begin();
store::iterator end();
store::iterator find(const std::string partial);
store::iterator search(const std::string regex);

void config_to_json(
    xia::pixie::format::json& config_json, std::string val, std::string names);

/*
 * Destroy is for testing
 */
void destroy();
} // config
} // system
} // pixie
} // xia

#endif // PIXIE_SYSTEM_H
