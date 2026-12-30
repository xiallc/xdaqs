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
 * @brief Defines tests for the config module
 */

#include <doctest/doctest.h>

#include <iostream>

#include <cs/config.hpp>

TEST_SUITE("cs::config") {
    TEST_CASE("create store, value types") {
        cs::config::store config;
        CHECK(!config.exists("s.1"));
        CHECK_THROWS_WITH_AS(
            config.get("s.1"),
            "config::store: invalid key: s.1", std::runtime_error);
        config.add("s.1", cs::config::value("text text"));
        CHECK(config.data.size() == 1);
        CHECK(config.exists("s.1"));
        CHECK(config.existsf("s.%i", 1));
        CHECK(config.has("s"));
        CHECK(config.has("ss") == false);
        CHECK(config.gets("s.1").size() == 1);
        CHECK(config.get("s.1") == "text text");
        CHECK(config.get("s.1") == false);
        CHECK(config.get("s.1") == 0);
        CHECK(config.get("s.1") == 0.0);
        CHECK(config.getf("s.%i", 1) == "text text");
        CHECK(config.getf("s.%i", 1) == false);
        config.add("b.1", cs::config::value("true"));
        CHECK(config.data.size() == 2);
        CHECK(config.exists("b.1"));
        CHECK(config.has("b"));
        CHECK(config.gets("b.1").size() == 1);
        CHECK(config.get("b.1") == "true");
        CHECK(config.get("b.1") == true);
        CHECK(config.get("b.1") == 1);
        CHECK(config.get("b.1") == 1.0);
        config.add("i.1", cs::config::value("-123456"));
        CHECK(config.data.size() == 3);
        CHECK(config.exists("i.1"));
        CHECK(config.gets("i.1").size() == 1);
        CHECK(config.get("i.1") == "-123456");
        CHECK(config.get("i.1") == false);
        CHECK(config.get("i.1") == -123456);
        CHECK(config.get("i.1") == static_cast<uint64_t>(-123456));
        CHECK(config.get("i.1") == -123456.0);
        config.add("u.1", cs::config::value("123456"));
        CHECK(config.data.size() == 4);
        CHECK(config.exists("u.1"));
        CHECK(config.gets("u.1").size() == 1);
        CHECK(config.get("u.1") == "123456");
        CHECK(config.get("u.1") == false);
        CHECK(config.get("u.1") == static_cast<int64_t>(123456));
        CHECK(config.get("u.1") == 123456);
        CHECK(config.get("u.1") == 123456.0);
        config.add("r.1", cs::config::value("9876.54321"));
        CHECK(config.data.size() == 5);
        CHECK(config.exists("r.1"));
        CHECK(config.gets("r.1").size() == 1);
        CHECK(config.get("r.1") == "9876.54321");
        CHECK(config.get("r.1") == false);
        CHECK(config.get("r.1") == 9876LL);
        CHECK(config.get("r.1") == 9876ULL);
        CHECK(config.get("r.1") == 9876.54321);
        CHECK_THROWS_WITH_AS(
            config.getf("r.%0*i", 200, 1),
            "config::get: key too big: r.%0*i", std::runtime_error);
    }
    TEST_CASE("values") {
        cs::config::store config;
        config.add("a.1.2", cs::config::value("slot 0", true));
        CHECK(config.has("a.1"));
        CHECK(config.exists("a.1.2"));
        CHECK(config.gets("a.1.2").size() == 1);
        config.add("a.1.2", cs::config::value("1", true));
        CHECK(config.gets("a.1.2").size() == 2);
        config.add("a.1.2", cs::config::value("2", true));
        CHECK(config.gets("a.1.2").size() == 3);
        config.add("a.1.2", cs::config::value("slot 3", true));
        CHECK(config.gets("a.1.2").size() == 4);
        auto& vals = config.getsf("a.%i.%i", 1, 2);
        CHECK(vals.size() == 4);
        CHECK(vals[0] == "slot 0");
        CHECK(vals[1] == 1);
        CHECK(vals[2] == 2.0);
        CHECK(vals[3] == "slot 3");
        CHECK_THROWS_WITH_AS(
            config.add("a.1.2", cs::config::value("scalar")),
            "config::add: mixed scalar and array: a.1.2",
            std::runtime_error);
        config.load("abcdefg", false);
        std::string text =
            "a: : x /\\{}\n";
        CHECK_THROWS_WITH_AS(
            config.load_string(text),
            "config: yaml-cpp: error at line 1, column 4: illegal map value",
            std::runtime_error);
    }
    TEST_CASE("yaml/map") {
        cs::config::store config;
        std::string text =
            "a:\n" \
            "  b:\n" \
            "    c: 123\n";
        config.load_string(text);
        CHECK(config.data.size() == 1);
        CHECK(config.get("a.b.c") == 123);
    }
    TEST_CASE("yaml/seq") {
        cs::config::store config;
        std::string text =
            "a:\n" \
            "  b:\n" \
            "    - i: 123\n" \
            "      ii: 987\n" \
            "    - iii:\n" \
            "      - abc\n" \
            "      - def\n" \
            "      - ghi\n" \
            "  c:\n" \
            "    - lmn\n" \
            "    - opq\n" \
            "    - rst\n";
        config.load_string(text);
        CHECK(config.data.size() == 4);
        CHECK(config.get("a.b.i") == 123);
        CHECK(config.get("a.b.ii") == 987);
        auto& v1 = config.gets("a.b.iii");
        CHECK(v1.size() == 3);
        CHECK(v1[0] == "abc");
        CHECK(v1[1] == "def");
        CHECK(v1[2] == "ghi");
        auto& v2 = config.gets("a.c");
        CHECK(v2.size() == 3);
        CHECK(v2[0] == "lmn");
        CHECK(v2[1] == "opq");
        CHECK(v2[2] == "rst");
        config.add("a.b.c", cs::config::value("345", true));
        CHECK_THROWS_WITH_AS(
            config.add("a.b.c", cs::config::value("scalar")),
            "config::add: mixed scalar and array: a.b.c",
            std::runtime_error);
    }
    TEST_CASE("yaml/alias") {
        cs::config::store config;
        std::string text =
            "def:\n" \
            "  one: &one-one\n" \
            "    one-1: &one-one\n" \
            "      one-1-a: abcd\n" \
            "      one-1-b: efgh\n" \
            "      one-1-c:\n" \
            "        - label 1\n" \
            "        - label 2\n" \
            "        - label 3\n" \
            "    one-2:\n" \
            "      one-1: not in one-one\n" \
            "inst:\n" \
            "  two:\n" \
            "    - two-1: *one-one\n";
        config.load_string(text);
        CHECK(config.data.size() == 7);
        CHECK(config.get("def.one.one-1.one-1-a") == "abcd");
        CHECK(config.get("def.one.one-1.one-1-b") == "efgh");
        auto& v1 = config.gets("def.one.one-1.one-1-c");
        CHECK(v1[0] == "label 1");
        CHECK(v1[1] == "label 2");
        CHECK(v1[2] == "label 3");
        CHECK(config.get("def.one.one-2.one-1") == "not in one-one");
        CHECK(config.get("inst.two.two-1.one-1-a") == "abcd");
        CHECK(config.get("inst.two.two-1.one-1-b") == "efgh");
        auto& v2 = config.gets("inst.two.two-1.one-1-c");
        CHECK(v2[0] == "label 1");
        CHECK(v2[1] == "label 2");
        CHECK(v2[2] == "label 3");
    }
    TEST_CASE("yaml/iterator/find/search") {
        cs::config::store config;
        std::string text =
            "a:\n" \
            "  b:\n" \
            "    b-i: 123\n" \
            "    b-ii: 987\n" \
            "    b-iii:\n" \
            "      - abc\n" \
            "      - def\n" \
            "      - ghi\n" \
            "  c:\n" \
            "    c-i: lmn\n" \
            "    c-ii: opq\n" \
            "    c-iii: rst\n" \
            "  d:\n" \
            "    d-i: 1111\n" \
            "    d-ii: 2222\n" \
            "    d-iii: 3333\n";
        config.load_string(text);
        CHECK(config.data.size() == 9);
        const char* all[11] = {
            "123",
            "987",
            "abc",
            "def",
            "ghi",
            "lmn",
            "opq",
            "rst",
            "1111",
            "2222",
            "3333"
        };
        int i = 0;
        for (auto i1 = config.begin(); i1 != config.end(); ++i1) {
            auto& vals = std::get<1>(*i1);
            for (auto& val : vals) {
                CHECK(val == all[i++]);
            }
        }
        i = 8;
        for (auto i2 = config.find("a.d"); i2 != config.end(); ++i2) {
            auto& vals = std::get<1>(*i2);
            for (auto& val : vals) {
                CHECK(val == all[i]);
                if (i < 10) {
                    ++i;
                }
            }
        }
        i = 0;
        for (auto i3 = config.search("a\\.[bc].*"); i3 != config.end(); ++i3) {
            auto& vals = std::get<1>(*i3);
            for (auto& val : vals) {
                CHECK(val == all[i]);
                if (i < 10) {
                    ++i;
                }
            }
        }
    };
    TEST_CASE("overlay") {
        cs::config::store config;
        std::string text =
            "def:\n" \
            "  one:\n" \
            "    one-1:\n" \
            "      one-1-a: a\n" \
            "      one-1-b: b\n" \
            "  two:\n" \
            "    two-1:\n" \
            "      - 1\n" \
            "      - 2\n";
        config.load_string(text);
        CHECK(config.data.size() == 3);
        CHECK(config.get("def.one.one-1.one-1-a") == "a");
        CHECK(config.get("def.one.one-1.one-1-b") == "b");
        const auto& twos_1 = config.gets("def.two.two-1");
        CHECK(twos_1.size() == 2);
        const char* twos_1_vals[2] = {
            "1",
            "2"
        };
        for (size_t ti = 0; ti < twos_1.size(); ++ti) {
            CHECK(twos_1[ti] == twos_1_vals[ti]);
        }
        std::string overlay =
            "def:\n" \
            "  one:\n" \
            "    one-1:\n" \
            "      one-1-a: c\n" \
            "      one-1-b: d\n" \
            "  two:\n" \
            "    two-1:\n" \
            "      - 3\n" \
            "      - 4\n";
        config.load_overlay_text(overlay);
        CHECK(config.data.size() == 3);
        CHECK(config.get("def.one.one-1.one-1-a") == "c");
        CHECK(config.get("def.one.one-1.one-1-b") == "d");
        const auto& twos_2 = config.gets("def.two.two-1");
        CHECK(twos_2.size() == 4);
        const char* twos_2_vals[4] = {
            "1",
            "2",
            "3",
            "4"
        };
        for (size_t ti = 0; ti < twos_2.size(); ++ti) {
            CHECK(twos_2[ti] == twos_2_vals[ti]);
        }
    }
}
