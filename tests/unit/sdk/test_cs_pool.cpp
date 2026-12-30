/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2021 XIA LLC, All rights reserved.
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

/*
 * Apache-2.0 notice:
 *  Changed and adapted by Chris Johns.
 *       Copyright 2022 Contemporary Software, All rights reserved.
 */

/**
 * @brief Defines tests for the threaded object pool
 */

#include <array>
#include <cstring>
#include <thread>
#include <vector>

#include <doctest/doctest.h>

#include <cs/pool.hpp>

/*
 * Specialise the pool and queue for the test
 */
namespace test {
namespace pool {
    struct object_type {
        using value_type = int;
        using array_type = std::array<value_type, 4096>;
        array_type a;
        object_type() {}
        object_type(int ) {
            auto* p = a.data();
            for (size_t c = 0; c < a.size(); ++c) {
                *p++ = static_cast<value_type>(c);
            }
        }
        void set(value_type val) {
            auto* p = a.data();
            for (size_t c = 0; c < a.size(); ++c) {
                *p++ = val;
            }
        }
    };
    using object = cs::pool::object_type<object_type>;
    using handle = cs::pool::handle_type<object_type>;
    using pool = cs::pool::pool<object_type>;
    using queue = cs::pool::queue<object_type>;
}
}

TEST_SUITE("cs::pools") {
    TEST_CASE("pool create/destroy") {
        SUBCASE("no actions") {
            test::pool::pool pool;
            CHECK(pool.empty());
            CHECK(!pool.full());
            CHECK(pool.count() == 0);
            CHECK(pool.number == 0);
            pool.create(1000);
            CHECK(!pool.empty());
            CHECK(pool.full());
            CHECK(pool.count() == 1000);
            CHECK(pool.number == 1000);
            pool.destroy();
            CHECK(pool.empty());
            CHECK(!pool.full());
            CHECK(pool.count() == 0);
            CHECK(pool.number == 0);
        }
        SUBCASE("object held") {
            test::pool::pool pool;
            pool.create(100);
            CHECK(!pool.empty());
            {
                test::pool::handle obj = pool.request();
                CHECK_THROWS_WITH_AS(
                    pool.destroy(), "cs: pool: destroy made while busy",
                    std::runtime_error);
            }
            pool.destroy();
        }
    }
    TEST_CASE("pool create/destroy reuse") {
        test::pool::pool pool;
        SUBCASE("one") {
            pool.create(100);
            CHECK_THROWS_WITH_AS(
              pool.create(1), "pool is already created", std::runtime_error);
            pool.destroy();
        }
        SUBCASE("two") {
            pool.create(200);
            pool.destroy();
        }
    }
    TEST_CASE("pool request/release") {
        test::pool::pool pool;
        pool.create(100);
        SUBCASE("single") {
            test::pool::handle obj = pool.request();
            CHECK(pool.count() == pool.number - 1);
        }
        SUBCASE("all") {
            std::vector<test::pool::handle> handles;
            for (size_t o = 0; o < pool.number; ++o) {
                handles.push_back(pool.request());
            }
            auto invalid = pool.request();
            CHECK((invalid ? true : false) == false);
            CHECK(pool.empty());
            CHECK(!pool.full());
            CHECK(pool.count() == 0);
            handles.pop_back();
            CHECK(!pool.empty());
            CHECK(!pool.full());
            CHECK(pool.count() == 1);
            handles.erase(handles.begin() + 5);
            CHECK(!pool.empty());
            CHECK(!pool.full());
            CHECK(pool.count() == 2);
            handles.clear();
            CHECK(!pool.empty());
            CHECK(pool.full());
            CHECK(pool.count() == pool.number);
        }
        SUBCASE("variable") {
            std::vector<test::pool::handle> handles[3];
            for (size_t h = 0; h < 3; ++h) {
                for (size_t b = 0; b < 10; ++b) {
                    handles[h].push_back(pool.request());
                }
            }
            CHECK(pool.count() == pool.number - 3 * 10);
            handles[1].erase(handles[1].begin() + 5);
            handles[1].erase(handles[1].begin() + 6);
            handles[0].pop_back();
            handles[2].erase(handles[2].begin() + 3);
            CHECK(pool.count() == pool.number - 3 * 10 + 4);
            handles[0].push_back(pool.request());
            CHECK(pool.count() == pool.number - 3 * 10 + 3);
            std::vector<test::pool::handle> remaining;
            while (!pool.empty()) {
                remaining.push_back(pool.request());
            }
            for (size_t h = 0; h < 3; ++h) {
                handles[h].clear();
            }
            remaining.clear();
            CHECK(pool.count() == pool.number);
            test::pool::handle h1;
            CHECK(!h1);
            h1 = pool.request();
            CHECK(pool.count() == pool.number - 1);
            CHECK(h1);
            auto h2 = pool.request();
            CHECK(h2);
            CHECK(pool.count() == pool.number - 2);
            h2 = h1;
            h1.reset();
            CHECK(!h1);
            CHECK(pool.count() == pool.number - 1);
            h2.reset();
            CHECK(pool.count() == pool.number);
        }
        SUBCASE("wait") {
            std::vector<test::pool::handle> handles;
            for (size_t o = 0; o < pool.number; ++o) {
                handles.push_back(pool.request());
            }
            bool empty = !pool.request(100);
            CHECK(empty == true);
            auto wait =
                std::thread([&pool] {
                    bool empty = !pool.request(10000);
                    CHECK(empty == false);
                });
            handles.pop_back();
            wait.join();
        }
        pool.destroy();
    }
    TEST_CASE("queue") {
        test::pool::pool pool;
        pool.create(100);
        SUBCASE("create/destroy") {
            test::pool::queue queue;
            CHECK(queue.count() == 0);
        }
        SUBCASE("push and pop") {
            test::pool::queue queue;
            CHECK(queue.count() == 0);
            /*
             * Empty objects are not queued but released.
             */
            queue.push_back(pool.request());
            CHECK(queue.count() == 1);
            CHECK(!pool.full());
            {
                /*
                 * Hold in the block to check the handle's ref counting.
                 */
                test::pool::handle obj = pool.request();
                queue.push_back(obj);
                CHECK(queue.count() == 2);
                CHECK(pool.count() == pool.number - 2);
            }
            CHECK(queue.count() == 2);
            CHECK(pool.count() == pool.number - 2);
            queue.pop();
            CHECK(queue.count() == 1);
            CHECK(!pool.full());
            queue.pop();
            CHECK(queue.count() == 0);
            CHECK(pool.full());
            {
                test::pool::handle of = pool.request();
                of->a[0] = 0xaabbccdd;
                queue.push_back(of);
            }
            {
                test::pool::handle of = pool.request();
                of->a[0] = 0x99887766;
                queue.push_back(of);
            }
            CHECK(queue.count() == 2);
            test::pool::handle obj;
            obj = queue.pop();
            CHECK(obj->a[0] == 0xaabbccdd);
            queue.push_back(obj);
            obj = queue.pop();
            CHECK(obj->a[0] == 0x99887766);
            queue.push_back(obj);
            obj = queue.pop();
            CHECK(obj->a[0] == 0xaabbccdd);
            queue.push_front(obj);
            obj = queue.pop();
            CHECK(obj->a[0] == 0xaabbccdd);
            queue.flush();
            obj.reset();
            CHECK(queue.count() == 0);
            CHECK(pool.full());
            /*
             * Hold the object in a handle and the queue and then let them
             * destruct. The pool destroy will catch any leaks.
             */
            obj = pool.request();
            queue.push_back(obj);
        }
        SUBCASE("count") {
            test::pool::queue queue;
            CHECK(queue.push_back(pool.request()) == true);
            for (size_t b = 0; b < 9; ++b) {
                test::pool::handle obj = pool.request();
                CHECK(queue.push_back(obj) == false);
            }
            CHECK(queue.count() == 10);
            for (size_t b = 0; b < 5; ++b) {
                test::pool::handle obj = queue.pop();
            }
            CHECK(queue.count() == 5);
        }
        SUBCASE("move") {
            test::pool::queue from;
            for (size_t b = 0; b < 10; ++b) {
                from = pool.request();
            }
            CHECK(from.count() == 10);
            test::pool::queue to;
            to = from;
            CHECK(from.count() == 0);
            CHECK(to.count() == 10);
            for (size_t b = 0; b < 5; ++b) {
                test::pool::handle obj = to;
            }
            CHECK(to.count() == 5);
            to.flush();
            CHECK(to.count() == 0);
            CHECK(pool.full());
        }
        SUBCASE("copy") {
            test::pool::queue from;
            for (size_t b = 0; b < 10; ++b) {
                from = pool.request();
            }
            CHECK(from.count() == 10);
            test::pool::queue c1;
            c1.copy(from);
            CHECK(from.count() == 10);
            CHECK(c1.count() == 10);
            while (!c1.empty()) {
                test::pool::handle obj = c1;
                CHECK(obj.use_count() == 2);
            }
            CHECK(c1.count() == 0);
            while (!from.empty()) {
                test::pool::handle obj = from;
                CHECK(obj.use_count() == 1);
            }
            CHECK(from.count() == 0);
            CHECK(pool.full());
            for (size_t b = 0; b < 90; ++b) {
                from = pool.request();
            }
            CHECK(pool.count() == 10);
            CHECK(from.count() == 90);
            c1.copy(from);
            test::pool::queue c2;
            c2.copy(from);
            test::pool::queue c3;
            c3.copy(from);
            test::pool::queue c4;
            c4.copy(from);
            test::pool::queue c5;
            c5.copy(from);
            CHECK(pool.count() == 10);
            while (!c1.empty()) {
                test::pool::handle obj = c1;
                CHECK(obj.use_count() == 6);
            }
            CHECK(c1.empty());
            CHECK(pool.count() == 10);
            while (!c2.empty()) {
                test::pool::handle obj = c2;
                CHECK(obj.use_count() == 5);
            }
            CHECK(c2.empty());
            CHECK(pool.count() == 10);
            c3.flush();
            CHECK(c3.empty());
            CHECK(pool.count() == 10);
            c4.flush();
            CHECK(c4.empty());
            CHECK(pool.count() == 10);
            while (!c5.empty()) {
                test::pool::handle obj = c5;
                CHECK(obj.use_count() == 2);
            }
            CHECK(c5.empty());
            from.flush();
            CHECK(from.empty());
            CHECK(pool.full());
        }
        pool.destroy();
    }
}
