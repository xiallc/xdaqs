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

#include <new>

#include <cs/cache.hpp>

#include <rtems/rtems/cache.h>

namespace cs {
namespace cache {
size_t get_maximal_line_size() {
    return rtems_cache_get_maximal_line_size();
}

void* allocate_(size_t size) {
    auto* ptr = rtems_cache_aligned_malloc(size);
    if (ptr == nullptr) {
        throw std::bad_alloc();
    }
    return ptr;
}

namespace coherent {
void* allocate_(size_t size, uintptr_t alignment, uintptr_t boundary) {
    auto* ptr = rtems_cache_coherent_allocate(size, alignment, boundary);
    if (ptr == nullptr) {
        throw std::bad_alloc();
    }
    return ptr;
}

void free_coherent(void* ptr) {
    rtems_cache_coherent_free(ptr);
}
}  // namespace coherent

namespace data {
void freeze() {
    rtems_cache_freeze_data();
}

void unfreeze() {
    rtems_cache_unfreeze_data();
}

void flush() {
    rtems_cache_flush_entire_data();
}

void invalidate() {
    rtems_cache_invalidate_entire_data();
}

void flush_lines_(const void* begin, size_t size) {
    rtems_cache_flush_multiple_data_lines(begin, size);
}

void invalidate_lines_(const void* begin, size_t size) {
    rtems_cache_invalidate_multiple_data_lines(begin, size);
}

size_t line_size() {
    return rtems_cache_get_data_line_size();
}

size_t size(size_t level) {
    return rtems_cache_get_data_cache_size(level);
}

}  // namespace data

namespace instruction {
void freeze() {
    rtems_cache_freeze_instruction();
}

void unfreeze() {
    rtems_cache_unfreeze_instruction();
}

void invalidate() {
    rtems_cache_invalidate_entire_instruction();
}

void invalidate_lines_(const void* begin, size_t size) {
    rtems_cache_invalidate_multiple_instruction_lines(begin, size);
}

void sync_after_code_change_(const void* begin, size_t size) {
    rtems_cache_instruction_sync_after_code_change(begin, size);
}

size_t line_size() {
    return rtems_cache_get_instruction_line_size();
}

size_t size(size_t level) {
    return rtems_cache_get_instruction_cache_size(level);
}
}  // namespace instruction
}  // namespace cache
}  // namespace cs
