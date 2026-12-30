/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2025 Contemporary Software, All rights reserved.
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
 * @brief Defines tests for CS Log
 */

#include <chrono>
#include <iostream>
#include <thread>

#include <doctest/doctest.h>

#include <cs/log.hpp>

using namespace std::chrono_literals;

TEST_SUITE("cs::log") {
    TEST_CASE("single ") {
        cs::log::single<100, 128> l;
        CHECK(l.in == 0);
        CHECK(l.out == 0);
        CHECK(l.full() == false);
        for (size_t i = 0; i < l.size; i++) {
            l.writef("l %zu", i);
        }
        CHECK(l.full() == true);
        char buf[l.size + 1];
        for (size_t i = 0; i < l.size; i++) {
            std::snprintf(buf, l.size, "l %zu", i);
            auto s = l.read();
            CHECK(s != nullptr);
            if (s == nullptr) {
                break;
            }
            CHECK(std::strcmp(buf, s) == 0);
        }
        l.reset();
        CHECK(l.full() == false);
        for (size_t i = 0; i < l.size; i++) {
            cs::log::entry e;
            e << "log: " << i;
            l.write(e);
        }
        CHECK(l.full() == true);
        for (size_t i = 0; i < l.size; i++) {
            std::snprintf(buf, l.size, "log: %zu", i);
            auto s = l.read();
            CHECK(s != nullptr);
            if (s == nullptr) {
                break;
            }
            CHECK(std::strcmp(buf, s) == 0);
        }
    }
}
