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
 * @brief Defines tests for threads with attributes
 */

#include <doctest/doctest.h>

#include <chrono>

#include <pixie/thread.hpp>

static void sleeper(int msecs, bool* done) {
    std::this_thread::sleep_for(std::chrono::milliseconds(msecs));
    *done = true;
}

TEST_SUITE("pixie::thread") {
    TEST_CASE("thread") {
        xia::pixie::thread::thread thread;
    }
    TEST_CASE("thread and attributes") {
        xia::pixie::thread::attributes attr;
        attr.set_name("sleeper");
        attr.set_stack_size(8 * 1024);
        attr.set_priority(10);
        bool done = false;
        auto thread = xia::pixie::thread::thread(attr, sleeper, 50, &done);
        thread.join();
        CHECK(done == true);
    }
}
