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

#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include <cs/compress.hpp>

namespace cs {
namespace compression {
static size_t inflate_get_size_zlib(data_ptr in, size_t size);
static void inflate_zlib(data_ptr in, data_ptr out, size_t size);

static bool inflate_format_gzip(data_ptr in, size_t ) {
    return in[0] == 0x1f && in[1] == 0x8b;
}

size_t inflate_get_size(data_ptr in, size_t size) {
    if (inflate_format_gzip(in, size)) {
        return inflate_get_size_zlib(in, size);
    }
    throw std::runtime_error("compress: invalid format");
}

void inflate(data_ptr in, data_ptr out, size_t size) {
    if (inflate_format_gzip(in, size)) {
        inflate_zlib(in, out, size);
    } else {
        throw std::runtime_error("compress: invalid format");
    }
}
}  // namespace compress
}  // namespace cs

/*
 * ZLIB defines macros which makes the interface difficult to
 * work with
 */
#include <zlib.h>

namespace cs {
namespace compression {
static size_t inflate_get_size_zlib(data_ptr in, size_t size) {
    size_t isize =
        size_t(((in[size - 4 + 3] << 24) | (in[size - 4 + 2] << 16) |
                (in[size - 4 + 1] << 8) | in[size - 4 + 0]));
    return isize;
}
static void inflate_zlib(data_ptr in, data_ptr out, size_t size) {
    z_stream stream;
    stream.next_in = static_cast<Bytef*>(in);
    stream.avail_in = static_cast<uInt>(size);
    stream.next_out = static_cast<Bytef*>(out);
    stream.avail_out = static_cast<uInt>(inflate_get_size_zlib(in, size));
    stream.zalloc = nullptr;
    stream.zfree = nullptr;
    stream.opaque = nullptr;
    int r = ::inflateInit2(&stream, 32);
    if (r == Z_OK) {
        r = ::inflate(&stream, Z_FINISH);
    }
    inflateEnd(&stream);
    if (r != Z_OK && r != Z_STREAM_END) {
        std::string s("compress: zlib: " + std::to_string(r));
        throw std::runtime_error(s);
    }
}
}  // namespace compress
}  // namespace cs
