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

#ifndef CS_COMPRESS_HPP
#define CS_COMPRESS_HPP

#include <cstddef>
#include <cstdint>
#include <string>

namespace cs {
namespace compression {
/*
 * Underlying types for compression
 */
using data_type = uint8_t;
using data_ptr = data_type*;
/**
 * Get the header from the data
 */
size_t inflate_get_size(data_ptr in, size_t size);
/**
 * Inflate a block of data
 */
void inflate(data_ptr in, data_ptr out, size_t size);
/**
 * @brief Get the inflated size
 */
template<typename T>
size_t inflate_get_size(T* in, size_t size) {
    return inflate_get_size(static_cast<data_ptr>(in), size * sizeof(T));
}
/**
 * @brief Inflate the data. The size is the number of
 *        data items (not bytes).
 */
template<typename T>
void inflate(T* in, T* out, size_t size) {
    inflate(
        static_cast<data_ptr>(in), static_cast<data_ptr>(out),
        size * sizeof(T));
}
}  // namespace compress
}  // namespace cs

#endif /* CS_COMPRESS_HPP */
