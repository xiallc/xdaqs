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

/** @file test_pixie_param.cpp
 * @brief Provides test coverage for patters and variables
 */

#include <doctest/doctest.h>
#include <pixie/param.hpp>
#include <pixie/utils/io.hpp>

static const char* enable_disable[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "par: ",
    "    enabled:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    disabled:",
    "        enable: false",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    nullptr
};

static const char* scopes[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "var:",
    "    controller:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    chan:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    nullptr
};

static const char* modes[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "var:",
    "    rw:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    ro:",
    "        enable: true",
    "        mode: ro",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    wr:",
    "        enable: true",
    "        mode: wr",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    rd_wronce:",
    "        enable: true",
    "        mode: rd_wronce",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    nullptr
};

static const char* sync_modes[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "var:",
    "    none:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    to_hw:",
    "        enable: true",
    "        mode: rw",
    "        sync: to-hardware",
    "        scope: channel",
    "        data: *data-type",
    "    from_hw:",
    "        enable: true",
    "        mode: rw",
    "        sync: from-hardware",
    "        scope: channel",
    "        data: *data-type",
    nullptr
};

static const char* datas[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "var:",
    "    unsigned:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    "    signed:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: signed",
    "            word: 32",
    "            offset: 0",
    "    ieee754:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: ieee754",
    "            word: 32",
    "            offset: 0",
    "    float:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: float",
    "            word: 32",
    "            offset: 0",
    "    network:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: network",
    "            word: 32",
    "            offset: 0",
    "    us8:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 8",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    "    uw8:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 8",
    "            offset: 0",
    "    uw16:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 16",
    "            offset: 0",
    "    uw32:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    "    uw64:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 64",
    "            offset: 0",
    "    uo10:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 10",
   nullptr
};

static const char* par_scopes[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "par:",
    "    controller:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    chan:",
    "        enable: true",
    "        mode: rw",
    "        scope: channel",
    "        data: *data-type",
    nullptr
};

static const char* par_vars[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "var:",
    "    v1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    v2:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    v3:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "par:",
    "    p1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        var: v1",
    "        data: *data-type",
    "    p2:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        var: v2",
    "        data: *data-type",
    "    p3:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        var: v3",
    "        data: *data-type",
    nullptr
};

static const char* bad_no_enable[] = {
    "var:",
    "    bad:",
    "        scope: controller",
    "        mode: rw",
    "        sync: none",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_no_scope[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_no_mode[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_no_sync[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_no_data[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    nullptr
};

static const char* bad_no_data_type[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_no_data_word[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            offset: 0",
    nullptr
};

static const char* bad_no_data_offset[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    nullptr
};

static const char* bad_scope[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: bad",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_mode[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: bad",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_sync[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        scope: controller",
    "        sync: bad",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_data_type[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: bad",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_data_size[] = {
    "var:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 0",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* bad_par_var[] = {
    "par:",
    "    bad:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        var: bad",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* variable_test[] = {
    "par:",
    "    p1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        var: v1",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    "    p2:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        var: v2",
    "        data:",
    "            size: 6",
    "            type: unsigned",
    "            word: 8",
    "            offset: 0",
    "    p3:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        var: v3",
    "        data:",
    "            size: 1",
    "            type: ieee754",
    "            word: 32",
    "            offset: 0",
    "    p4:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        var: v6",
    "        data:",
    "            size: 1",
    "            type: ieee754",
    "            word: 32",
    "            offset: 0",
    "var:",
    "    v1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    "    v2:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 3",
    "            type: unsigned",
    "            word: 16",
    "            offset: 0",
    "    v3:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: ieee754",
    "            word: 32",
    "            offset: 0",
    "    v4:",
    "        enable: true",
    "        mode: wr",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: ieee754",
    "            word: 32",
    "            offset: 0",
    "    v5:",
    "        enable: true",
    "        mode: ro",
    "        sync: none",
    "        scope: controller",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    "    v6:",
    "        enable: true",
    "        mode: ro",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 32",
    "            offset: 0",
    nullptr
};

static const char* merge_1[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "par:",
    "    D1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    P1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    P2:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    d1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    p1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    p2:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "var:",
    "    D1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    V1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    V2:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    d1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    v1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    v2:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    nullptr
};

static const char* merge_2[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "par:",
    "    D1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    P3:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    P4:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    d1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    p3:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    p4:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "var:",
    "    D1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    V3:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    V4:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    d1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    v3:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    v4:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    nullptr
};

static const char* bad_merge_1[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "par:",
    "    D1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    B1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    d1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    b1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    nullptr
};

static const char* bad_merge_2[] = {
    "defaults:",
    "    data-type: &data-type",
    "        size: 1",
    "        type: unsigned",
    "        word: 32",
    "        offset: 0",
    "par:",
    "    D1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    B1:",
    "        enable: true",
    "        mode: ro",
    "        sync: none",
    "        scope: controller",
    "        data: *data-type",
    "    d1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data: *data-type",
    "    b1:",
    "        enable: true",
    "        mode: rw",
    "        sync: none",
    "        scope: channel",
    "        data:",
    "            size: 1",
    "            type: unsigned",
    "            word: 16",
    "            offset: 0",
    nullptr
};

static void load(const std::string feature_set, const char** text) {
    std::string s;
    while (*text != nullptr) {
        s += *text;
        s += '\n';
        ++text;
    }
    xia::util::io::membuf sbuf(s.data(), s.size());
    std::istream in(&sbuf);
    xia::pixie::param::load(feature_set, in);
}

TEST_SUITE("xia::pixie::param") {
    using enabledisable = xia::pixie::param::enabledisable;
    using scope = xia::pixie::param::scope;
    using rwrowr = xia::pixie::param::rwrowr;
    using word_format = xia::pixie::param::word_format;
    using variables = xia::pixie::param::variables;
    TEST_CASE("Ident") {
        SUBCASE("construct") {
            xia::pixie::param::id_type d1;
            CHECK(d1.str() == "invalid");
            CHECK_NOTHROW(
                xia::pixie::param::id_type(
                    0, xia::pixie::param::id_type::ctrl_var, 0));
            CHECK_NOTHROW(
                xia::pixie::param::id_type(
                    0, xia::pixie::param::id_type::ctrl_par, 0));
            CHECK_NOTHROW(
                xia::pixie::param::id_type(
                    0, xia::pixie::param::id_type::chan_var, 0, 0));
            CHECK_NOTHROW(
                xia::pixie::param::id_type(
                    0, xia::pixie::param::id_type::chan_par, 0, 0));
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type(
                    0, xia::pixie::param::id_type::ctrl_var, 0, 0),
                "param: id: controller key has channel: feature-set=0 var=0",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type(
                    0, xia::pixie::param::id_type::ctrl_par, 0, 0),
                "param: id: controller key has channel: feature-set=0 var=0",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type(
                    0, xia::pixie::param::id_type::chan_var, 0),
                "param: id: no channel for channel key: feature-set=0 var=0",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type(
                    0, xia::pixie::param::id_type::chan_par, 0),
                "param: id: no channel for channel key: feature-set=0 var=0",
                xia::pixie::error::error);
            const auto i1 = xia::pixie::param::id_type(
                0, xia::pixie::param::id_type::ctrl_var, 0);
            const auto c1(i1);
            CHECK(i1.str() == c1.str());
        }
        SUBCASE("operators") {
            const auto i1 = xia::pixie::param::id_type(
                0, xia::pixie::param::id_type::ctrl_var, 0);
            xia::pixie::param::id_type c2;
            CHECK_NOTHROW(c2 = i1);
            CHECK(i1.str() == c2.str());
        }
    }
    TEST_CASE("Load") {
        SUBCASE("enable/disable") {
            xia::pixie::param::clear();
            CHECK(xia::pixie::param::have_feature_set() == false);
            CHECK_NOTHROW(load("enable-disable", enable_disable));
            CHECK(xia::pixie::param::have_feature_set() == true);
            CHECK(
                xia::pixie::param::have_feature_set("enable-disable") == true);
            xia::pixie::param::parameter_set params;
            CHECK_THROWS_WITH_AS(
                params.insert("not-found", 0),
                "param: feature-set: find: not found: not-found",
                xia::pixie::error::error);
            CHECK_NOTHROW(params.insert("enable-disable", 0));
            CHECK_NOTHROW(params.insert("enable-disable", 0, 0));
            CHECK_NOTHROW(params.insert("enable-disable", 0, 1));
            CHECK_NOTHROW(params.insert("enable-disable", 0, 3));
            CHECK_NOTHROW(params.find_par("enabled"));
            const auto& enabled = params.find_par_description("enabled");
            CHECK(enabled->state == enabledisable::enable);
            CHECK(enabled->enabled() == true);
            CHECK_THROWS_WITH_AS(
                params.find_par("disabled"),
                "param: find-par: not found: disabled",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                params.find_par_description("disabled"),
                "param: find-par-description: not found: disabled",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                params.find_var("controller"),
                "param: find-var: not found: controller",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                params.find_var_description("controller"),
                "param: find-var-description: not found: controller",
                xia::pixie::error::error);
        }
        SUBCASE("scope") {
            xia::pixie::param::clear();
            CHECK(xia::pixie::param::have_feature_set() == false);
            CHECK_NOTHROW(load("scopes", scopes));
            CHECK(xia::pixie::param::have_feature_set() == true);
            CHECK(xia::pixie::param::have_feature_set("scopes") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("scopes", 0));
            CHECK_THROWS_WITH_AS(
                params.find_var("controller", 0),
                "param: find-var: invalid channel: 0",
                xia::pixie::error::error);
            CHECK_NOTHROW(params.find_var("controller"));
            auto noid = params.find_var("controller", 1, false);
            CHECK(noid.valid() == false);
            CHECK_NOTHROW(params.insert("scopes", 0, 0));
            CHECK_NOTHROW(params.insert("scopes", 0, 1));
            CHECK_NOTHROW(params.find_var("chan", 0));
            CHECK_THROWS_WITH_AS(
                params.find_var("chan", 10),
                "param: find-var: invalid channel: 10",
                xia::pixie::error::error);
            const auto& mod = params.find_var_description("controller");
            CHECK(mod->which == scope::controller);
            const auto& chan = params.find_var_description("chan", 0);
            CHECK(chan->which == scope::chan);
            CHECK_THROWS_WITH_AS(
                params.find_par("controller"),
                "param: find-par: not found: controller",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                params.find_par_description("controller"),
                "param: find-par-description: not found: controller",
                xia::pixie::error::error);
        }

        SUBCASE("mode (rwrowr)") {
            xia::pixie::param::clear();
            CHECK(xia::pixie::param::have_feature_set() == false);
            CHECK_NOTHROW(load("modes", modes));
            CHECK(xia::pixie::param::have_feature_set() == true);
            CHECK(xia::pixie::param::have_feature_set("modes") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("modes", 0));
            const auto& rw = params.find_var_description("rw");
            CHECK(rw->mode == rwrowr::rw);
            CHECK(rw->writeable() == true);
            const auto& ro = params.find_var_description("ro");
            CHECK(ro->mode == rwrowr::ro);
            CHECK(ro->writeable() == false);
            const auto& wr = params.find_var_description("wr");
            CHECK(wr->mode == rwrowr::wr);
            CHECK(wr->writeable() == true);
            const auto& rd_wronce =params.find_var_description("rd_wronce");
            CHECK(rd_wronce->mode == rwrowr::rd_wronce);
            CHECK(rd_wronce->writeable() == true);
        }
        SUBCASE("sync") {
            xia::pixie::param::clear();
            CHECK_NOTHROW(load("sync-modes", sync_modes));
            CHECK(xia::pixie::param::have_feature_set() == true);
            CHECK(xia::pixie::param::have_feature_set("sync-modes") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("sync-modes", 0));
            CHECK_NOTHROW(params.insert("sync-modes", 0, 0));
        }
        SUBCASE("datas") {
            xia::pixie::param::clear();
            CHECK_NOTHROW(load("datas", datas));
            CHECK(xia::pixie::param::have_feature_set() == true);
            CHECK(xia::pixie::param::have_feature_set("datas") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("datas", 0));
            CHECK_NOTHROW(params.insert("datas", 0, 0));
            CHECK_NOTHROW(params.insert("datas", 0, 1));
            CHECK_NOTHROW(params.find_var("unsigned", 0));
            const auto& u = params.find_var_description("unsigned", 0);
            CHECK(u->data.type == word_format::word_unsigned);
            const auto& s = params.find_var_description("signed", 0);
            CHECK(s->data.type == word_format::word_signed);
            const auto& i = params.find_var_description("ieee754", 0);
            CHECK(i->data.type == word_format::word_ieee754);
            const auto& f = params.find_var_description("float", 0);
            CHECK(f->data.type == word_format::word_float);
            const auto& n = params.find_var_description("network", 0);
            CHECK(n->data.type == word_format::word_network);
            const auto& us8 = params.find_var_description("us8", 0);
            CHECK(us8->data.type == word_format::word_unsigned);
            CHECK(us8->data.size == 8);
            const auto& uw8 = params.find_var_description("uw8", 0);
            CHECK(uw8->data.word_size == 8);
            const auto& uw16 = params.find_var_description("uw16", 0);
            CHECK(uw16->data.word_size == 16);
            const auto& uw32 = params.find_var_description("uw32", 0);
            CHECK(uw32->data.word_size == 32);
            const auto& uw64 = params.find_var_description("uw64", 0);
            CHECK(uw64->data.word_size == 64);
            const auto& uo10 = params.find_var_description("uo10", 0);
            CHECK(uo10->data.offset == 10);
        }
        SUBCASE("par scope") {
            xia::pixie::param::clear();
            CHECK_NOTHROW(load("par-scopes", par_scopes));
            CHECK(xia::pixie::param::have_feature_set() == true);
            CHECK(xia::pixie::param::have_feature_set("par-scopes") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("par-scopes", 0));
            CHECK_NOTHROW(params.insert("par-scopes", 0, 0));
            CHECK_NOTHROW(params.insert("par-scopes", 0, 1));
            CHECK_NOTHROW(params.find_par("controller"));
            CHECK_THROWS_WITH_AS(
                params.find_var("controller", 0),
                "param: find-var: channel=0: not found: controller",
                xia::pixie::error::error);
            CHECK_NOTHROW(params.find_par("chan", 1));
            auto& mod = params.find_par_description("controller");
            CHECK(mod->which == scope::controller);
            auto& chan = params.find_par_description("chan", 0);
            CHECK(chan->which == scope::chan);
        }
        SUBCASE("par var") {
            xia::pixie::param::clear();
            CHECK_NOTHROW(load("par-vars", par_vars));
            CHECK(xia::pixie::param::have_feature_set() == true);
            CHECK(xia::pixie::param::have_feature_set("par-vars") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("par-vars", 0));
            CHECK_NOTHROW(params.insert("par-vars", 0, 0));
            CHECK_NOTHROW(params.insert("par-vars", 0, 1));
            CHECK_NOTHROW(params.find_par("p1"));
            auto& p1 = params.par(params.find_par("p1"));
            CHECK_NOTHROW(params.find_var("v1"));
            auto v1 = params.find_var("v1");
            CHECK(p1.par_var == v1);
            CHECK_NOTHROW(params.find_par("p2", 0));
            auto& p2 = params.par(params.find_par("p2", 0));
            CHECK_NOTHROW(params.find_var("v2", 0));
            auto v2 = params.find_var("v2", 0);
            CHECK(p2.par_var == v2);
            CHECK_NOTHROW(params.find_par("p3", 0));
            auto& p3 = params.par(params.find_par("p3", 0));
            CHECK_NOTHROW(params.find_var("v3", 0));
            auto v3 = params.find_var("v3", 0);
            CHECK(p3.par_var == v3);
        }
        SUBCASE("id") {
            xia::pixie::param::clear();
            CHECK_NOTHROW(load("par-vars:3.4.5", par_vars));
            xia::pixie::param::id_type i1;
            CHECK(i1.valid() == false);
            CHECK(i1.feature_set == xia::pixie::param::invalid_id);
            CHECK(i1.key == xia::pixie::param::id_type::invalid);
            CHECK(i1.var == xia::pixie::param::invalid_id);
            CHECK(i1.channel == -1);
            CHECK(i1.is_channel() == false);
            CHECK(i1.index() == xia::pixie::param::invalid_id);
            CHECK(i1.get_scope() == xia::pixie::param::scope::controller);
            CHECK(i1.str() == "invalid");
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type(0, xia::pixie::param::id_type::ctrl_var, 2, 0),
                "param: id: controller key has channel: feature-set=0 var=2",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type(0, xia::pixie::param::id_type::chan_var, 2),
                "param: id: no channel for channel key: feature-set=0 var=2",
                std::runtime_error);
            xia::pixie::param::id_type i2(0, xia::pixie::param::id_type::ctrl_var, 2);
            i1 = i2;
            CHECK(i1.feature_set == 0);
            CHECK(i1.key == xia::pixie::param::id_type::ctrl_var);
            CHECK(i1.var == 2);
            CHECK(i1.channel == -1);
            xia::pixie::param::id_type i3(i2);
            CHECK(i3.feature_set == 0);
            CHECK(i3.key == xia::pixie::param::id_type::ctrl_var);
            CHECK(i3.var == 2);
            CHECK(i3.channel == -1);
            CHECK(i1.str() == "par-vars:3.4.5:Cv(2)");
            CHECK_NOTHROW(xia::pixie::param::id_type("par-vars:3.4.5:Cv(2)"));
            xia::pixie::param::id_type i4("par-vars:3.4.5:Cv(2)");
            CHECK(i4.feature_set == 0);
            CHECK(i4.key == xia::pixie::param::id_type::ctrl_var);
            CHECK(i4.var == 2);
            CHECK(i4.channel == -1);
            CHECK(i4.str() == "par-vars:3.4.5:Cv(2)");
            xia::pixie::param::id_type i5("par-vars:3.4.5:Cp(6)");
            CHECK(i5.feature_set == 0);
            CHECK(i5.key == xia::pixie::param::id_type::ctrl_par);
            CHECK(i5.var == 6);
            CHECK(i5.channel == -1);
            CHECK(i5.str() == "par-vars:3.4.5:Cp(6)");
            xia::pixie::param::id_type i6("par-vars:3.4.5:cv[16](999)");
            CHECK(i6.feature_set == 0);
            CHECK(i6.key == xia::pixie::param::id_type::chan_var);
            CHECK(i6.var == 999);
            CHECK(i6.channel == 16);
            CHECK(i6.str() == "par-vars:3.4.5:cv[16](999)");
            xia::pixie::param::id_type i7("par-vars:3.4.5:cp[4](77)");
            CHECK(i7.feature_set == 0);
            CHECK(i7.key == xia::pixie::param::id_type::chan_par);
            CHECK(i7.var == 77);
            CHECK(i7.channel == 4);
            CHECK(i7.str() == "par-vars:3.4.5:cp[4](77)");
            xia::pixie::param::id_type i8("par-vars:3.4.5:cp[0](0)");
            CHECK(i8.feature_set == 0);
            CHECK(i8.key == xia::pixie::param::id_type::chan_par);
            CHECK(i8.var == 0);
            CHECK(i8.channel == 0);
            CHECK(i8.str() == "par-vars:3.4.5:cp[0](0)");
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("xxx"),
                "param: id: invalid label: xxx",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("xxx:"),
                "param: id: invalid label: xxx:",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("xxx:abc"),
                "param: feature-set: find: not found: xxx",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:CvXXX"),
                "param: id: invalid label: par-vars:3.4.5:CvXXX",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:Cv"),
                "param: id: invalid label: par-vars:3.4.5:Cv",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:Cv(XXX"),
                "param: id: invalid label: par-vars:3.4.5:Cv(XXX",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:Cv(XXX)"),
                "param: id: invalid label: bad index: par-vars:3.4.5:Cv(XXX)",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:cv[34ee](345)"),
                "param: id: invalid label: bad channel: par-vars:3.4.5:cv[34ee](345)",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:Cv[34](123)"),
                "param: id: invalid label: par-vars:3.4.5:Cv[34](123)",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:Cp[4](13)"),
                "param: id: invalid label: par-vars:3.4.5:Cp[4](13)",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:cv(13)"),
                "param: id: invalid label: par-vars:3.4.5:cv(13)",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                xia::pixie::param::id_type("par-vars:3.4.5:cp(3)"),
                "param: id: invalid label: par-vars:3.4.5:cp(3)",
                std::runtime_error);
        }
        SUBCASE("errors") {
            SUBCASE("no enable") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("no-enable", bad_no_enable),
                    "param: feature-set: missing field: bad: enable",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("no scope") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-no-scope", bad_no_scope),
                    "param: feature-set: missing field: bad: scope",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("no mode") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-no-mode", bad_no_mode),
                    "param: feature-set: missing field: bad: mode",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("no sync") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-no-sync", bad_no_sync),
                    "param: feature-set: missing field: bad: sync",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("no data size") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-no-data", bad_no_data),
                    "param: feature-set: missing field: bad: data",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("no data type") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-no-data-type", bad_no_data_type),
                    "param: feature-set: missing field: bad: type",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("no data word") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-no-data-word", bad_no_data_word),
                    "param: feature-set: missing field: bad: word",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("no data offset") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-no-data-offset", bad_no_data_offset),
                    "param: feature-set: missing field: bad: offset",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("scope") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-scope", bad_scope),
                    "param: feature-set: invalid scope: bad: bad",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("mode") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-mode", bad_mode),
                    "param: feature-set: invalid read/write mode: bad: bad",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("stnc mode") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-sync", bad_sync),
                    "param: feature-set: invalid sync mode: bad: bad",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("data type") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-data-type", bad_data_type),
                    "param: feature-set: invalid data type: bad: bad",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("data size") {
                xia::pixie::param::clear();
                CHECK_THROWS_WITH_AS(
                    load("bad-data-size", bad_data_size),
                    "param: feature-set: invalid data size: bad: cannot be 0",
                    std::runtime_error);
                CHECK(xia::pixie::param::have_feature_set() == false);
            }
            SUBCASE("par var") {
                xia::pixie::param::clear();
                CHECK_NOTHROW(load("bad-par-var", bad_par_var));
                CHECK(xia::pixie::param::have_feature_set() == true);
                xia::pixie::param::parameter_set params;
                CHECK_THROWS_WITH_AS(
                    params.insert("bad-par-var", 0),
                    "param: feature-set: par-var: parameter variable not found: bad",
                    std::runtime_error);
            }
        }
        SUBCASE("variables") {
            xia::pixie::param::clear();
            CHECK_NOTHROW(load("variable-test", variable_test));
            CHECK(xia::pixie::param::have_feature_set("variable-test") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("variable-test", 0));
            CHECK_NOTHROW(params.insert("variable-test", 0, 0));
            CHECK_NOTHROW(params.insert("variable-test", 0, 1));
            SUBCASE("create") {
                const auto p1_d = params.find_par_description("p1");
                xia::pixie::param::variable p1_v(p1_d.get());
                const auto p2_d = params.find_par_description("p2");
                xia::pixie::param::variable p2_v(p2_d.get());
                const auto p3_d = params.find_par_description("p3");
                xia::pixie::param::variable p3_v(p3_d);
                const auto v1_d = params.find_var_description("v3");
                xia::pixie::param::variable v1_v(v1_d);
            }
            SUBCASE("modes") {
                const auto& v4_d = params.find_var_description("v4");
                xia::pixie::param::variable v4_v(v4_d);
                CHECK_NOTHROW(v4_v.set(0x12345678));
                CHECK_THROWS_WITH_AS(
                    v4_v.get<uint32_t>(),
                    "param: get: write only: v4",
                    xia::pixie::error::error);
                const auto& v5_d = params.find_var_description("v5");
                xia::pixie::param::variable v5_v(v5_d);
                CHECK_NOTHROW(v5_v.get<uint32_t>());
                CHECK_THROWS_WITH_AS(
                    v5_v.set(0x12345678),
                    "param: set: read only: v5",
                    xia::pixie::error::error);
            }
            SUBCASE("read/write 32") {
                const auto& p1_d = params.find_par_description("p1");
                xia::pixie::param::variable p1_v(p1_d);
                CHECK(p1_v.get<uint32_t>() != 0x12345678);
                CHECK_NOTHROW(p1_v.set(0x12345678));
                CHECK(p1_v.get<uint32_t>() == 0x12345678);
                CHECK(p1_v.get<uint32_t>(0) == 0x12345678);
                CHECK_THROWS_WITH_AS(
                    p1_v.get<uint32_t>(10),
                    "param: invalid offset: p1: 10",
                    xia::pixie::error::error);
                CHECK_THROWS_WITH_AS(
                    p1_v.get<uint8_t>(),
                    "param: invalid size: p1 size=1 bytes=4",
                    xia::pixie::error::error);
                CHECK_THROWS_WITH_AS(
                    p1_v.get<uint16_t>(),
                    "param: invalid size: p1 size=2 bytes=4",
                    xia::pixie::error::error);
                CHECK(p1_v.get<uint64_t>() == 0x12345678);
                CHECK_THROWS_WITH_AS(
                    p1_v.set<uint8_t>(0xff),
                    "param: invalid size: p1 size=1 bytes=4",
                    xia::pixie::error::error);
                CHECK_THROWS_WITH_AS(
                    p1_v.set<uint16_t>(0xffff),
                    "param: invalid size: p1 size=2 bytes=4",
                    xia::pixie::error::error);
                CHECK_NOTHROW(
                    p1_v.set<uint64_t>(0x1234567812345678));
            }
            SUBCASE("read/write 6x8") {
                const auto& p2_d = params.find_par_description("p2");
                xia::pixie::param::variable p2_v(p2_d);
                CHECK(p2_v.get<uint8_t>(0) != 0x11);
                CHECK(p2_v.get<uint8_t>(1) != 0x22);
                CHECK(p2_v.get<uint8_t>(2) != 0x33);
                CHECK(p2_v.get<uint8_t>(3) != 0x44);
                CHECK(p2_v.get<uint8_t>(4) != 0x55);
                CHECK(p2_v.get<uint8_t>(5) != 0x66);
                CHECK_NOTHROW(p2_v.set<uint8_t>(0x11, 0));
                CHECK_NOTHROW(p2_v.set<uint8_t>(0x22, 1));
                CHECK_NOTHROW(p2_v.set<uint8_t>(0x33, 2));
                CHECK_NOTHROW(p2_v.set<uint8_t>(0x44, 3));
                CHECK_NOTHROW(p2_v.set<uint8_t>(0x55, 4));
                CHECK_NOTHROW(p2_v.set<uint8_t>(0x66, 5));
                CHECK(p2_v.get<uint8_t>(0) == 0x11);
                CHECK(p2_v.get<uint8_t>(1) == 0x22);
                CHECK(p2_v.get<uint8_t>(2) == 0x33);
                CHECK(p2_v.get<uint8_t>(3) == 0x44);
                CHECK(p2_v.get<uint8_t>(4) == 0x55);
                CHECK(p2_v.get<uint8_t>(5) == 0x66);
                CHECK(p2_v.get<uint16_t>() == 0x11);
                CHECK_NOTHROW(
                    p2_v.set<uint64_t>(0x1234567812345678, 1));
            }
            SUBCASE("data types") {
                xia::pixie::param::clear();
                CHECK_NOTHROW(load("datas", datas));
                params.clear();
                CHECK_NOTHROW(params.insert("datas", 0));
                CHECK_NOTHROW(params.insert("datas", 0, 0));
                SUBCASE("unsigned") {
                    const auto& desc = params.find_var_description("unsigned", 0);
                    xia::pixie::param::variable var(desc);
                    CHECK_NOTHROW(var.set<uint32_t>(12345));
                    CHECK(var.get<uint32_t>() == 12345U);
                    CHECK_NOTHROW(var.set<uint64_t>(0xffffffff));
                    CHECK(var.get<uint64_t>() == 0xffffffffu);
                    CHECK_THROWS_WITH_AS(
                        var.get<uint8_t>(),
                        "param: invalid size: unsigned size=1 bytes=4",
                        xia::pixie::error::error);
                    CHECK_THROWS_WITH_AS(
                        var.get<uint16_t>(),
                        "param: invalid size: unsigned size=2 bytes=4",
                        xia::pixie::error::error);
                }
                SUBCASE("signed") {
                    const auto& desc = params.find_var_description("signed", 0);
                    xia::pixie::param::variable var(desc);
                    CHECK_NOTHROW(var.set<int32_t>(-12345));
                    CHECK(var.get<int32_t>() == -12345);
                    CHECK_NOTHROW(var.set<int32_t>(54321));
                    CHECK(var.get<int32_t>() == 54321);
                    CHECK_THROWS_WITH_AS(
                        var.get<int8_t>(),
                        "param: invalid size: signed size=1 bytes=4",
                        xia::pixie::error::error);
                    CHECK_THROWS_WITH_AS(
                        var.get<int16_t>(),
                        "param: invalid size: signed size=2 bytes=4",
                        xia::pixie::error::error);
                }
                SUBCASE("ieee754 / float") {
                    const auto& desc = params.find_var_description("float", 0);
                    xia::pixie::param::variable var(desc);
                    CHECK_NOTHROW(var.set<double>(3.14159));
                    CHECK(var.get<double>() == doctest::Approx(3.14159));
                    CHECK_NOTHROW(var.set<double>(-0.001));
                    CHECK(var.get<double>() == doctest::Approx(-0.001));
                    CHECK_THROWS_WITH_AS(
                        var.set<float>(3.14159f),
                        "param: invalid size: float size=4 bytes=8",
                        xia::pixie::error::error);
                    CHECK_THROWS_WITH_AS(
                        var.get<uint8_t>(),
                        "param: invalid size: float size=1 bytes=8",
                        xia::pixie::error::error);
                }

                SUBCASE("network") {
                    const auto& desc = params.find_var_description("network", 0);
                    xia::pixie::param::variable var(desc);
                    CHECK_NOTHROW(var.set<uint32_t>(0xc0a80001));
                    CHECK(var.get<uint32_t>() == 0xc0a80001);
                    CHECK_THROWS_WITH_AS(
                        var.get<uint16_t>(),
                        "param: invalid size: network size=2 bytes=4",
                        xia::pixie::error::error);
                }

                SUBCASE("word sizes (8, 16, 64)") {
                    const auto& uw8_d = params.find_var_description("uw8", 0);
                    xia::pixie::param::variable uw8_v(uw8_d);
                    CHECK_NOTHROW(uw8_v.set<uint8_t>(0xab));
                    CHECK(uw8_v.get<uint8_t>() == 0xab);
                    CHECK(uw8_v.get<uint32_t>() == 0xab);
                    const auto& uw16_d = params.find_var_description("uw16", 0);
                    xia::pixie::param::variable uw16_v(uw16_d);
                    CHECK_NOTHROW(uw16_v.set<uint16_t>(0xcdef));
                    CHECK(uw16_v.get<uint16_t>() == 0xcdef);
                    CHECK_THROWS_WITH_AS(
                        uw16_v.get<uint8_t>(),
                        "param: invalid size: uw16 size=1 bytes=2",
                        xia::pixie::error::error);
                    const auto& uw64_d = params.find_var_description("uw64", 0);
                    xia::pixie::param::variable uw64_v(uw64_d);
                    CHECK_NOTHROW(uw64_v.set<uint64_t>(0x0123456789abcdef));
                    CHECK(uw64_v.get<uint64_t>() == 0x0123456789abcdef);
                    CHECK_THROWS_WITH_AS(
                        uw64_v.get<uint32_t>(),
                        "param: invalid size: uw64 size=4 bytes=8",
                        xia::pixie::error::error);
                }
                SUBCASE("out-of-bounds offset") {
                    const auto& desc =
                        params.find_var_description("unsigned", 0);
                    xia::pixie::param::variable var(desc);
                    CHECK_THROWS_WITH_AS(
                        var.get<uint32_t>(1),
                        "param: invalid offset: unsigned: 1",
                        xia::pixie::error::error);
                    CHECK_THROWS_WITH_AS(
                        var.set<uint32_t>(100, 5),
                        "param: invalid offset: unsigned: 5",
                        xia::pixie::error::error);
                }
            }
            SUBCASE("read/write events") {
                const auto& p1_d = params.find_par_description("p1");
                xia::pixie::param::variable p1_v(p1_d);
                auto getter_setter = [](
                    uint32_t& val,
                    xia::pixie::param::variable::event event,
                    xia::pixie::param::variable& var,
                    size_t offset) {
                    auto& data = var.value[offset];
                    if (event == xia::pixie::param::variable::event::get) {
                        data.value.set(0xabcdeeff);
                    } else {
                        val = data.value.get<uint32_t>();
                    }
                };
                uint32_t set_val_0 = 0;
                auto getter_setter_0 = [&val = set_val_0, &getter_setter](
                    xia::pixie::param::variable::event event,
                    xia::pixie::param::variable& var,
                    size_t offset) {
                    getter_setter(val, event, var, offset);
                };
                p1_v.insert(getter_setter_0);
                uint32_t set_val_1 = 0;
                auto getter_setter_1 = [&val = set_val_1, &getter_setter](
                    xia::pixie::param::variable::event event,
                    xia::pixie::param::variable& var,
                    size_t offset) {
                    getter_setter(val, event, var, offset);
                };
                p1_v.insert(getter_setter_1);
                CHECK(p1_v.get<uint32_t>() == 0xabcdeeff);
                CHECK(set_val_0 == 0);
                CHECK(set_val_1 == 0);
                CHECK_NOTHROW(p1_v.set(0xbedbeded));
                CHECK(set_val_0 == 0xbedbeded);
                CHECK(set_val_1 == 0xbedbeded);
            }
            SUBCASE("offsets") {
                xia::pixie::param::clear();
                CHECK_NOTHROW(load("datas", datas));
                params.clear();
                CHECK_NOTHROW(params.insert("datas", 0));
                CHECK_NOTHROW(params.insert("datas", 0, 0));
                const auto& us8_d = params.find_var_description("us8", 0);
                xia::pixie::param::variable us8_v(us8_d);
                size_t last_offset = 999;
                size_t change_count = 0;
                us8_v.insert([&last_offset, &change_count](
                                 const xia::pixie::param::variable&, size_t offset) {
                    last_offset = offset;
                    ++change_count;
                });
                CHECK_NOTHROW(us8_v.set<uint32_t>(0x11111111, 0));
                CHECK(change_count == 1);
                CHECK(last_offset == 0);
                CHECK(us8_v.get<uint32_t>(0) == 0x11111111);
                CHECK_NOTHROW(us8_v.set<uint32_t>(0x22222222, 3));
                CHECK(change_count == 2);
                CHECK(last_offset == 3);
                CHECK(us8_v.get<uint32_t>(3) == 0x22222222);
                CHECK_NOTHROW(us8_v.set<uint32_t>(0x33333333, 7));
                CHECK(change_count == 3);
                CHECK(last_offset == 7);
                CHECK(us8_v.get<uint32_t>(7) == 0x33333333);
                CHECK_NOTHROW(us8_v.set<uint32_t>(0x55555555, 5, true));
                CHECK(change_count == 4);
                CHECK(last_offset == 5);
                CHECK(us8_v.get<uint32_t>(5) == 0x55555555);
                CHECK_NOTHROW(us8_v.set<uint32_t>(0x22222222, 3));
                CHECK(change_count == 4);
                CHECK(us8_v.get<uint32_t>(0) == 0x11111111);
                CHECK(us8_v.get<uint32_t>(3) == 0x22222222);
                CHECK(us8_v.get<uint32_t>(7) == 0x33333333);
            }
            SUBCASE("change events") {
                const auto& p1_d = params.find_par_description("p1");
                xia::pixie::param::variable p1_v(p1_d);
                bool change_called = false;
                size_t event_offset = 0;
                p1_v.insert([&change_called, &event_offset](
                                const xia::pixie::param::variable&, size_t offset) {
                    change_called = true;
                    event_offset = offset;
                });
                CHECK(change_called == false);
                CHECK_NOTHROW(p1_v.set(0x12345678));
                CHECK(change_called == true);
                CHECK(event_offset == 0);
                change_called = false;
                CHECK_NOTHROW(p1_v.set(0x12345678));
                CHECK(change_called == false);
                change_called = false;
                CHECK_NOTHROW(p1_v.set(0x99999999, 0, true));
                CHECK(change_called == true);
                change_called = false;
                CHECK(p1_v.get<uint32_t>() == 0x99999999);
                CHECK_NOTHROW(p1_v.set(0x87654321));
                CHECK(change_called == true);
            }
            SUBCASE("dirty flag") {
                const auto& p1_d = params.find_par_description("p1");
                xia::pixie::param::variable p1_v(p1_d);
                bool change_called = false;
                size_t called_offset = 0;
                p1_v.insert([&change_called, &called_offset](
                                const xia::pixie::param::variable&, size_t offset) {
                    change_called = true;
                    called_offset = offset;
                });
                CHECK(p1_v.value[0].dirty == false);
                CHECK(change_called == false);
                CHECK_NOTHROW(p1_v.set(0x12345678));
                CHECK(p1_v.value[0].dirty == true);
                CHECK(change_called == true);
                CHECK(called_offset == 0);
                change_called = false;
                CHECK_NOTHROW(p1_v.clean());
                CHECK(p1_v.value[0].dirty == false);
                CHECK_NOTHROW(p1_v.set(0x12345678));
                CHECK(p1_v.value[0].dirty == false);
                CHECK(change_called == false);
                CHECK_NOTHROW(p1_v.set(0x87654321, 0, true));
                CHECK(p1_v.get<uint32_t>() == 0x87654321);
                CHECK(p1_v.value[0].dirty == false);
                CHECK(change_called == true);
            }
            SUBCASE("direct access") {
                const auto& v1 = params.var("v1");
                CHECK(v1.desc.name == "v1");
                const auto& v2 = params.var(std::string("v2"));
                CHECK(v2.desc.name == "v2");
                const auto& p1 = params.par("p1");
                CHECK(p1.desc.name == "p1");
                const auto& p2 = params.par(std::string("p2"));
                CHECK(p2.desc.name == "p2");
                const auto& v6 = params.var("v6", 0);
                CHECK(v6.desc.name == "v6");
                const auto& p4 = params.par("p4", 0);
                CHECK(p4.desc.name == "p4");
                CHECK_THROWS_WITH_AS(
                    params.var("bad"),
                    "param: find-var: not found: bad",
                    xia::pixie::error::error);
                CHECK_THROWS_WITH_AS(
                    params.par("bad"),
                    "param: find-par: not found: bad",
                    xia::pixie::error::error);
                CHECK_THROWS_WITH_AS(
                    params.var("v6"),
                    "param: find-var: not found: v6",
                    xia::pixie::error::error);
                CHECK_THROWS_WITH_AS(
                    params.par("p4"),
                    "param: find-par: not found: p4",
                    xia::pixie::error::error);
                CHECK_THROWS_WITH_AS(
                    params.var("v1", 0),
                    "param: find-var: channel=0: not found: v1",
                    xia::pixie::error::error);
                CHECK_THROWS_WITH_AS(
                    params.par("p1", 0),
                    "param: find-par: channel=0: not found: p1",
                    xia::pixie::error::error);
            }
            SUBCASE("write once") {
                xia::pixie::param::clear();
                CHECK_NOTHROW(load("modes", modes));
                params.clear();
                CHECK_NOTHROW(params.insert("modes", 0));
                const auto& rd_wronce_d = params.find_var_description("rd_wronce");
                xia::pixie::param::variable rd_wronce_v(rd_wronce_d);
                CHECK(rd_wronce_v.get<uint32_t>() == 0);
                CHECK_NOTHROW(rd_wronce_v.set(0x12345678));
                CHECK(rd_wronce_v.get<uint32_t>() == 0x12345678);
                CHECK_NOTHROW(rd_wronce_v.set(0x87654321));
                CHECK(rd_wronce_v.get<uint32_t>() == 0x12345678);
                /* force the value */
                CHECK_NOTHROW(rd_wronce_v.set(0xdeadbeef, 0, true));
                CHECK(rd_wronce_v.get<uint32_t>() == 0xdeadbeef);
                CHECK_NOTHROW(rd_wronce_v.set("0x87654321"));
                CHECK(rd_wronce_v.get<uint32_t>() == 0xdeadbeef);
            }
            SUBCASE("value guards") {
                /*
                 * The guard is in the set calls and if there is an
                 * exception while parsing and setting or in an event
                 * handle the value is reverted.
                 */
                const auto p1_d = params.find_par_description("p1");
                xia::pixie::param::variable p1_v(p1_d.get());
                bool throw_error = false;
                p1_v.insert(
                    [&throw_error](const xia::pixie::param::variable& , size_t ) {
                        if (throw_error) {
                            throw std::runtime_error("change event");
                        }
                    });
                CHECK_NOTHROW(p1_v.set(12345));
                CHECK(p1_v.get<uint32_t>() == 12345U);
                throw_error = true;
                CHECK_THROWS_WITH_AS(
                    p1_v.set(54321), "change event", std::runtime_error);
                CHECK(p1_v.get<uint32_t>() == 12345U);
            }
        }
    }
    TEST_CASE("Merge") {
        SUBCASE("overlaps") {
            xia::pixie::param::clear();
            CHECK_NOTHROW(load("merge-1", merge_1));
            CHECK(xia::pixie::param::have_feature_set("merge-1") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("merge-1", 0));
            CHECK_NOTHROW(params.insert("merge-1", 0, 0));
            CHECK_NOTHROW(params.insert("merge-1", 0, 1));
            for (auto p : {"D1", "P1", "P2"}) {
                CHECK(params.find_par(p, false).valid() == true);
            }
            for (auto p : {"P3", "P4"}) {
                CHECK(params.find_par(p, false).valid() == false);
            }
            for (auto p : {"d1", "p1", "p2"}) {
                CHECK(params.find_par(p, 0, false).valid() == true);
                CHECK(params.find_par(p, 1, false).valid() == true);
            }
            for (auto p : {"p3", "p4"}) {
                CHECK(params.find_par(p, 0, false).valid() == false);
                CHECK(params.find_par(p, 1, false).valid() == false);
            }
            for (auto p : {"D1", "V1", "V2"}) {
                CHECK(params.find_var(p, false).valid() == true);
            }
            for (auto p : {"V3", "V4"}) {
                CHECK(params.find_var(p, false).valid() == false);
            }
            for (auto p : {"d1", "v1", "v2"}) {
                CHECK(params.find_var(p, 0, false).valid() == true);
                CHECK(params.find_var(p, 1, false).valid() == true);
            }
            for (auto p : {"v3", "v4"}) {
                CHECK(params.find_var(p, 0, false).valid() == false);
                CHECK(params.find_var(p, 1, false).valid() == false);
            }
            CHECK_NOTHROW(load("merge-2", merge_2));
            CHECK(xia::pixie::param::have_feature_set("merge-2") == true);
            CHECK_NOTHROW(params.insert("merge-2", 0));
            CHECK_NOTHROW(params.insert("merge-2", 0, 0));
            CHECK_NOTHROW(params.insert("merge-2", 0, 2));
            /* controller merge all */
            for (auto p : {"D1", "P1", "P2", "P3", "P4"}) {
                CHECK(params.find_par(p, false).valid() == true);
            }
            for (auto p : {"D1", "V1", "V2", "V3", "V4"}) {
                CHECK(params.find_var(p, false).valid() == true);
            }
            /* channels are selective */
            for (auto p : {"d1"}) {
                CHECK(params.find_par(p, 0, false).valid() == true);
                CHECK(params.find_par(p, 1, false).valid() == true);
                CHECK(params.find_par(p, 2, false).valid() == true);
            }
            for (auto p : {"p1", "p2"}) {
                CHECK(params.find_par(p, 0, false).valid() == true);
                CHECK(params.find_par(p, 1, false).valid() == true);
                CHECK(params.find_par(p, 2, false).valid() == false);
            }
            for (auto p : {"p3", "p4"}) {
                CHECK(params.find_par(p, 0, false).valid() == true);
                CHECK(params.find_par(p, 1, false).valid() == false);
                CHECK(params.find_par(p, 2, false).valid() == true);
            }
            for (auto p : {"d1"}) {
                CHECK(params.find_var(p, 0, false).valid() == true);
                CHECK(params.find_var(p, 1, false).valid() == true);
                CHECK(params.find_var(p, 2, false).valid() == true);
            }
            for (auto p : {"v1", "v2"}) {
                CHECK(params.find_var(p, 0, false).valid() == true);
                CHECK(params.find_var(p, 1, false).valid() == true);
                CHECK(params.find_var(p, 2, false).valid() == false);
            }
            for (auto p : {"v3", "v4"}) {
                CHECK(params.find_var(p, 0, false).valid() == true);
                CHECK(params.find_var(p, 1, false).valid() == false);
                CHECK(params.find_var(p, 2, false).valid() == true);
            }
        }
        SUBCASE("errors") {
            xia::pixie::param::clear();
            CHECK_NOTHROW(load("bad-merge-1", bad_merge_1));
            CHECK(xia::pixie::param::have_feature_set("bad-merge-1") == true);
            CHECK_NOTHROW(load("bad-merge-2", bad_merge_2));
            CHECK(xia::pixie::param::have_feature_set("bad-merge-2") == true);
            xia::pixie::param::parameter_set params;
            CHECK_NOTHROW(params.insert("bad-merge-1", 0));
            CHECK_NOTHROW(params.insert("bad-merge-1", 0, 0));
            CHECK_THROWS_WITH_AS(
                params.insert("bad-merge-2", 0),
                "param: feature-set: add: mismatched duplicate: B1",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                params.insert("bad-merge-2", 0, 0),
                "param: feature-set: add: mismatched duplicate: b1",
                xia::pixie::error::error);
        }
    }
}
