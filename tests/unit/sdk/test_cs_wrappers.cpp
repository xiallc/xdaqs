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
 * @brief Defines tests for CS wrappers
 */

#include <doctest/doctest.h>

#include <pixie/aligned.hpp>
#include <pixie/cache.hpp>
#include <pixie/pool.hpp>
#include <pixie/net.hpp>
#include <pixie/sync.hpp>

TEST_SUITE("pixie::cs-wrappers") {
    TEST_CASE("pool") {
        xia::pixie::pool::pool<int> pool;
        CHECK(pool.empty());
        xia::pixie::pool::queue<int> queue;
        CHECK(queue.empty());
    }
    TEST_CASE("aligned") {
        xia::pixie::pool::aligned::pool<int> pool;
        CHECK(pool.empty());
    }
#ifdef __rtems__
    TEST_CASE("cache") {
        xia::pixie::cache::data::flush();
    }
#endif /* __rtems__ */
    TEST_CASE("sync") {
        xia::pixie::sync::variable::lock_type lock;
        xia::pixie::sync::variable waiter(lock);
    }
    TEST_CASE("net") {
        xia::pixie::net::address address("12345:6789");
        xia::pixie::net::socket socket("tst");
        CHECK(socket.is_closed() == true);
    }
}
