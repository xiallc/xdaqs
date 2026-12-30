/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2025 XIA LLC, All rights reserved.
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

/** @file error.hpp
 * @brief Defines an generic error handler.
 */

#ifndef PIXIESDK_UTIL_ERROR_HPP
#define PIXIESDK_UTIL_ERROR_HPP

#include <functional>
#include <sstream>

namespace xia {
/**
 * @brief Utilities to accomplish various needs in the SDK.
 */
namespace util {
namespace error {

/*
 * Type information to help with errors
 */
std::string demangle(const char* name);

template <class T>
std::string type(const T& t) {
    return demangle(typeid(t).name());
}

using output = std::function<void(const std::string&)>;
template<typename T> using runner = std::function<T()>;

using handle_type = uint32_t;
enum handle {
    all                   = 0xFFFFFFFF,
    xia_error             = 1U << 1,
    std_invalid_argument  = 1U << 2,
    std_runtime_error     = 1U << 3,
    std_bad_alloc         = 1U << 4,
    std_exception         = 1U << 5,
};
inline handle operator|(handle a, handle b) {
    return static_cast<handle>(
        static_cast<handle_type>(a) | static_cast<handle_type>(b));
}

void default_out(const std::string& s);
void std_out(const std::string& s);
void std_out_endl(const std::string& s);

template<typename T>
void output_message(T& msg, const std::string& str) {
    std::ostringstream oss;
    oss << msg << ": " << str;
    default_out(oss.str());
}

/*
 * Number of dots in the pass/fail line
 */
static constexpr size_t passfail_len = 40;

int handler(runner<void> run, handle errs = all, output out = default_out);

/*
 * Defaults to using stdout for the pass/fail messages
 */
int passfail(
  const std::string_view& msg, runner<void> run, bool multiline = false);

/*
 * Use if you want a different pass/fail output path
 */
void passfail_message(const std::string_view& msg);
void passfail_pass();
void passfail_fail();

template<typename T>
int passfail(
  const std::string_view& msg, runner<T> run, T expected, bool multiline = false) {
    auto run_ = [&run, &expected] () {
        auto val = run();
        if (val != expected) {
            throw std::runtime_error("function return invalid result");
        }
    };
    return passfail(msg, run_, multiline);
}

static inline int handler(runner<void> run, output out) {
    return handler(run, all, out);
}

template<typename T>
int handler(
  runner<T> run, T& val, handle errs = all, output out = default_out) {
    auto run_ = [&run, &val]() {
        val = run();
    };
    return handler(run_, errs, out);
}

} // namespace error
} // namespace util
} // namespace xia

#endif  //PIXIESDK_UTIL_ERROR_HPP
