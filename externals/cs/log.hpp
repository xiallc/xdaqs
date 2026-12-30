/*
 * Copyright (C) 2025 Contemporary Software Pty Ltd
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

#ifndef CS_LOG_HPP
#define CS_LOG_HPP

#include <atomic>
#include <cstring>
#include <functional>

#include <stdarg.h>

namespace cs {
namespace log {
/*
 * Support printf warnings
 */
#define CS_LOG_PRINTF(string_index, first_to_check) \
    __attribute__(( __format__( __printf__, string_index, first_to_check)

/**
 * @brief A log stream entry.
 */
using entry = std::ostringstream;

/**
 * @brief A log that is fast, thread safe and fills each entry a single time.
 */
template <size_t Size, size_t Length>
struct single {
    static constexpr size_t size = Size;
    static constexpr size_t length = Length;

    using record_type = char[length + 1];
    using records_type = record_type[size];

    records_type records;

    std::atomic_size_t in;
    std::atomic_size_t out;

    single();
    ~single();

    /**
     * Reset the log. All records are flushed.
     */
    void reset();

    /**
     * Is the log full?
     */
    bool full() const;

    /**
     * Write the entry
     */
    void write(const entry& ent);

    /**
     * Write a string
     * @param str The string
     */
    void write(const char* str);

    /**
     * Write a string and dump the data
     * @param str The string
     */
    void write(const char* str, const void* data, size_t size);

    /**
     * Print interface to the log.
     * @param fmt The format string
     * @param ... Variable argument list.
     */
    void writef(const char* fmt, ...);

    /**
     * Variable print interface to the log.
     * @param fmt The format string
     * @param ap Argument list pointer
     */
    void vwritef(const char* fmt, va_list ap);

    /**
     * Read the next entry from the log.
     * @retval nullptr no more entries
     */
    const char* read();

    size_t next();
};

template <size_t Size, size_t Length>
single<Size, Length>::single()
    : in(0), out(0) {
}

template <size_t Size, size_t Length>
single<Size, Length>::~single() {
}

template <size_t Size, size_t Length>
void single<Size, Length>::reset() {
    in = 0;
    out = 0;
}

template <size_t Size, size_t Length>
bool single<Size, Length>::full() const {
    return in.load() >= size;
}

template <size_t Size, size_t Length>
size_t single<Size, Length>::next() {
    if (full()) {
        return size;
    }
    size_t at = in.fetch_add(1);
    if (at > size) {
        in = size;
        at = size;
    }
    return at;
}

template <size_t Size, size_t Length>
void single<Size, Length>::write(const entry& ent) {
    write(ent.str().c_str());
}

template <size_t Size, size_t Length>
void single<Size, Length>::write(const char* str) {
    size_t at = next();
    if (at < size) {
        ::strlcpy(&records[at][0], str, size);
    }
}

template <size_t Size, size_t Length>
void single<Size, Length>::write(
    const char* str, const void* data, size_t dsize) {
    size_t at = next();
    if (at < size) {
        const size_t required = dsize * 3 + 2;
        char* d = &records[at][0];
        const auto len = ::strlcpy(d, str, size);
        d += len;
        if (required >= (size - len - 1)) {
            ::strlcat(d, "no space", size);
            return;
        }
        *d++ = ':';
        *d++ = ' ';
        const uint8_t* s = static_cast<const uint8_t*>(data);
        while (dsize > 0) {
            constexpr const char* hex = "0123456789abcdef";
            uint8_t c = *s++;
            *d++ = hex[(c >> 4) & 0xf];
            *d++ = hex[c & 0xf];
            *d++ =  ' ';
            --dsize;
        }
        *d = '\0';
    }
}

template <size_t Size, size_t Length>
void single<Size, Length>::writef(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vwritef(fmt, ap);
    va_end(ap);
}

template <size_t Size, size_t Length>
void single<Size, Length>::vwritef(const char* fmt, va_list ap) {
    size_t at = next();
    if (at < size) {
        vsnprintf(&records[at][0], Size, fmt, ap);
    }
}

template <size_t Size, size_t Length>
const char* single<Size, Length>::read() {
    if (out >= size) {
        return nullptr;
    }
    size_t at = out.fetch_add(1);
    if (at >= in.load() || at >= size) {
        out = size;
        return nullptr;
    }
    return &records[at][0];
}
}  // namespace log
}  // namespace cs

#endif /* CS_LOG_HPP */
