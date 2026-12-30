/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2022 Chris Johns, All rights reserved.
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

/**
 * @brief Defines tests for the compression module
 */

#include <iostream>
#include <vector>

#include <doctest/doctest.h>

#include <cs/compress.hpp>

/*
 * Text file containing `hello` compressed with `gzip hellotxt`
 */
static uint8_t hello_text_gz[] = {
  0x1f, 0x8b, 0x08, 0x08, 0x29, 0x39, 0x20, 0x67,
  0x00, 0x03, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x2e,
  0x74, 0x78, 0x74, 0x00, 0xcb, 0x48, 0xcd, 0xc9,
  0xc9, 0xe7, 0x02, 0x00, 0x20, 0x30, 0x3a, 0x36,
  0x06, 0x00, 0x00, 0x00
};

TEST_SUITE("cs:compess") {
    TEST_CASE("get-size") {
        CHECK(cs::compression::inflate_get_size(hello_text_gz, sizeof(hello_text_gz)) == 6);
    }
    TEST_CASE("inflate") {
        std::vector<uint8_t> out;
        out.resize(32);
        cs::compression::inflate(hello_text_gz, out.data(), sizeof(hello_text_gz));
        CHECK(out[0] == 'h');
        CHECK(out[1] == 'e');
        CHECK(out[2] == 'l');
        CHECK(out[3] == 'l');
        CHECK(out[4] == 'o');
        CHECK(out[5] == '\n');
    }
}
