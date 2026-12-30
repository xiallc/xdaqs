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

/** @file os_compat.hpp
 * @brief Defines OS specific compatibility flags and defines
 */

#ifndef XIA_OS_COMPAT_HPP
#define XIA_OS_COMPAT_HPP

#include <stdlib.h>
#include <string.h>

#if defined(_WIN64) || defined(_WIN32)
#define _USE_MATH_DEFINES
#define XIA_PIXIE_WINDOWS 1

#if defined(_MSC_VER)

#include <time.h>
#include <BaseTsd.h>
typedef SSIZE_T ssize_t;

#ifdef __cplusplus
extern "C" {
#endif
inline struct tm* localtime_r(const time_t* timer, struct tm* buf) {
    return (::localtime_s(buf, timer) == 0) ? buf : nullptr;
}
#ifdef __cplusplus
}
#endif

#endif /* _MSC_VER */

#ifndef NOMINMAX
#define NOMINMAX
#endif

#define PIXIE_EXPORT __declspec(dllexport)
#define PIXIE_API _stdcall

#else /* _WIN64 || _WIN32 */

#define PIXIE_EXPORT
#define PIXIE_API

#endif /* _WIN64 || _WIN32 */

/*
 * We do not have changing environment variables
 */
inline char* getenv_clean(const char* name) {
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif /* _MSC_VER */
    return getenv(name);
#if defined(_MSC_VER)
#pragma warning(pop)
#endif /* _MSC_VER */
}

inline char* strerror_clean(const int errnum) {
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif /* _MSC_VER */
    return strerror(errnum);
#if defined(_MSC_VER)
#pragma warning(pop)
#endif /* _MSC_VER */
}

#endif /* XIA_OS_COMPAT_HPP */
