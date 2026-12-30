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

/**
 * @brief Defines tests for CS Timers
 */

#include <chrono>
#include <thread>

#include <doctest/doctest.h>

#include <cs/timer.hpp>

using namespace std::chrono_literals;

TEST_SUITE("cs::timer") {
    TEST_CASE("periodic ") {
        cs::timer::periodic p;
        CHECK_NOTHROW(p.stop());
        CHECK(p.restart() == false);
    }
    TEST_CASE("periodic start and stop") {
        int count = 0;
        cs::timer::periodic p;
        CHECK(p.start(5000) == false);
        p.handler = [&count]() {
            ++count;
        };
        CHECK(p.start(5000) == true);
        CHECK(p.start(5000) == false);
        std::this_thread::sleep_for(100ms);
        CHECK_NOTHROW(p.stop());
        CHECK(count == (100 / 5));
        count = 0;
        CHECK(p.restart() == true);
        std::this_thread::sleep_for(100ms);
        CHECK_NOTHROW(p.stop());
        CHECK(count == (100 / 5));
    }
    TEST_CASE("periodic multiple") {
        int c1 = 0;
        cs::timer::periodic p1;
        p1.handler = [&c1]() {
            ++c1;
        };
        int c2 = 0;
        cs::timer::periodic p2;
        p2.handler = [&c2]() {
            ++c2;
        };
        CHECK(p1.start(5000) == true);
        CHECK(p2.start(3000) == true);
        std::this_thread::sleep_for(100ms);
        CHECK_NOTHROW(p1.stop());
        CHECK_NOTHROW(p2.stop());
        CHECK(c1 == (100 / 5));
        CHECK(c2 == (100 / 3));
    }
}
