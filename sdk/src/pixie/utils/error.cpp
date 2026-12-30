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

#include <sstream>

#if defined(__GNUC__) || defined(__clang__)
#include <cxxabi.h>
#endif

#include <pixie/error.hpp>
#include <pixie/log.hpp>
#include <pixie/utils/error.hpp>

namespace xia {
namespace util {
namespace error {

/*
 * See https://stackoverflow.com/questions/281818/unmangling-the-result-of-stdtype-infoname
 */
std::string demangle(const char* name) {
#if defined(__GNUC__) || defined(__clang__)
    /* some arbitrary value to eliminate the compiler warning */
    int status = -4;
    /* enable c++11 by passing the flag -std=c++11 to g++ */
    std::unique_ptr<char, void(*)(void*)> res {
        abi::__cxa_demangle(name, NULL, NULL, &status),
        std::free
    };
    return (status == 0) ? res.get() : name;
#else
    /* Assume already demangled */
    return name;
#endif
}

void default_out(const std::string& s) {
    xia_log(xia::log::error) << s;
};

void std_out(const std::string& s) {
    std::cout << s << std::flush;
};

void std_out_endl(const std::string& s) {
    std::cout << s << std::endl << std::flush;
};

int handler(std::function<void()> run, handle errs, output out) {
    int rc = 0;
    try {
        run();
    } catch (xia::pixie::error::error& e) {
        if ((errs & handle::xia_error) != 0) {
            std::ostringstream oss;
            oss << e << ' ';
            out(oss.str());
            rc = e.return_code();
        } else {
            throw;
        }
    } catch (std::invalid_argument& e) {
        if ((errs & handle::std_invalid_argument) != 0) {
            std::ostringstream oss;
            oss << "invalid argument: " << e.what() << ' ';
            out(oss.str());
            rc = xia::pixie::error::return_code_bad_alloc_error();
        } else {
            throw;
        }
    } catch (std::runtime_error& e) {
        if ((errs & handle::std_runtime_error) != 0) {
            std::ostringstream oss;
            oss << "runtime: " << e.what() << ' ';
            out(oss.str());
            rc = xia::pixie::error::return_code_bad_alloc_error();
        } else {
            throw;
        }
    } catch (std::bad_alloc& e) {
        if ((errs & handle::std_bad_alloc) != 0) {
            std::ostringstream oss;
            oss << "bad allocation: " << e.what() << ' ';
            out(oss.str());
            rc = xia::pixie::error::return_code_bad_alloc_error();
        } else {
            throw;
        }
    } catch (std::exception& e) {
        if ((errs & handle::std_exception) != 0) {
            std::ostringstream oss;
            oss << type(e) << ": " << e.what() << ' ';
            out(oss.str());
            rc = xia::pixie::error::return_code_unknown_error();
        } else {
            throw;
        }
    }
    return rc;
}

void passfail_message(const std::string_view& msg) {
    size_t len = msg.size();
    if (len >= passfail_len) {
        len = 2;
    } else {
        len = passfail_len - len;
    }
    std::cout << msg << ' ';
    while (len-- > 0) {
        std::cout << '.';
    }
    std::cout << ' ' << std::flush;
}

void passfail_pass() {
    std::cout << "PASS" << std::endl << std::flush;
}

void passfail_fail() {
    std::cout << "FAILURE" << std::endl << std::flush;
}

int passfail(const std::string_view& msg, runner<void> run, bool multiline) {
    std::string str;
    auto out = [&str](const std::string& s) {
        str += s;
    };
    if (multiline) {
        std::cout << msg << ':' << std::endl;
    } else {
        passfail_message(msg);
    }
    int rc = handler(run, all, out);
    if (multiline) {
        passfail_message(msg);
    }
    if (rc == 0) {
        passfail_pass();
    } else  {
        passfail_fail();
        if (!str.empty()) {
            std::cout << "  error: " << str << std::endl << std::flush;
        }
    }
    return rc;
}

} // namespace error
} // namespace util
} // namespace xia
