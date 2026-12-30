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

/** @file bits.hpp
 * @brief Defines data structures to manage Bits
 */

#ifndef PIXIESDK_UTIL_BITS_HPP
#define PIXIESDK_UTIL_BITS_HPP

#include <pixie/param.hpp>

namespace xia {
namespace util {
namespace bit {

template<typename T> inline T mask(size_t bit) {
    return static_cast<T>(1) << bit;
}

template<typename T> inline T mask(
    size_t to, size_t from) {
    return ((static_cast<T>(1) << (to - from + 1)) - 1) << from;
}

template<typename T>
inline bool is_set(T val, size_t bit) {
    return (val & mask<T>(bit)) != 0;
}

template<typename T>
inline bool is_mask_set(T val, T mask) {
    return (val & mask) == mask;
}

template<typename T>
inline bool is_mask_clear(T val, T mask) {
    return (val & mask) == 0;
}

template<typename T>
inline void mask_set(pixie::param::variable& var, size_t offset, T set) {
    auto& val = var.value[offset];
    val.value.set(val.value.get<T>() | set);
    val.dirty = true;
}

template<typename T>
inline void mask_clear(pixie::param::variable& var, size_t offset, T clear) {
    auto& val = var.value[offset];
    val.value.set(val.value.get<T>() & ~clear);
    val.dirty = true;
}

template<typename T>
inline void mask_clear_set(
    pixie::param::variable& var, size_t offset, T clear, T set) {
    auto& val = var.value[offset];
    val.value.set((val.value.get<T>() & ~clear) | (set & clear));
    val.dirty = true;
}

template<typename T>
inline void set(pixie::param::variable& var, size_t offset, size_t bit) {
    return mask_set<T>(var, offset, mask<T>(bit));
}

template<typename T>
inline void clear(pixie::param::variable& var, size_t offset, size_t bit) {
    return mask_clear<T>(var, offset, mask<T>(bit));
}

template<typename T>
inline void set_in_mask(
    pixie::param::variable& var, size_t offset, size_t bit, T clear) {
    return mask_clear_set<T>(var, offset, clear, mask<T>(bit));
}

template<typename S, typename D>
inline void copy(
    const pixie::param::variable& src, size_t src_offset, size_t src_bit,
    pixie::param::variable& dest, size_t dest_offset, size_t dest_bit) {
  const S src_val = src.value[src_offset].value.get<S>();
  D dest_val = dest.value[dest_offset].value.get<D>();
    dest_val =
        (dest_val & ~(static_cast<D>(1) << dest_bit)) |
        (static_cast<D>(
            (src_val >> src_bit) & static_cast<S>(1)) << dest_bit);
    dest.value[dest_offset].value.set(dest_val);
    dest.value[dest_offset].dirty = true;
}

template<typename T>
inline bool is_mask_set(pixie::param::variable& var, size_t offset, T mask) {
    return is_mask_set(var.get<T>(offset), mask);
}

template<typename T>
inline bool is_mask_clear(pixie::param::variable& var, size_t offset, T mask) {
    return is_mask_clear(var.get<T>(offset), mask);
}

template<typename T>
inline bool is_set(pixie::param::variable& var, size_t offset, size_t bit) {
    return is_mask_set<T>(var, offset, mask<T>(bit));
}

}  // namespace bit
}  // namespace util
}  // namespace xia

#endif
