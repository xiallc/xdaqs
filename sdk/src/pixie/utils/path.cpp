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

/** @file path.cpp
 * @brief Defines utility functions and data structures related to filepaths useful throughout the SDK.
 */

#include <algorithm>
#include <cstring>
#include <filesystem>

#include <pixie/os_compat.h>

#include <pixie/error.hpp>
#include <pixie/utils/path.hpp>

namespace xia {
namespace util {
namespace path {
#ifdef XIA_PIXIE_WINDOWS
const char path_sep =  '\\';
static const char* valid_path_seps = "/\\";
#else
const char path_sep =  '/';
static const char* valid_path_seps = "/";
#endif

void find_files(
    const std::string path, paths& files_, const std::string& ext,
    bool ignore_error, size_t depth) {
    if (depth > 100) {
        if (!ignore_error) {
            throw std::runtime_error("file find path too deep: " + path);
        }
        return;
    }
    if (depth == 0) {
        files_.clear();
    }
    try {
        for (auto const& entry : std::filesystem::directory_iterator{path}) {
            if (entry.is_directory()) {
                find_files(
                    entry.path().string(), files_, ext, ignore_error, depth + 1);
            } else if (entry.is_regular_file()) {
                std::string name = entry.path().string();
                if (name.size() > ext.size() &&
                    name.compare(name.size() - ext.size(),
                                 ext.size(), ext) == 0) {
                    files_.push_back(join(path, {name}));
                }
            }
        }
    } catch (...) {
        if (!ignore_error) {
            throw;
        }
    }
}

const std::string basename(const std::string& name) {
    size_t b = name.find_last_of(valid_path_seps);
    if (b != std::string::npos) {
        return name.substr(b + 1);
    }
    return name;
};

const std::string dirname(const std::string& name) {
    size_t b = name.find_last_of(valid_path_seps);
    if (b != std::string::npos) {
        return name.substr(0, b);
    }
    return name;
};

const std::string extension(const std::string& name) {
    size_t d = name.find_last_of('.');
    if (d != std::string::npos) {
        return name.substr(d + 1);
    }
    return name;
}

const std::string join(const std::string path_, const paths& paths_) {
    auto pi = std::rbegin(paths_);
    while (pi != std::rend(paths_)) {
        auto& p = *pi++;
#ifdef XIA_PIXIE_WINDOWS
        if (p.length() > 1 && p[1] == ':') {
            break;
        }
#else /* XIA_PIXIE_WINDOWS */
        if (!p.empty() && p[0] == '/') {
            break;
        }
#endif /* XIA_PIXIE_WINDOWS */
    }
    std::string ret;
    if (pi == std::rend(paths_)) {
        ret = path_ + path_sep;
    }
    do {
        auto& p = *--pi;
        if (!ret.empty() && ret.back() != path_sep && (p.empty() || p[0] != path_sep)) {
            ret += path_sep;
        }
        if (!p.empty()) {
            ret += p;
        }
    } while (pi != std::rbegin(paths_));
    return ret;
}

bool exists(const std::string& path) {
    return std::filesystem::exists(path);
}

bool isfile(const std::string& path) {
    return std::filesystem::is_regular_file(path);
}

bool isdir(const std::string& path) {
    return std::filesystem::is_directory(path);
}
}
}
}
