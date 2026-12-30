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
 * @brief Defines tests for the aligned object pool
 */

#include <cstring>
#include <vector>

#include <doctest/doctest.h>

#include <cs/aligned.hpp>

/*
 * Specialise the pool and queue for the test
 */
namespace test {
    using value_type = uint32_t;
    using pool = cs::pool::aligned::pool<value_type>;
    using queue = cs::pool::aligned::queue<value_type>;
    using handle = cs::pool::aligned::handle_type<value_type>;
};

/*
 * The aligned is based on the pool and queue and that unit test
 * covers all the standard behaviour
 */
TEST_SUITE("cs::aligned") {
    TEST_CASE("aligned create/destroy") {
        SUBCASE("no actions") {
            test::pool pool;
            CHECK(pool.empty());
            CHECK(!pool.full());
            CHECK(pool.count() == 0);
            CHECK(pool.number == 0);
            pool.create(100, 64, 1000);
            CHECK(!pool.empty());
            CHECK(pool.full());
            CHECK(pool.count() == 100);
            CHECK(pool.number == 100);
            pool.destroy();
            CHECK(pool.empty());
            CHECK(!pool.full());
            CHECK(pool.count() == 0);
            CHECK(pool.number == 0);
        }
        SUBCASE("aligned check posix_memalign") {
#if !defined(_MSC_VER) && defined(_DEBUG)
            /* MSVC with debug asserts in the runtime so do not test */
            {   test::pool pool;
                CHECK_THROWS_WITH_AS(
                  pool.create(100, 0, 1000),
                  "aligned: alloc: 0/1000: Invalid argument", std::runtime_error);
            }
            if (sizeof(int) > 4) {
                test::pool pool;
                CHECK_THROWS_WITH_AS(
                    pool.create(100, 4, 1000),
                    "aligned: alloc: 4: Invalid argument", std::runtime_error);
            }
            {   test::pool pool;
                CHECK_THROWS_WITH_AS(
                    pool.create(100, 3, 1000),
                    "aligned: alloc: 3/1000: Invalid argument", std::runtime_error);
            }
            {   test::pool pool;
                CHECK_THROWS_WITH_AS(
                    pool.create(100, 1000, 1000),
                    "aligned: alloc: 1000/1000: Invalid argument", std::runtime_error);
            }
#endif /* !_MSC_VER && _DEBUG */
        }
        SUBCASE("aligned check buffer memory") {
            std::vector<std::pair<size_t, size_t>> configs = {
                { 8, 16 }, { 8, 17 }, { 8, 123 },
                { 128, 32 }, { 128, 543 }, { 128, 2345 }
            };
            for (auto& c : configs) {
                test::pool pool;
                pool.create(100, std::get<0>(c), std::get<1>(c));
                CHECK(!pool.empty());
                test::handle obj = pool.request();
                uintptr_t addr = reinterpret_cast<uintptr_t>(obj->data.get());
                CHECK((addr & (std::get<0>(c) - 1)) == 0);
                std::memset(obj->data.get(), 0, std::get<1>(c));
            }
        }
    }
}
