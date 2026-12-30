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

#include <cstdint>
#include <cstdlib>

#ifndef CS_CACHE_HPP
#define CS_CACHE_HPP

namespace cs {
namespace cache {
/**
 * @brief Gets the data cache line size in bytes.
 */
size_t get_maximal_line_size();

/**
 * @brief Allocates memory from the C Program Heap which begins at a
 *        cache line boundary.
 */
void* allocate_(size_t size);
template<typename T = void> T* allocate(size_t size) {
    return static_cast<T*>(allocate_(size));
}

/**
 * @brief Free the cache aligned allocated memory.
 */
template<typename T = void> T* free(T* ptr) {
    std::free(ptr);
}

namespace coherent {
/*
 * Cache coherent memory is not effected by caches. Data written and
 * read is always from the memory. It is useful to use coherent memory
 * when interacting with DMA devices because the cache does not need
 * to flushed or invalidated to access the data.
 *
 * There is a single cache coherent memory region and it is statically
 * set when the operating system is configured and built.
 */

/**
 * @brief Allocation an area of cache conherent memory
 *
 * @param size is the requested size in bytes of the memory area to allocate.
 *
 * @param alignment is the requested alignment in bytes of the memory area to
 *   allocate.  If the alignment parameter is not equal to zero, the allocated
 *   memory area will begin at an address aligned by this value.
 *
 * @param boundary is the requested boundary in bytes of the memory area to
 *   allocate.  If the boundary parameter is not equal to zero, the allocated
 *   memory area will comply with a boundary constraint.  The boundary value
 *   specifies the set of addresses which are aligned by the boundary value.
 *   The interior of the allocated memory area will not contain an element of
 *   this set.  The begin or end address of the area may be a member of the
 *   set.
 */
void* allocate_coherent(size_t size, uintptr_t alignment, uintptr_t boundary);
template<typename T = void> T* allocate(
    size_t size, uintptr_t alignment, uintptr_t boundary) {
    return static_cast<T*>(allocate_coherent(size, alignment, boundary));
}

/**
 * @brief Frees memory allocated by coherent::allocate().
 */
void free_coherent(void* ptr);
template<typename T = void> void free(T* ptr) {
    free_coherent(ptr);
}
}  // namespace coherent

namespace data {
/**
 * @brief Freezes the data caches
 */
void freeze();
/**
 * @brief Unfreeze the data caches
 */
void unfreeze();
/**
 * @brief Flush the entire data cache
 */
void flush();
/**
 * @brief Invalidate the entire data cache
 */
void invalidate();
/**
 * @brief Flush multiple data cache lines
 *
 * @note the boundaries are cache line size aligned
 */
void flush_lines_(const void* begin, size_t size);
template<typename T = void> void flush_lines(const T* begin, size_t size) {
    flush_lines_(static_cast<const void*>(begin), size);
}
/**
 * @brief Invalidate multiple data cache lines
 *
 * @note the boundaries are cache line size aligned
 */
void invalidate_lines_(const void* begin, size_t size);
template<typename T = void> void invalidate_lines(const T* begin, size_t size) {
    invalidate_lines_(static_cast<const void*>(begin), size);
}
/**
 * @brief The data cache line size
 *
 * @param level is the requested data cache level.  The cache level zero
 *   specifies the entire data cache.
 */
size_t line_size();
/**
 * @brief The size of the data cache
 */
size_t size(size_t level);
}  // namespace data

namespace instruction {
/**
 * @brief Freezes the instruction cache
 */
void freeze();
/**
 * @brief Unfreezes the instruction cache
 */
void unfreeze();
/**
 * @brief Invalidate the entire instruction cache
 */
void invalidate();
/**
 * @brief Invalidate multiple instruction cache lines
 *
 * @note the boundaries are cache line size aligned
 */
void invalidate_lines_(const void* begin, size_t size);
template<typename T = void> void invalidate_lines(const T* begin, size_t size) {
    invalidate_lines_(static_cast<const void*>(begin), size);
}
/**
 * @brief Ensures necessary synchronization required after code changes.
 */
void sync_after_code_change_(const void* begin, size_t size);
template<typename T = void> void sync_after_code_change(
    const T* begin, size_t size) {
    sync_after_code_change_(static_cast<const void*>(begin), size);
}
/**
 * @brief Instruction cache line size
 *
 * @param level is the requested data cache level. The cache level zero
 *        specifies the entire data cache.
 */
size_t line_size();
/**
 * @brief Instruction cache size
 */
size_t size(size_t level);
}  // namespace instruction
}  // namespace cache
}  // namespace cs

#endif /* CS_CACHE_HPP */
