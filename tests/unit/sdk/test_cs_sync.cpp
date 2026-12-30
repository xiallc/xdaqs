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
 * @brief Defines tests for the sync module
 */

#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>

#include <doctest/doctest.h>

#include <cs/sync.hpp>

namespace test {
namespace sync {
    struct wait_notify {
        using lock_type = cs::sync::variable::lock_type;
        using lock_guard = std::lock_guard<lock_type>;
        using sync_type = cs::sync::variable;
        lock_type lock;
        sync_type var;
        wait_notify() : var(lock) {}
        void waiter() {
            lock_guard guard(lock);
            CHECK(var.wait() == false);
        }
        void notifier() {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            lock_guard guard(lock);
            var.notify();
        }
        bool waiter_timeout() {
            lock_guard guard(lock);
            return var.wait(250);
        }
    };
}
}

TEST_SUITE("cs::sync") {
    TEST_CASE("variable wait/notify") {
        test::sync::wait_notify wn;
        auto tw = std::thread(&test::sync::wait_notify::waiter, &wn);
        auto tn = std::thread(&test::sync::wait_notify::notifier, &wn);
        tw.join();
        tn.join();
    }
    TEST_CASE("variable wait timeout") {
        test::sync::wait_notify wn;
        CHECK(wn.waiter_timeout() == true);
    }
}
