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

/** @file data.cpp
 * @brief A variable for different types
 */

#include <fstream>
#include <iomanip>

#include <pixie/utils/data.hpp>
#include <pixie/utils/time.hpp>

#if defined(__GNUC__) || defined(__clang__)
#include <cxxabi.h>
#endif

#if defined(__rtems__)
extern "C" { time_t timegm(struct tm *tm); }
#endif

namespace xia {
namespace util {
namespace data {

static constexpr hint::flags_type fmt_mask = 0x1f;
static constexpr hint::flags_type fmt_base = 0;
static constexpr hint::flags_type fmt_width_mask = 0x1f;
static constexpr hint::flags_type fmt_width_base = 5;
static constexpr hint::flags_type fmt_defaults_val = 0;
static constexpr hint::flags_type fmt_no_quotes_val = 1;
static constexpr hint::flags_type fmt_boolnum_val = 2;
static constexpr hint::flags_type fmt_dec_val = 3;
static constexpr hint::flags_type fmt_oct_val = 4;
static constexpr hint::flags_type fmt_hex_val = 5;
static constexpr hint::flags_type fmt_fixed_val = 6;
static constexpr hint::flags_type fmt_iso8601_val = 7;

const std::string get_type_name(const char* type_name) {
    std::string r;
#if defined(__GNUC__) || defined(__clang__)
    int status;
    char* rname = abi::__cxa_demangle(type_name, nullptr, nullptr, &status);
    if (status == 0) {
        r = rname;
        std::free(rname);
    } else {
        r = type_name;
    }
#else
    /* Assume already demangled */
    r = type_name;
#endif
    return r;
}

const char* get_type_label(type type_) {
    switch (type_) {
        case type::string:
            return "string";
        case type::boolean:
            return "boolean";
        case type::integer:
            return "integer";
        case type::uinteger:
            return "uinteger";
        case type::real:
            return "real";
        case type::timestamp:
            return "timestamp";
        default:
            return "unknown";
    }
}

hint::hint() : flags(0) {
}

void hint::set(hint::hint_flag hint_) {
    switch (hint_) {
        case hint::fmt_defaults:
            flags &= ~(fmt_mask << fmt_base);
            flags |= fmt_defaults_val << fmt_base;
            break;
        case hint::fmt_no_quotes:
            flags &= ~(fmt_mask << fmt_base);
            flags |= fmt_no_quotes_val << fmt_base;
            break;
        case hint::fmt_boolnum:
            flags &= ~(fmt_mask << fmt_base);
            flags |= fmt_boolnum_val << fmt_base;
            break;
        case hint::fmt_dec:
            flags &= ~(fmt_mask << fmt_base);
            flags |= fmt_dec_val << fmt_base;
            break;
        case hint::fmt_oct:
            flags &= ~(fmt_mask << fmt_base);
            flags |= fmt_oct_val << fmt_base;
            break;
        case hint::fmt_hex:
            flags &= ~(fmt_mask << fmt_base);
            flags |= fmt_hex_val << fmt_base;
            break;
        case hint::fmt_fixed:
            flags &= ~(fmt_mask << fmt_base);
            flags |= fmt_fixed_val << fmt_base;
            break;
        case hint::fmt_iso8601:
            flags &= ~(fmt_mask << fmt_base);
            flags |= fmt_iso8601_val << fmt_base;
            break;
        default:
            break;
    }
}

bool hint::is_set(hint::hint_flag hint_) {
    bool result = false;
    auto hint_flags = (flags >> fmt_base) & fmt_mask;
    switch (hint_) {
        case hint::fmt_defaults:
            if (hint_flags == fmt_defaults_val) {
                result = true;
            }
            break;
        case hint::fmt_no_quotes:
            if (hint_flags == fmt_no_quotes_val) {
                result = true;
            }
            break;
        case hint::fmt_boolnum:
            if (hint_flags == fmt_boolnum_val) {
                result = true;
            }
            break;
        case hint::fmt_dec:
            if (hint_flags == fmt_dec_val) {
                result = true;
            }
            break;
        case hint::fmt_oct:
            if (hint_flags == fmt_oct_val) {
                result = true;
            }
            break;
        case hint::fmt_hex:
            if (hint_flags == fmt_hex_val) {
                result = true;
            }
            break;
        case hint::fmt_fixed:
            if (hint_flags == fmt_fixed_val) {
                result = true;
            }
            break;
        case hint::fmt_iso8601:
            if (hint_flags == fmt_iso8601_val) {
                result = true;
            }
            break;
        default:
            break;
    }
    return result;
}

void hint::set(size_t width) {
    flags &= ~(fmt_width_mask << fmt_width_mask);
    flags |= (width & fmt_width_mask) << fmt_width_base;
}

size_t hint::get() const {
    return (flags >> fmt_width_base) & fmt_width_mask;
}

hint& hint::operator=(hint::hint_flag hint_) {
    set(hint_);
    return *this;
}

variable::variable(const type type__)
    : type_(type__) {
    /*
     * A vairable can only ever be one type. The union has classes and
     * they could contain references to resources such as memory. The
     * complexity to be able to change type uis out of scope.
     */
  switch (type_is()) {
    default:
        throw error(
            error::code::internal_failure, "util::data: invalid type");
        break;
    case type::string:
        d.s = std::string();
        break;
    case type::boolean:
        d.b = false;
        break;
    case type::integer:
    case type::uinteger:
        d.u = 0ULL;
        break;
    case type::real:
        d.r = 0.0;
        break;
    case type::timestamp:
        d.t.nsecs = 0ULL;
        break;
    }
}

variable::variable(const variable& orig) : type_(orig.type_) {
    *this = orig;
}

variable::~variable() {
    switch (type_is()) {
    case type::string:
        d.s.clear();
        d.s = std::string();
        break;
    default:
        break;
    }
}

type variable::type_is() const {
    return type_;
}

bool variable::type_valid(type type__) const {
    /* allow implicit type conversion between signed and unsigned ints */
    if (type__ != type_ &&
        ((type__ != type::integer && type__ != type::uinteger) ||
         (type_ != type::integer && type_ != type::uinteger))) {
        return false;
    }
    return true;
}

void variable::set(const std::string& val) {
    set(val.c_str());
}

void variable::set(const char* val) {
    std::istringstream iss(val);
    iss >> std::skipws;
    iss.exceptions(std::ifstream::failbit);
    bool ok = false;
    switch (type_) {
    case type::string:
        d.s = val;
        ok = true;
        break;
    case type::boolean:
        try {
            iss >> d.b;
            ok = true;
        } catch (...) {
            /* empty */
        }
        if (!ok) {
            iss.clear();
            iss.seekg(0);
            try {
                iss >> std::boolalpha >> d.b;
                ok = true;
            } catch (...) {
                /* empty */
            }
        }
        break;
    case type::integer:
        try {
            integer i;
            iss >> std::setbase(0) >> i;
            d.u = i;
            ok = true;
        } catch (...) {
        }
        break;
    case type::uinteger:
        try {
            /*
             * A value such as -1 is converted and we want an
             * error. If the value is parsed without error parse again
             * as an integer and if that falis the value is unsigned
             * as it overflowed the integer. If it is parsed as an
             * integer make sure it is not negative.
             */
            iss >> std::setbase(0) >> d.u;
            try {
                iss.seekg(0);
                integer i;
                iss >> std::setbase(0) >> i;
                if (i >= 0) {
                    ok = true;
                }
            } catch (...) {
                ok = true;
            }
        } catch (...) {
        }
        break;
    case type::real:
        try {
            iss >> d.r;
            ok = true;
        } catch (...) {
            /* empty */
        }
        break;
    case type::timestamp:
        #ifdef XIA_PIXIE_WINDOWS
            #define timegm _mkgmtime64
        #endif
        try {
            std::tm t = {};
            iss >> std::get_time(&t, "%Y-%m-%dT%H:%M:%S");
            auto tt = timegm(&t);
            d.t.nsecs = tt * 1000000000;
            iss.seekg(0);
            auto count = iss.str().size();
            while (count-- > 0) {
                char c;
                iss >> c;
                if (c == '.') {
                    uinteger u;
                    iss >> std::setbase(10) >> u;
                    uinteger scale = 1000;
                    if (count > 6) {
                        for (size_t cc = 6; cc < count; ++cc) {
                            scale *= 10;
                        }
                    }
                    d.t.nsecs += u * scale;
                    break;
                }
            }
            ok = true;
        } catch (...) {
            throw;
        }
        break;
    default:
        throw error(
            error::code::internal_failure, "util::data: invalid type");
        break;
    }
    if (!ok) {
        throw error(
            error::code::invalid_value,
            "util::data: set: invalid value: " + std::string(val));
    }
}

std::string variable::get() const {
    const hint hints;
    return get(hints);
}

std::string variable::get(const hint& hints) const {
    std::ostringstream oss;
    oss << std::boolalpha
        << std::fixed;
    bool s_fmt_no_quotes = false;
    bool ts_fmt_iso8601 = false;
    bool u_oct = false;
    bool u_hex = false;
    switch (hints.flags & (fmt_mask << fmt_base)) {
    case fmt_no_quotes_val:
        s_fmt_no_quotes = true;
        break;
    case fmt_boolnum_val:
        oss << std::noboolalpha;
        break;
    case fmt_dec_val:
        oss << std::dec;
        break;
    case fmt_oct_val:
        u_oct = true;
        break;
    case fmt_hex_val:
        u_hex = true;
        break;
    case fmt_fixed_val:
        break;
    case fmt_iso8601_val:
        ts_fmt_iso8601 = true;
        break;
    default:
        break;
    }
    auto width = hints.get();
    switch (type_) {
    case type::string:
        if (s_fmt_no_quotes) {
            oss << d.s;
        } else {
            oss << '"' << d.s << '"';
        }
        break;
    case type::boolean:
        oss << d.b;
        break;
    case type::integer:
        if (u_oct) {
            oss << '0' << std::oct;
        }
        if (u_hex) {
            oss << "0x" << std::hex;
        }
        if (width != 0) {
            oss << std::setfill('0') << std::setw(width);
        }
        oss << static_cast<integer>(d.u);
        break;
    case type::uinteger:
        if (u_oct) {
            oss << '0' << std::oct;
        }
        if (u_hex) {
            oss << "0x" << std::hex;
        }
        if (width != 0) {
            oss << std::setfill('0') << std::setw(width);
        }
        oss << d.u;
        break;
    case type::real:
        oss << std::setprecision(9) << d.r;
        break;
    case type::timestamp:
        if (ts_fmt_iso8601) {
            /*
             * Stage the conversion of nanoseconds to a system clock
             * time point to cater for different clock precisions on
             * different host platforms. Use a temporary system clock
             * time point to add the duration to to deal with possible
             * differences in the clock types.
             */
            std::chrono::duration td = std::chrono::nanoseconds{d.t.nsecs};
            util::time::datetime_timepoint temp_dtp;
            auto dp =
                std::chrono::time_point_cast<
                    std::chrono::system_clock::duration>(temp_dtp + td);
            oss << util::time::datetime_iso8601(dp);
        } else {
            oss << d.t.nsecs / 1000000000UL
                << '.' << std::setw(9) << std::setfill('0')
                << d.t.nsecs % 1000000000UL;
        }
        break;
    }
    return oss.str();
}

variable& variable::operator=(const variable& var) {
    if (!type_valid(var.type_)) {
        /* Use `c++filt -t` to demangle the type name */
        std::string s("util::data::type: mismatched data types: ");
        s = s + get_type_label(type_) + " and " + get_type_label(var.type_);
        throw error(error::code::invalid_value, s);
    }
    switch (type_) {
        case type::string:
            d.s = var.d.s;
            break;
        case type::boolean:
            d.b = var.d.b;
            break;
        case type::integer:
        case type::uinteger:
            d.u = var.d.u;
            break;
        case type::real:
            d.r = var.d.r;
            break;
        case type::timestamp:
            d.t = var.d.t;
            break;
    }
    return *this;
}

bool variable::operator==(const variable& var) {
    if (type_ == var.type_) {
        switch (type_) {
            case type::string:
                return d.s == var.d.s;
            case type::boolean:
                return d.b == var.d.b;
            case type::integer:
            case type::uinteger:
                return d.u == var.d.u;
            case type::real:
                return d.r == var.d.r;
            case type::timestamp:
                break;
            default:
                break;
        }
    }
    return false;
}

bool variable::operator!=(const variable& var) {
    return !(*this == var);
}

variable::operator string() {
    check_type<string>();
    return get<string>();
}

variable::operator boolean() {
    check_type<boolean>();
    return get<boolean>();
}

variable::operator integer() {
    check_type<integer>();
    return get<integer>();
}

variable::operator uinteger() {
    check_type<uinteger>();
    return get<uinteger>();
}

variable::operator real() {
    check_type<real>();
    return get<real>();
}

variable::operator timestamp() {
    check_type<timestamp>();
    return get<timestamp>();
}

#if __SIZEOF_SIZE_T__ == 4
variable::operator size_t() {
    check_type<size_t>();
    auto val = get<uinteger>();
    if ((val & 0xffffffff00000000ULL) != 0) {
        throw error(
            error::code::invalid_value,
            "util::data::size_t: upper 32bit not 0");
    }
    return static_cast<size_t>(val);
}
#endif /* __SIZEOF_SIZE_T__ == 4 */
} // data
} // util
} // xia

std::ostream& operator<<(
    std::ostream& out, const xia::util::data::variable& var) {
    xia::util::data::hint hints;
    hints.set(out.width());
    out << std::setw(0);
    auto flags = out.flags();
    if ((flags & out.hex) == out.hex) {
        hints = xia::util::data::hint::fmt_hex;
    } else if ((flags & out.hex) == out.oct) {
        hints = xia::util::data::hint::fmt_oct;
    }
    out << var.get(hints);
    return out;
}
