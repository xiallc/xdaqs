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

/** @file test_pixie_util.cpp
 * @brief Provides test coverage for SDK utility functions
 */


#include <doctest/doctest.h>

#include <filesystem>

#include <pixie/error.hpp>
#include <pixie/os_compat.h>

#include <pixie/utils/bits.hpp>
#include <pixie/utils/crc.hpp>
#include <pixie/utils/data.hpp>
#include <pixie/utils/error.hpp>
#include <pixie/utils/io.hpp>
#include <pixie/utils/numerics.hpp>
#include <pixie/utils/path.hpp>
#include <pixie/utils/string.hpp>
#include <pixie/utils/thread.hpp>
#include <pixie/utils/time.hpp>
#include <pixie/utils/version.hpp>


/*
 * We need to create a file to test with.
 */
#define CREATE_TEST_FILE 1

#define PATH_TEST_BASENAME "test_pixie_util_file.txt"
#define PATH_TEST_FILE "test-runner/unit/sdk/test_pixie_util_file.txt"

#if CREATE_TEST_FILE
#include <fstream>
#include <sys/stat.h>
#else
#endif /* CREATE_TEST_FILE */

#if XIA_PIXIE_WINDOWS
#define STD_STRING "class std::basic_string<char,struct std::char_traits<char>,class std::allocator<char> >"
#define CHAR_CONST_P "char const * __ptr64"
#define LONG_LONG "__int64"
#define XIA_TIMESTAMP "struct xia::util::data::timestamp"
#elif __FreeBSD__
#define STD_STRING "std::__1::basic_string<char, std::__1::char_traits<char>, std::__1::allocator<char>>"
#define CHAR_CONST_P "char const*"
#define LONG_LONG "long long"
#define XIA_TIMESTAMP "xia::util::data::timestamp"
#else
#define STD_STRING "std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> >"
#define CHAR_CONST_P "char const*"
#define LONG_LONG "long long"
#define XIA_TIMESTAMP "xia::util::data::timestamp"
#endif

static void test_runner_clean() {
    if (std::filesystem::exists("test-runner")) {
        xia::util::io::remove_all("test-runner");
    }
}

static void create_test_file() {
#if CREATE_TEST_FILE
    std::filesystem::create_directories("test-runner/unit/sdk");
    std::ofstream out(PATH_TEST_FILE, std::ios::out | std::ios::binary);
    out << "hello" << std::endl;
    out.close();
#endif
}

static void create_test_files(int files) {
#if CREATE_TEST_FILE
    std::filesystem::create_directories("test-runner/unit/sdk");
    for (int i = 0; i < files; i++) {
        std::string path = "test-runner/unit/sdk/file-" + std::to_string(i);
        std::ofstream out(path, std::ios::out | std::ios::binary);
        out << "hello " << i << std::endl;
        out.close();
    }
#else
    (void) files;
#endif
}

struct id_type {
    using value_type = size_t;
    value_type group;
    value_type number;

    id_type(value_type group_, value_type number_)
    : group(group_), number(number_) {};
    value_type first() {
        return group;
    }
    value_type second() {
        return number;
    }
    bool operator==(const id_type& other) const {
        return group == other.group && number == other.number;
    }
};

/*
 * Terminate the logic call to avoid a wanring
 */
int nop_count;
static void nop(bool value) {
    if (value) {
        ++nop_count;
    }
}

TEST_SUITE("xia::util") {
    TEST_CASE("Test pre") {
        test_runner_clean();
    }
    TEST_CASE("Verify remove_all") {
        SUBCASE("Single file") {
            const std::string path = PATH_TEST_FILE;
            create_test_file();
            CHECK(std::filesystem::exists(path) == true);
            CHECK(xia::util::io::remove_all(path) == 1);
            CHECK(std::filesystem::exists(path) == false);
        }
        SUBCASE("Nested file") {
            const std::string path = "test-runner";
            create_test_file();
            CHECK(std::filesystem::exists(path) == true);
            CHECK(xia::util::io::remove_all(path) == 4);
            CHECK(std::filesystem::exists(path) == false);
        }
        SUBCASE("Multiple nested files") {
            std::string path = "test-runner";
            create_test_files(10);
            CHECK(std::filesystem::exists(path) == true);
            CHECK(xia::util::io::remove_all(path) == 13);
            CHECK(std::filesystem::exists(path) == false);
        }
    }

    TEST_CASE("Verify ostream_guard") {
        auto expected_flags(std::cout.flags());
        auto expected_fill = std::cout.fill();
        {
            xia::util::io::ostream_guard ostream_guard(std::cout);
            std::cout << std::hex << std::setfill('0');
            CHECK(ostream_guard.flags == expected_flags);
            CHECK(ostream_guard.fill == expected_fill);
            CHECK(std::cout.flags() != expected_flags);
            CHECK(std::cout.fill() != expected_fill);
        }
        CHECK(std::cout.flags() == expected_flags);
        CHECK(std::cout.fill() == expected_fill);
    }

    TEST_CASE("Getting values from options") {
        SUBCASE("Get value") {
            CHECK(xia::util::io::get_value<size_t>("100") == size_t(100));
            CHECK(xia::util::io::get_value<size_t>("0100") == size_t(64));
            CHECK(xia::util::io::get_value<size_t>("0x100") == size_t(256));
            CHECK(xia::util::io::get_value<size_t>("-100") == size_t(-100));
            CHECK(xia::util::io::get_value<int>("12345") == 12345);
            CHECK(xia::util::io::get_value<int>("-12345") == -12345);
            CHECK(xia::util::io::get_value<double>("1.2345") == double(1.2345));
            CHECK(xia::util::io::get_value<double>("-1.2345e9") == double(-1.2345e9));
            CHECK_THROWS_WITH_AS(
                xia::util::io::get_value<int>("one-two-thread"),
                "invalid number: one-two-thread", std::runtime_error);
        }
        SUBCASE("Get values") {
            auto vi = xia::util::io::get_values<int>("0,1,2,3,4-8,9,10-19");
            CHECK(vi.size() == 20);
            for (int i = 0; i < int(vi.size()); ++i) {
                CHECK(vi[i] == i);
            }
            CHECK_THROWS_WITH_AS(
                xia::util::io::get_values<int>("2-1"),
                "invalid range: 2-1", std::runtime_error);
            vi = xia::util::io::get_values<int>("0-19", 20);
            CHECK(vi.size() == 20);
            for (int i = 0; i < int(vi.size()); ++i) {
                CHECK(vi[i] == i);
            }
            CHECK_THROWS_WITH_AS(
                xia::util::io::get_values<int>("0-19", 10);,
                "value out of range: 19", std::runtime_error);
            vi = xia::util::io::get_values<int>("0-19", 10, true);
            CHECK(vi.size() == 0);
            vi = xia::util::io::get_values<int>("0-19,9", 10, true);
            CHECK(vi.size() == 1);
            CHECK(vi[0] == 9);
            vi = xia::util::io::get_values<int>("all", 10);
            CHECK(vi.size() == 10);
            for (int i = 0; i < int(vi.size()); ++i) {
                CHECK(vi[i] == i);
            }
            vi = xia::util::io::get_values<int>("all,0-9", 10);
            CHECK(vi.size() == 20);
            for (int i = 0; i < 10; ++i) {
                CHECK(vi[i] == i);
                CHECK(vi[i + 10] == i);
            }
        }
    }

    TEST_CASE("Getting values in set from options") {
        std::vector<size_t> test_set = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        std::vector<size_t> ret_set;
        xia::util::io::get_values_in_set<size_t>(ret_set, "1-10", test_set);
        CHECK(ret_set == test_set);
        ret_set.clear();
        xia::util::io::get_values_in_set<size_t>(ret_set, "1,2,3,4,5,6,7,8,9,10", test_set);
        CHECK(ret_set == test_set);
        ret_set.clear();
        xia::util::io::get_values_in_set<size_t>(ret_set, "all", test_set);
        CHECK(ret_set == test_set);
        ret_set.clear();
        xia::util::io::get_values_in_set<size_t>(ret_set, "1-5,6-10", test_set);
        CHECK(ret_set == test_set);
        ret_set.clear();
        xia::util::io::get_values_in_set<size_t>(ret_set, "1-4,5,6-10", test_set);
        CHECK(ret_set == test_set);
        ret_set.clear();
        std::vector<size_t> test_subset_1 = {1, 2, 3, 4, 7, 8, 9, 10};
        ret_set = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        xia::util::io::get_values_in_set<size_t>(ret_set, "1-4,7-10", test_subset_1);
        CHECK(ret_set == test_subset_1);
        ret_set.clear();
        xia::util::io::get_values_in_set<size_t>(ret_set, "all", test_subset_1);
        CHECK(ret_set == test_subset_1);
        ret_set.clear();
        CHECK_THROWS_WITH_AS(
            xia::util::io::get_values_in_set<size_t>(ret_set, "1-10", test_subset_1),
            "value not in valid set: 5", std::runtime_error);
        ret_set.clear();
        xia::util::io::get_values_in_set<size_t>(ret_set, "1-4", test_set);
        for (size_t i = 1; i <= 4; i++) {
            CHECK(ret_set[i-1] == i);
        }
        ret_set.clear();
        CHECK_THROWS_WITH_AS(
            xia::util::io::get_values_in_set<size_t>(ret_set, "2-1", test_subset_1),
            "invalid range: 2-1", std::runtime_error);
        ret_set.clear();
        CHECK_NOTHROW(xia::util::io::get_values_in_set<size_t>(ret_set, "1-4,5,7-10", test_set));
        std::vector<size_t> test_subset_2 = {1, 2, 3, 4, 5, 7, 8, 9, 10};
        CHECK(ret_set == test_subset_2);
        ret_set.clear();
        CHECK_THROWS_WITH_AS(
            xia::util::io::get_values_in_set<size_t>(ret_set, "1-4,2-1,7-10", test_set),
            "invalid range: 1-4,2-1,7-10", std::runtime_error);
        test_set.clear();
        CHECK_NOTHROW(xia::util::io::get_values_in_set<size_t>(ret_set, "1-10", test_set));
        CHECK(ret_set.empty());
    }

    TEST_CASE("Getting mappings from options") {
        std::vector<id_type> valid_values = {{0,0}, {0,1}, {0,2},
                                             {0,3}, {0,4}, {0,7}};
        std::vector<id_type> valid_values_2 = {{3,4}, {3,5}, {3,7},
                                               {3,8}, {3,10}, {3,11}};
        valid_values.insert(valid_values.end(), valid_values_2.begin(),
                            valid_values_2.end());
        auto mp = xia::util::io::get_ids<id_type>("*", valid_values);
        CHECK(mp.size() == 6);
        for (size_t i = 0; i < mp.size(); ++i) {
            CHECK(mp[i] == valid_values[i]);
        }
        CHECK_THROWS_WITH_AS(xia::util::io::get_ids<id_type>("s.*",
                                                             valid_values),
                             "invalid number: s", std::runtime_error);
        CHECK_THROWS_WITH_AS(xia::util::io::get_ids<id_type>("3.",
                                                             valid_values),
                             "no number(s) provided for group 3",
                             std::runtime_error);
        mp = xia::util::io::get_ids<id_type>("3.*", valid_values);
        CHECK(mp.size() == 6);
        for (size_t i = 0; i < mp.size(); ++i) {
            CHECK(mp[i] == valid_values_2[i]);
        }
        mp = xia::util::io::get_ids<id_type>("3.5", valid_values);
        CHECK(mp.size() == 1);
        CHECK(mp[0].group == 3);
        CHECK(mp[0].number == 5);
        CHECK_THROWS_WITH_AS(xia::util::io::get_ids<id_type>("[3.5,7,11]",
                                                             valid_values),
                             "invalid bracketing: [3", std::runtime_error);
        CHECK_THROWS_WITH_AS(xia::util::io::get_ids<id_type>("3.[5],7,11",
                                                             valid_values),
                             "invalid bracketing: [5],7,11",
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(xia::util::io::get_ids<id_type>("3.[[5,7,11]",
                                                             valid_values),
                             "invalid number: [5", std::runtime_error);
        mp = xia::util::io::get_ids<id_type>("3.[5,7,11]", valid_values);
        std::vector<id_type> exp = {{3,5}, {3,7}, {3,11}};
        CHECK(mp.size() == 3);
        CHECK(mp == exp);
        auto mp2 = xia::util::io::get_ids<id_type>("3.5,7,11", valid_values);
        CHECK(mp2.size() == 3);
        CHECK(mp2 == mp);
        mp = xia::util::io::get_ids<id_type>("[0-4]", valid_values);
        exp = {{0,0}, {0,1}, {0,2}, {0,3}, {0,4}};
        CHECK(mp.size() == 5);
        CHECK(mp == exp);
        mp2 = xia::util::io::get_ids<id_type>("0-4", valid_values);
        CHECK(mp2.size() == 5);
        CHECK(mp2 == mp);
        CHECK_THROWS_WITH_AS(
            xia::util::io::get_ids<id_type>("3.[5-11]", valid_values),
            "value not in valid set: 6", std::runtime_error);
        mp = xia::util::io::get_ids<id_type>("*.*", valid_values);
        CHECK(mp.size() == 12);
        for (size_t i = 0; i < mp.size(); ++i) {
            CHECK(mp[i] == valid_values[i]);
        }
    }

    TEST_CASE("Output value") {
        std::ostringstream o1;
        xia::util::io::output_value(o1, "name", 1, false);
        CHECK(o1.str() == "name = 1 (0x1)");
        std::ostringstream o2;
        xia::util::io::output_value(o2, "name", 0100, false);
        CHECK(o2.str() == "name = 64 (0x40)");
        std::ostringstream o3;
        xia::util::io::output_value(o3, "name", 1.2345, false);
        CHECK(o3.str() == "name = 1.2345");
    }

    TEST_CASE("Humanize") {
      CHECK(xia::util::io::humanize(99) == "99 ");
      CHECK(xia::util::io::humanize(100, 3) == "100.000 ");
      CHECK(xia::util::io::humanize(1024, 3) == "1.000K");
      CHECK(xia::util::io::humanize(1234, 3) == "1.205K");
      CHECK(xia::util::io::humanize(1234 * 1024, 3) == "1.205M");
      CHECK(xia::util::io::humanize(1234 * 1024 * 1024, 3, "ABC") == "1.205GABC");
    }

    TEST_CASE("ieee_float") {
        SUBCASE("Initialization") {
            CHECK(xia::util::numerics::ieee_float(0.5) == 0.5);
            CHECK(xia::util::numerics::ieee_float(xia::util::numerics::ieee_float(0.5)) == 0.5);
            CHECK(xia::util::numerics::ieee_float(0x3f000000u) == 0.5);
        }
        SUBCASE("Equality Operator") {
            CHECK(xia::util::numerics::ieee_float(0.5) == xia::util::numerics::ieee_float(0.5));
        }
        SUBCASE("Cast operator / out()") {
            CHECK(double(xia::util::numerics::ieee_float(0.5)) == 0.5);
            CHECK(double(xia::util::numerics::ieee_float(-0.5)) == -0.5);
        }
        SUBCASE("Sign Bit 0 / Exponent > 0") {
            CHECK(doctest::Approx(xia::util::numerics::ieee_float(0x40490fdbu)) == 3.14159);
            CHECK(doctest::Approx(xia::util::numerics::ieee_float(3.14159)) ==
                  xia::util::numerics::ieee_float(0x40490fdbu));
        }
        SUBCASE("Sign Bit 1 / Exponent > 0") {
            CHECK(doctest::Approx(xia::util::numerics::ieee_float(0xc958a450u)) == -887365);
            CHECK(doctest::Approx(xia::util::numerics::ieee_float(-887365.)) ==
                  xia::util::numerics::ieee_float(0xc958a450u));
        }
        SUBCASE("Sign Bit 0 / Exponent < 0") {
            CHECK(doctest::Approx(xia::util::numerics::ieee_float(0x3e22d0e5u)) == 0.159);
            CHECK(doctest::Approx(xia::util::numerics::ieee_float(0.159)) ==
                  xia::util::numerics::ieee_float(0x3e22d0e5u));
        }
        SUBCASE("Sign Bit 1 / Exponent < 0") {
            CHECK(doctest::Approx(xia::util::numerics::ieee_float(0xbe22d0e5u)) == -0.159);
            CHECK(doctest::Approx(xia::util::numerics::ieee_float(-0.159)) ==
                  xia::util::numerics::ieee_float(0xbe22d0e5u));
        }
        SUBCASE("Sign Bit 0 / Exponent = 0") {
            CHECK(xia::util::numerics::ieee_float(0x3f800000u) == 1.0);
            CHECK(xia::util::numerics::ieee_float(1.0) == xia::util::numerics::ieee_float(0x3f800000u));
        }
        SUBCASE("Sign Bit 1 / Exponent = 0") {
            CHECK(xia::util::numerics::ieee_float(0xbf800000u) == -1.0);
            CHECK(xia::util::numerics::ieee_float(-1.0) == xia::util::numerics::ieee_float(0xbf800000u));
        }
    }

    TEST_CASE("dequote") {
        std::string good = "\"quoted\"";
        xia::util::string::dequote(good);
        CHECK(good == "quoted");

        std::string bad = "\"quoted\'";
        CHECK_THROWS_WITH_AS(xia::util::string::dequote(bad), "invalid quoting: \"quoted\'",
                             std::runtime_error);
    }

    TEST_CASE("debracket") {
        std::string good = "[bracketed]";
        xia::util::string::debracket(good);
        CHECK(good == "bracketed");

        std::string bad = "[bracketed|";
        CHECK_THROWS_WITH_AS(xia::util::string::debracket(bad),
                             "invalid bracketing: [bracketed|",
                             std::runtime_error);

        std::string none = "bracketed";
        CHECK_THROWS_WITH_AS(xia::util::string::debracket(none),
                             "invalid bracketing: bracketed",
                             std::runtime_error);

        std::string extra_bracket = "[sss[ss]";
        xia::util::string::debracket(extra_bracket);
        CHECK(extra_bracket == "sss[ss");

        std::string extra_brackets = "[[[]]]";
        xia::util::string::debracket(extra_brackets);
        CHECK(extra_brackets == "[[]]");
    }

    TEST_CASE("ltrim") {
        std::string test = "    trim";
        xia::util::string::ltrim(test);
        CHECK(test == "trim");
    }

    TEST_CASE("rtrim") {
        std::string test = "trim    ";
        xia::util::string::rtrim(test);
        CHECK(test == "trim");
    }

    TEST_CASE("split") {
        std::string test = "a,b,c,d";
        xia::util::string::strings result;
        SUBCASE("Basic split") {
            xia::util::string::split(result, test, ',', 0, false, false, false);
            CHECK(result == xia::util::string::strings{"a", "b", "c", "d"});
        }
        SUBCASE("Split with limit") {
            xia::util::string::split(result, test, ',', 2, false, false, true);
            CHECK(result == xia::util::string::strings{"a", "b"});
        }
        SUBCASE("Split with spaces") {
            std::string test_w_spaces = "    a,b   ,c,d";
            xia::util::string::split(result, test_w_spaces, ',', 0, true, false, true);
            CHECK(result == xia::util::string::strings{"a", "b", "c", "d"});
        }
        SUBCASE("Split with quotes") {
            std::string test_w_quotes = "\"a\",b,\'c\',d";
            xia::util::string::split(result, test_w_quotes, ',', 0, false, true, true);
            CHECK(result == xia::util::string::strings{"a", "b", "c", "d"});
        }
        SUBCASE("Split with bad quotes") {
            std::string test_w_quotes = "\"a\",b,\'c\",d";
            CHECK_THROWS_WITH_AS(xia::util::string::split(result, test_w_quotes, ',', 0, false, true, true),
                                 "invalid quoting: \'c\"", std::runtime_error);
        }
        SUBCASE("Split with quotes and spaces - in element") {
            result.clear();
            std::string test_w_quotes_and_space = "\"  a\",  b,\'c  \',  d";
            xia::util::string::split(result, test_w_quotes_and_space, ',', 0, true, true, true);
            CHECK(result == xia::util::string::strings{"  a", "b", "c  ", "d"});
        }
        SUBCASE("Split with quotes and spaces - around element") {
            result.clear();
            std::string test_w_quotes_and_space_outside = "  \"a\",  b  ,\'c  \'  ,  d";
            xia::util::string::split(result, test_w_quotes_and_space_outside, ',', 0, true, true, true);
            CHECK(result == xia::util::string::strings{"a", "b", "c  ", "d"});
        }
    }

    TEST_CASE("replace") {
        std::string test = "1-2-3-4-5-6";
        xia::util::string::replace(test, '-', '.');
        CHECK(test == "1.2.3.4.5.6");
    }

    TEST_CASE("starts with") {
        CHECK(xia::util::string::starts_with("check starts with", "check") == true);
        CHECK(xia::util::string::starts_with("check starts with", "check starts with") == true);
        CHECK(xia::util::string::starts_with("check starts with", "check starts with this") == false);
        CHECK(xia::util::string::starts_with("check starts with", "do not check") == false);
    }

    TEST_CASE("tolower") {
        std::string test = "Convert To LOWERcase";
        xia::util::string::tolower(test);
        CHECK(test == "convert to lowercase");
    }

    TEST_CASE("toupper") {
        std::string test = "Convert To UPPERcase";
        xia::util::string::toupper(test);
        CHECK(test == "CONVERT TO UPPERCASE");
    }

    TEST_CASE("check number") {
      CHECK(xia::util::string::check_number("0") == true);
      CHECK(xia::util::string::check_number("-0") == true);
      CHECK(xia::util::string::check_number("1234567890") == true);
      CHECK(xia::util::string::check_number("-1234567890") == true);
      CHECK(xia::util::string::check_number("1.234567890") == true);
      CHECK(xia::util::string::check_number("-.1234") == true);
      CHECK(xia::util::string::check_number(".1e-9") == true);
      CHECK(xia::util::string::check_number("1e9") == true);
      CHECK(xia::util::string::check_number("1e-9") == true);
      CHECK(xia::util::string::check_number("-2e-9") == true);
      CHECK(xia::util::string::check_number("1.23456789a") == false);
      CHECK(xia::util::string::check_number("abc") == false);
      CHECK(xia::util::string::check_number("12abc456") == false);
      CHECK(xia::util::string::check_number_range("1") == true);
      CHECK(xia::util::string::check_number_range("all") == true);
      CHECK(xia::util::string::check_number_range("1-10") == true);
      CHECK(xia::util::string::check_number_range("1-a") == false);
    }

    TEST_CASE("crc32") {
        std::vector<unsigned char> vec_val = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
        const uint32_t expected = 0xcbf43926;
        const std::string expected_str = "cbf43926";

        SUBCASE("Update with a vector") {
            auto chksum1 = xia::util::crc::crc32();
            chksum1.update(vec_val);
            CHECK(chksum1.value == expected);
            CHECK(static_cast<std::string>(chksum1) == expected_str);
        }
        SUBCASE("Update with a stream") {
            auto chksum2 = xia::util::crc::crc32();
            for (const auto val : vec_val)
                chksum2 << val;
            CHECK(chksum2.value == expected);
        }
        SUBCASE("Clear") {
            auto chksum3 = xia::util::crc::crc32();
            chksum3.value = expected;
            chksum3.clear();
            CHECK(chksum3.value == 0);
        }
    }

    TEST_CASE("Timestamps") {
        SUBCASE("ISO-8601 Timestamps") {
            xia::util::time::datetime_timepoint test_time{std::chrono::milliseconds{794765775123}};
            std::string test_time_str = xia::util::time::datetime_iso8601(test_time);
            SUBCASE("Timestamp as string") {
                CHECK(test_time_str == "1995-03-09T16:16:15.123Z");
            }
            SUBCASE("Timestamp as file name") {
                xia::util::time::datetime_iso8601_as_filename(test_time_str);
                CHECK(test_time_str == "1995-03-09T16-16-15.123Z");
            }
        }
        SUBCASE("Setting Timespoints") {
            xia::util::time::timepoint t1;
            t1.set_secs(123);
            CHECK(t1.secs() == 123);
            t1.set_msecs(987654321);
            CHECK(t1.msecs() == 987654321);
            t1.set_usecs(11);
            CHECK(t1.usecs() == 11);
            t1.set_nsecs(100001001);
            CHECK(t1.nsecs() == 100001001);
        }
    }

    TEST_CASE("Path") {
        create_test_file();
        SUBCASE("basename") {
            CHECK(xia::util::path::basename(PATH_TEST_FILE) == PATH_TEST_BASENAME);
#ifdef XIA_PIXIE_WINDOWS
            CHECK(xia::util::path::basename("\\a\\b\\c\\d") == "d");
            CHECK(xia::util::path::basename("\\a\\b\\c/d") == "d");
            CHECK(xia::util::path::basename("/a/b/c\\d") == "d");
#endif
            CHECK(xia::util::path::basename("/a/b/c/d") == "d");
        }
        SUBCASE("dirname") {
            CHECK(xia::util::path::basename(xia::util::path::dirname(PATH_TEST_FILE)) == "sdk");
#ifdef XIA_PIXIE_WINDOWS
            CHECK(xia::util::path::basename(xia::util::path::dirname("\\a\\b\\c\\d")) == "c");
            CHECK(xia::util::path::basename(xia::util::path::dirname("\\a\\b\\c/d")) == "c");
            CHECK(xia::util::path::basename(xia::util::path::dirname("/a/b/c\\d")) == "c");
#endif
            CHECK(xia::util::path::basename(xia::util::path::dirname("/a/b/c/d")) == "c");
        }
        SUBCASE("join") {
#ifdef XIA_PIXIE_WINDOWS
            #define ROOT "c:"
            const char* j_1 = "\\1\\2\\3\\4";
            const char* j_2 = "c:c\\d";
            const char* j_3 = "XYZ\\1\\2\\3\\4";
            const char* j_4 = "EFG\\1\\2\\3\\";
#else /* XIA_PIXIE_WINDOWS */
            #define ROOT "/"
            const char* j_1 = "/1/2/3/4";
            const char* j_2 = "/c/d";
            const char* j_3 = "XYZ/1/2/3/4";
            const char* j_4 = "EFG/1/2/3/";
#endif /* XIA_PIXIE_WINDOWS */
            std::string j;
            j = xia::util::path::join("", {"1", "2", "3", "4"});
            CHECK(j == j_1);
            j = xia::util::path::join("", {"a", "b", ROOT "c", "d"});
            CHECK(j == j_2);
            j = xia::util::path::join("XYZ", {"1", "2", "3", "4"});
            CHECK(j == j_3);
            j = xia::util::path::join("EFG", {"1", "2", "3", ""});
            CHECK(j == j_4);
        }
        SUBCASE("extension") {
            std::string test_good = "testfile.bin";
            std::string test_bad = "testfile";
            std::string test_end = "testfile.";
            std::string ext_good = xia::util::path::extension(test_good);
            std::string ext_bad = xia::util::path::extension(test_bad);
            std::string ext_end = xia::util::path::extension(test_end);
            CHECK(ext_good == "bin");
            CHECK(ext_bad == "testfile");
            CHECK(ext_end == "");
        }
        SUBCASE("exists") {
            CHECK(!xia::util::path::exists("/x/x/x/x/x/x"));
            CHECK(xia::util::path::exists(PATH_TEST_FILE));
            CHECK(xia::util::path::exists(xia::util::path::dirname(PATH_TEST_FILE)));
        }
        SUBCASE("isfile") {
            CHECK(!xia::util::path::isfile("/x/x/x/x/x/x"));
            CHECK(xia::util::path::isfile(PATH_TEST_FILE));
            CHECK(!xia::util::path::isfile(xia::util::path::dirname(PATH_TEST_FILE)));
        }
        SUBCASE("isdir") {
            CHECK(!xia::util::path::isdir("/x/x/x/x/x/x"));
            CHECK(!xia::util::path::isdir(PATH_TEST_FILE));
            CHECK(xia::util::path::isdir(xia::util::path::dirname(PATH_TEST_FILE)));
        }
    }

    TEST_CASE("Thread Workers") {
        using namespace std::chrono_literals;
        std::srand(static_cast<int>(std::time(nullptr)));
        const size_t num_threads = 10;
        xia::util::thread::workers threads;
        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back(
                [t, period = std::rand() % 3000]() {
                    std::this_thread::sleep_for(1ms * period);
                    if (t == 3) {
                        throw xia::pixie::error::error(
                            xia::pixie::error::code::not_supported, "t 3");
                    }
                    if (t == 5) {
                        throw xia::pixie::error::error(
                            xia::pixie::error::code::invalid_value, "t 5");
                    }
                });
        }
        for (auto& t : threads) {
            t.start();
        }
        bool waiter_called = false;
        std::vector<bool> finished_threads(num_threads, false);
        std::vector<xia::util::thread::error::code>
            error_threads(num_threads, xia::util::thread::error::code::success);
        xia::util::thread::waiter_func waiter =
            [&waiter_called](xia::util::thread::workers::size_type running) {
                if (running == 0) {
                    CHECK(running != 0);
                }
                waiter_called = true;
                std::this_thread::sleep_for(20ms);
            };
        xia::util::thread::finished_func thread_finished =
            [&finished_threads](xia::util::thread::workers::size_type t) {
                finished_threads[t] = true;
            };
        xia::util::thread::error_func thread_error =
            [&error_threads](
                xia::util::thread::workers::size_type t,
                xia::util::thread::error::code e) {
                error_threads[t] = e;
            };
        CHECK_THROWS_WITH_AS(
            xia::util::thread::wait_until_finished(
                threads, waiter, thread_finished, thread_error, "has errors"),
            "has errors", xia::pixie::error::error);
        CHECK(waiter_called == true);
        for (auto f : finished_threads) {
            CHECK(f == true);
        }
        CHECK(error_threads[3] == xia::pixie::error::code::not_supported);
        CHECK(error_threads[5] == xia::pixie::error::code::invalid_value);
        threads.clear();
        threads.resize(num_threads);
        for (size_t t = 0; t < threads.size(); ++t) {
            threads[t].body =
                [t, period = std::rand() % 3000]() {
                    std::this_thread::sleep_for(1ms * period);
                    if (t == 3) {
                        throw xia::pixie::error::error(
                            xia::pixie::error::code::not_supported, "t 3");
                    }
                    if (t == 5) {
                        throw xia::pixie::error::error(
                            xia::pixie::error::code::invalid_value, "t 5");
                    }
                };
            threads[t].start();
        }
        CHECK(xia::util::thread::wait_until_finished(threads, 20) !=
              xia::pixie::error::code::success);
    }

    TEST_CASE("file util") {
        xia::util::io::file file;
        CHECK(file.handle == -1);
        CHECK(file.valid() == false);

        const std::vector<uint8_t> data = {2, 3, 5};
        const std::vector<char> data2 = {'A', 'B', 'C'};
        std::vector<uint8_t> read;

        CHECK_THROWS_WITH_AS(
            file.write(data, data.size()), "io: file: write: not open",
            xia::pixie::error::error);
        CHECK_THROWS_WITH_AS(
            file.read(read, data.size()), "io: file: read: not open",
            xia::pixie::error::error);

        std::string filename = "test_file.txt";
        CHECK_THROWS_WITH_AS(
            file.open(filename, xia::util::io::file::flag::rw),
            "io: file: test_file.txt: open: No such file or directory",
            xia::pixie::error::error);
        CHECK_NOTHROW(file.create(filename, xia::util::io::file::flag::rw));
        CHECK(file.valid() == true);
        CHECK_NOTHROW(file.close());
        CHECK(file.valid() == false);

        CHECK_NOTHROW(file.open(filename, xia::util::io::file::flag::rw));
        CHECK(file.valid() == true);


        CHECK(file.write(data, data.size()) == data.size());
        CHECK(file.seek(0, xia::util::io::file::seek_mode::cur) == data.size());
        CHECK(file.write(data) == data.size());
        CHECK(file.seek(0, xia::util::io::file::seek_mode::cur) == data.size() * 2);

        CHECK(file.write(data2, data2.size()) == data2.size());

        size_t full_size = data.size() * 2 + data2.size();

        read.clear();
        read.resize(full_size);

        CHECK(file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(file.read(read) == full_size);
        CHECK(read[0] == 2);
        CHECK(read[1] == 3);
        CHECK(read[2] == 5);
        CHECK(read[3] == 2);
        CHECK(read[4] == 3);
        CHECK(read[5] == 5);
        CHECK(read[6] == 'A');
        CHECK(read[7] == 'B');
        CHECK(read[8] == 'C');

        read.clear();
        read.resize(full_size);
        CHECK(file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(file.read(read, full_size) == full_size);
        CHECK(read[0] == 2);
        CHECK(read[1] == 3);
        CHECK(read[2] == 5);
        CHECK(read[3] == 2);
        CHECK(read[4] == 3);
        CHECK(read[5] == 5);
        CHECK(read[6] == 'A');
        CHECK(read[7] == 'B');
        CHECK(read[8] == 'C');

        read.clear();
        read.resize(full_size);
        CHECK(file.seek(data.size(), xia::util::io::file::seek_mode::set) == data.size());
        CHECK(file.read(read, full_size) == data.size() + data2.size());
        CHECK(read[0] == 2);
        CHECK(read[1] == 3);
        CHECK(read[2] == 5);
        CHECK(read[3] == 'A');
        CHECK(read[4] == 'B');
        CHECK(read[5] == 'C');

        CHECK_NOTHROW(file.close());
        CHECK(file.valid() == false);

        CHECK_NOTHROW(file.open(filename, xia::util::io::file::flag::rw_trunc));
        CHECK(file.valid() == true);
        CHECK(file.seek(0, xia::util::io::file::seek_mode::end) == 0);

        xia::util::thread::workers threads;
        for (size_t t = 0; t < 6; ++t) {
            threads.emplace_back(
                [&file]() {
                    file.close();
        });}
        for (auto& t : threads) {
            t.start();
        }
        CHECK(xia::util::thread::wait_until_finished(threads, 5) == xia::pixie::error::code::success);

        CHECK(file.valid() == false);
        CHECK(remove(filename.c_str()) == 0);
    }

    TEST_CASE("membuf stream") {
        std::string s;
        s += "line 1\n";
        s += "line 2\n";
        s += "line 3\n";
        xia::util::io::membuf sbuf(s.data(), s.size());
        std::istream in(&sbuf);
        std::string line;
        CHECK(std::getline(in, line));
        CHECK(line == "line 1");
        CHECK(std::getline(in, line));
        CHECK(line == "line 2");
        CHECK(std::getline(in, line));
        CHECK(line == "line 3");
        CHECK(!std::getline(in, line));
    }

    TEST_CASE("buffer stream") {
        xia::util::io::bufferstream bufstream;
        auto s1 = std::string("0123456789");
        {
            xia::util::io::bufferstream::reader r1(bufstream);
            CHECK_THROWS_WITH_AS(
                bufstream.push(s1),
                "bufferstream: not created",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                r1.tell(),
                "bufferstream: not created",
                xia::pixie::error::error);
            CHECK_THROWS_WITH_AS(
                r1.seek(100),
                "bufferstream: not created",
                xia::pixie::error::error);
            CHECK_NOTHROW(bufstream.create());
            CHECK(bufstream.available() == xia::util::io::bufferstream::default_page_size);
            CHECK_NOTHROW(bufstream.push(s1));
            CHECK_NOTHROW(bufstream.push(s1));
            CHECK_NOTHROW(bufstream.push(s1));
            CHECK_NOTHROW(bufstream.push(s1));
            CHECK_NOTHROW(bufstream.push(s1));
            CHECK(r1.read(s1, 5) == 5);
            CHECK(s1 == "01234");
            CHECK(r1.tell() == 5);
            CHECK(r1.read(s1, 10) == 10);
            CHECK(s1 == "5678901234");
            CHECK(r1.tell() == 15);
            CHECK(r1.seek(1) == 1);
            CHECK(r1.read(s1, 10) == 10);
            CHECK(s1 == "1234567890");
            CHECK(r1.seek(100) == 50);
            CHECK(r1.size() == 50);
            CHECK(r1.full() == false);
            CHECK(r1.available() == xia::util::io::bufferstream::default_page_size - 50);
            s1.resize(r1.available());
            std::fill(s1.begin(), s1.end(), '#');
            CHECK_NOTHROW(bufstream.push(s1));
            CHECK(r1.available() == 0);
            CHECK(
                r1.seek(xia::util::io::bufferstream::default_page_size - 50) ==
                xia::util::io::bufferstream::default_page_size - 50);
            CHECK(r1.read(s1, 100) == 50);
            s1 = '1';
            CHECK_NOTHROW(bufstream.push(s1));
            CHECK(r1.available() == xia::util::io::bufferstream::default_page_size - 1);
            CHECK(r1.size() == xia::util::io::bufferstream::default_page_size + 1);
        }
        CHECK_NOTHROW(bufstream.destroy());
        bufstream.create(200);
        {
            xia::util::io::bufferstream::reader r2(bufstream);
            CHECK(r2.available() == 200);
            CHECK(r2.full() == false);
            CHECK(r2.seek(0) == 0);
            s1 = "0123456789";
            for (size_t i = 0; i < 10; ++i) {
                CHECK_NOTHROW(bufstream.push(s1));
            }
            CHECK(r2.size() == 100);
            CHECK(r2.available() == 100);
            CHECK(r2.full() == false);
            for (size_t i = 0; i < 10; ++i) {
                CHECK_NOTHROW(bufstream.push(s1));
            }
            CHECK(r2.available() == 0);
            CHECK(r2.full() == true);
        }
    }

    TEST_CASE("byte stream") {
        SUBCASE("checks") {
            xia::util::io::bytestream bs;
            bool b = true;
            CHECK_THROWS_WITH_AS(
                bs.get(b),
                "bytestream: no buffer set",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                bs.set(b),
                "bytestream: no buffer set",
                std::runtime_error);
            const uint8_t ro[1] = { 0 };
            bs.set(ro, sizeof(ro));
            CHECK_NOTHROW(bs.get(b));
            CHECK_THROWS_WITH_AS(
                bs.set(b),
                "bytestream: no write only read buffer set",
                std::runtime_error);
            uint8_t rw[1] = { 0 };
            bs.set(rw, sizeof(rw));
            CHECK_NOTHROW(bs.get(b));
            bs.seek(0);
            CHECK_NOTHROW(bs.set(b));
        }
        SUBCASE("read only") {
            {
                const uint8_t bb[2] = { 0, 1 };
                xia::util::io::bytestream bs(&bb[0], sizeof(bb));
                CHECK_THROWS_WITH_AS(
                    bs.set(true),
                    "bytestream: no write only read buffer set",
                    std::runtime_error);
                bool b;
                bs.get(b);
                CHECK(b == false);
                bs.get(b);
                CHECK(b == true);
                CHECK_THROWS_WITH_AS(
                    bs.get(b),
                    "bytestream: get past end",
                    std::runtime_error);
            }
            {
                const uint8_t bb[2] = { 1, 2 };
                xia::util::io::bytestream bs(&bb[0], sizeof(bb));
                uint8_t u;
                bs.get(u);
                CHECK(u == 1);
                bs.get(u);
                CHECK(u == 2);
                CHECK_THROWS_WITH_AS(
                    bs.get(u),
                    "bytestream: get past end",
                    std::runtime_error);
            }
            {
                const uint8_t bb[2] = { 1, 2 };
                xia::util::io::bytestream bs(&bb[0], sizeof(bb));
                uint16_t u;
                bs.get(u);
                CHECK(u == 0x0102);
                CHECK_THROWS_WITH_AS(
                    bs.get(u),
                    "bytestream: get past end",
                    std::runtime_error);
            }
            {
                const uint8_t bb[4] = { 1, 2, 3, 4 };
                xia::util::io::bytestream bs(&bb[0], sizeof(bb));
                uint32_t u;
                bs.get(u);
                CHECK(u == 0x01020304);
                CHECK_THROWS_WITH_AS(
                    bs.get(u),
                    "bytestream: get past end",
                    std::runtime_error);
            }
        }
        SUBCASE("read") {
            uint8_t b1[43] = { 0 };
            xia::util::io::bytestream bs1(&b1[0], sizeof(b1));
            bool b;
            bs1.get(b);
            CHECK(b == false);
            uint8_t u8;
            bs1.get(u8);
            CHECK(u8 == 0);
            uint16_t u16;
            bs1.get(u16);
            CHECK(u16 == 0);
            uint32_t u32;
            bs1.get(u32);
            CHECK(u32 == 0U);
            for (size_t i = 0; i < sizeof(b1); ++i) {
                b1[i] = static_cast<uint8_t>(i + 1);
            }
            bs1.reset();
            bs1.get(b);
            CHECK(b == true);
            bs1.get(u8);
            CHECK(u8 == 2);
            bs1.get(u16);
            CHECK(u16 == 0x0304);
            bs1.get(u32);
            CHECK(u32 == 0x05060708);
            bs1 >> b
                >> u8
                >> u16
                >> u32;
            CHECK(b == true);
            CHECK(u8 == 10);
            CHECK(u16 == 0x0b0c);
            CHECK(u32 == 0x0d0e0f10);
            std::memcpy(b1, "abcdefghij", 11);
            bs1.reset();
            std::string s;
            bs1.get(s, 10);
            CHECK(s == "abcdefghij");
            std::vector<uint8_t> v;
            bs1.get(v, 10);
        }
        SUBCASE("write") {
            uint8_t b1[43] = { 0 };
            xia::util::io::bytestream bs1(&b1[0], sizeof(b1));
            bs1.seek(0);
            bs1.set(true);
            bs1.set(false);
            bs1.set(uint8_t(2));
            bs1.set(uint16_t(0x3322));
            bs1.set(uint32_t(0x99887766));
            bs1.seek(0);
            bool b;
            bs1.get(b);
            CHECK(b == true);
            bs1.get(b);
            CHECK(b == false);
            uint8_t u8;
            bs1.get(u8);
            CHECK(u8 == 2);
            uint16_t u16;
            bs1.get(u16);
            CHECK(u16 == 0x3322);
            uint32_t u32;
            bs1.get(u32);
            CHECK(u32 == 0x99887766);
        }
    }

#if !XIA_PIXIE_WINDOWS /* Needs admin level */
    TEST_CASE("file_set util - ring") {
        create_test_file();
        xia::util::io::file file;
        xia::util::io::file_set file_set_no_throw("tfsrnt",
            xia::util::io::file_set::ring, 4, true);
        xia::util::io::file_set file_set_throw("tfsrt",
            xia::util::io::file_set::ring, 4, false);

        xia::util::io::file_set::action file_open =
            [&file](auto filename) {
            file.open(filename, xia::util::io::file::flag::wo);
        };

        CHECK_THROWS_WITH_AS(
            file_set_throw.get_file(file_open),
            "io: file_set: directory not set",
            xia::pixie::error::error);
        CHECK_NOTHROW(file_set_no_throw.get_file(file_open));
        CHECK(file_set_no_throw.get_file(file_open) == false);

#if XIA_PIXIE_WINDOWS
        constexpr const char* emsg_1 = "create_directory: "
            "The system cannot find the path specified.: \"test-runner/unit/sdk/fake_folder/fail\"";
#elif __FreeBSD__
        constexpr const char* emsg_1 = "filesystem error: in create_directory: "
          "No such file or directory [\"test-runner/unit/sdk/fake_folder/fail\"]";
#else
        constexpr const char* emsg_1 = "filesystem error: cannot create directory: "
          "No such file or directory [test-runner/unit/sdk/fake_folder/fail]";
#endif
        CHECK_THROWS_WITH_AS(
            file_set_throw.set_base("test-runner/unit/sdk/fake_folder/fail", true),
            emsg_1, std::filesystem::filesystem_error);
        CHECK_NOTHROW(file_set_no_throw.set_base(
              "test-runner/unit/sdk/fake_folder/fail", true));
        CHECK(file_set_no_throw.set_base(
              "test-runner/unit/sdk/fake_folder/fail", true) == false);

        CHECK_THROWS_WITH_AS(
            file_set_throw.set_base("test-runner/unit/sdk/fake_folder", false),
            "io: file_set: bad directory",
            xia::pixie::error::error);
        CHECK_NOTHROW(file_set_no_throw.set_base(
              "test-runner/unit/sdk/fake_folder", false));
        CHECK(file_set_no_throw.set_base(
              "test-runner/unit/sdk/fake_folder", false) == false);

        CHECK_NOTHROW(file_set_throw.set_base(
              "test-runner/unit/sdk/tfsrt", true));
        CHECK(file_set_no_throw.set_base(
              "test-runner/unit/sdk/tfsrnt", true) == true);

        xia::util::io::file_set::action throw_error =
          [](const std::string ) {
            throw xia::pixie::error::error(
                xia::pixie::error::error::code::internal_failure,
                "test error");
        };

        CHECK_THROWS_WITH_AS(
            file_set_throw.get_file(throw_error),
            "test error",
            xia::pixie::error::error);
        CHECK_NOTHROW(file_set_no_throw.get_file(throw_error));
        CHECK(file_set_no_throw.get_file(throw_error) == false);
        CHECK_NOTHROW(file_set_throw.get_file(file_open));
        CHECK(file_set_no_throw.get_file(file_open) == true);

        xia::util::io::file test_file;
        std::vector<uint8_t> read;
        std::vector<uint8_t> data = {0, 1 ,2};
        read.clear();
        read.resize(data.size() + 1);
        CHECK_NOTHROW(file.write(data, data.size()));
        file.close();
        CHECK_NOTHROW(test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-active",
              xia::util::io::file::flag::rw));
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read, data.size()) == data.size());
        CHECK(read[0] == 0);

        CHECK(file_set_no_throw.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();
        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-active", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 1);
        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-3", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 1);
        CHECK_NOTHROW(test_file.close());

        CHECK(file_set_no_throw.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();
        CHECK(file_set_no_throw.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();

        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-3", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 1);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-2", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 0);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-1", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 3);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-0", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 2);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-active", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 3);
        CHECK_NOTHROW(test_file.close());

        xia::util::io::file_set file_set_no_throw_exist("tfsrnt",
            xia::util::io::file_set::ring, 4, true);
        CHECK(file_set_no_throw_exist.set_base(
              "test-runner/unit/sdk/tfsrnt", true) == true);

        CHECK(file_set_no_throw_exist.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();

        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-2", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 4);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-active", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 4);
        CHECK_NOTHROW(test_file.close());

        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfsrnt/tfsrnt-2") == 1);
        file_set_no_throw_exist.clear();
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfsrnt/tfsrnt-active") == 0);
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfsrnt/tfsrnt-0") == 0);
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfsrnt/tfsrnt-1") == 0);
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfsrnt/tfsrnt-2") == 0);
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfsrnt/tfsrnt-3") == 0);

        CHECK(file_set_no_throw_exist.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();

        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-0", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 5);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfsrnt/tfsrnt-active", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 5);
        CHECK_NOTHROW(test_file.close());
    }

    TEST_CASE("file_set util - stack") {
        create_test_file();
        xia::util::io::file file;
        xia::util::io::file_set file_set_no_throw("tfssnt",
            xia::util::io::file_set::stack, 4, true);
        xia::util::io::file_set file_set_throw("tfsst",
            xia::util::io::file_set::stack, 4, false);

        xia::util::io::file_set::action file_open =
            [&file](const std::string filename) {
            file.open(filename, xia::util::io::file::flag::wo);
        };

        CHECK_THROWS_WITH_AS(
            file_set_throw.get_file(file_open),
            "io: file_set: directory not set",
            xia::pixie::error::error);
        CHECK_NOTHROW(file_set_no_throw.get_file(file_open));
        CHECK(file_set_no_throw.get_file(file_open) == false);

#if __FreeBSD__
        const char* emsg_2 = "filesystem error: in create_directory: "
            "No such file or directory [\"test-runner/unit/sdk/fake_folder/fail\"]";
#else
        const char* emsg_2 = "filesystem error: cannot create directory: "
            "No such file or directory [test-runner/unit/sdk/fake_folder/fail]";
#endif
        CHECK_THROWS_WITH_AS(
            file_set_throw.set_base("test-runner/unit/sdk/fake_folder/fail", true),
            emsg_2, std::filesystem::filesystem_error);
        CHECK_NOTHROW(file_set_no_throw.set_base(
              "test-runner/unit/sdk/fake_folder/fail", true));
        CHECK(file_set_no_throw.set_base(
              "test-runner/unit/sdk/fake_folder/fail", true) == false);

        CHECK_THROWS_WITH_AS(
            file_set_throw.set_base("test-runner/unit/sdk/fake_folder", false),
            "io: file_set: bad directory",
            xia::pixie::error::error);
        CHECK_NOTHROW(file_set_no_throw.set_base(
              "test-runner/unit/sdk/fake_folder", false));
        CHECK(file_set_no_throw.set_base(
              "test-runner/unit/sdk/fake_folder", false) == false);

        CHECK_NOTHROW(file_set_throw.set_base(
              "test-runner/unit/sdk/tfsst", true));
        CHECK(file_set_no_throw.set_base(
              "test-runner/unit/sdk/tfssnt", true) == true);

        xia::util::io::file_set::action throw_error =
            [](const std::string ) {
            throw xia::pixie::error::error(
                xia::pixie::error::error::code::internal_failure,
                "test error");
        };

        CHECK_THROWS_WITH_AS(
            file_set_throw.get_file(throw_error),
            "test error",
            xia::pixie::error::error);
        CHECK_NOTHROW(file_set_no_throw.get_file(throw_error));
        CHECK(file_set_no_throw.get_file(throw_error) == false);

        CHECK_NOTHROW(file_set_throw.get_file(file_open));
        CHECK(file_set_no_throw.get_file(file_open) == true);

        xia::util::io::file test_file;
        std::vector<uint8_t> read;
        std::vector<uint8_t> data = {0, 1 ,2};
        read.clear();
        read.resize(data.size() + 1);
        CHECK_NOTHROW(file.write(data, data.size()));
        file.close();
        CHECK_NOTHROW(test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-active",
              xia::util::io::file::flag::rw));
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read, data.size()) == data.size());
        CHECK(read[0] == 0);

        CHECK(file_set_no_throw.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();
        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-active", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 1);
        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-1", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 0);
        CHECK_NOTHROW(test_file.close());

        CHECK(file_set_no_throw.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();
        CHECK(file_set_no_throw.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();

        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-3", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 0);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-2", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 1);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-1", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 2);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-0", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 3);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-active", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 3);
        CHECK_NOTHROW(test_file.close());

        xia::util::io::file_set file_set_no_throw_exist("tfssnt",
            xia::util::io::file_set::stack, 4, true);
        CHECK(file_set_no_throw_exist.set_base(
              "test-runner/unit/sdk/tfssnt", true) == true);

        CHECK(file_set_no_throw_exist.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();

        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-0", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 4);
        CHECK_NOTHROW(test_file.close());

        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-active", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 4);
        CHECK_NOTHROW(test_file.close());

        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfssnt/tfssnt-2") == 1);
        file_set_no_throw_exist.clear();
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfssnt/tfssnt-active") == 0);
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfssnt/tfssnt-0") == 0);
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfssnt/tfssnt-1") == 0);
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfssnt/tfssnt-2") == 0);
        CHECK(std::filesystem::exists("test-runner/unit/sdk/tfssnt/tfssnt-3") == 0);

        CHECK(file_set_no_throw_exist.get_file(file_open) == true);
        data[0]++;
        file.write(data, data.size());
        file.close();

        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-0", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 5);
        CHECK_NOTHROW(test_file.close());
        test_file.open("test-runner/unit/sdk/tfssnt/tfssnt-active", xia::util::io::file::flag::ro);
        CHECK(test_file.seek(0, xia::util::io::file::seek_mode::set) == 0);
        CHECK(test_file.read(read) == data.size());
        CHECK(read[0] == 5);
        CHECK_NOTHROW(test_file.close());
    }
#endif

    TEST_CASE("version") {
        xia::util::version::version v1;
        CHECK(xia::util::version::to_string(v1) == "0.1.0");
        xia::util::version::version v2;
        {
            using namespace xia::util::version;
            v2 = "1.2.3"_version;
        }
        CHECK(xia::util::version::to_string(v2) == "1.2.3");
        CHECK(v1 != v2);
        CHECK(v1 < v2);
        v1.from_string("5.6.7");
        CHECK(v1 > v2);
    }

    TEST_CASE("token editor") {
        xia::util::string::token_editor te1("a,b,e,c");
        CHECK(te1.get() == "a,b,c,e");
        CHECK_NOTHROW(te1.add("d"));
        CHECK(te1.get() == "a,b,c,d,e");
        CHECK_NOTHROW(te1.add("z"));
        CHECK(te1.get() == "a,b,c,d,e,z");
        CHECK_NOTHROW(te1.remove("z"));
        CHECK(te1.get() == "a,b,c,d,e");
        xia::util::string::token_editor te2;
        CHECK_NOTHROW(te2 = "1,4,3,7,2,8");
        CHECK(te2.get() == "1,2,3,4,7,8");
        CHECK(te2.has("7") == true);
        CHECK(te2.has("5") == false);
        xia::util::string::token_editor te3("red:abc,blue:123,green:###", ',', false);
        CHECK(te3.get() == "red:abc,blue:123,green:###");
        CHECK_NOTHROW(te3.update("^red", "red:efg"));
        CHECK(te3.get() == "red:efg,blue:123,green:###");
        CHECK_NOTHROW(te3.update("^pink", "pink:xyz"));
        CHECK(te3.get() == "red:efg,blue:123,green:###,pink:xyz");
        auto gs1 = te3.get("^pink:");
        CHECK(gs1 == "pink:xyz");
        auto gs2 = te3.get("grey");
        CHECK(gs2.empty());
        auto gs3 = te3.get("123");
        CHECK(gs3 == "blue:123");
        std::string s1 = "aaa,ggg,jabc,jcde,jbcd";
        xia::util::string::token_editor te4(s1);
        CHECK(te4.get() == "aaa,ggg,jabc,jbcd,jcde");
        std::string s2 = "3335,3334,567,0123,jbcd";
        CHECK_NOTHROW(te4.set(s2));
        CHECK(te4.get() == "0123,3334,3335,567,jbcd");
        CHECK_NOTHROW(te4.tokens.clear());
        CHECK_NOTHROW(te4 = s2);
        CHECK(te4.get() == "0123,3334,3335,567,jbcd");
        CHECK_NOTHROW(te4.set("test:123,test:456,test:789"));
        CHECK_THROWS_WITH_AS(
            te4.update("^test:", "xxx"),
            "token edit: multiple tokens match: ^test:",
            std::runtime_error);
        CHECK_NOTHROW(
            te4.update("^test:", [](std::string& token) {
                if (token == "test:123") {
                    token = "test:abc";
                    return true;
                }
                return false;
            }));
        CHECK(te4.get() == "test:456,test:789,test:abc");
        CHECK_THROWS_WITH_AS(
            auto gse = te4.get("^test:"),
            "token edit: multiple tokens match: ^test:",
            std::runtime_error);
        CHECK_NOTHROW(te4.remove("^test:"));
        CHECK(te4.tokens.empty() == true);
    }

    TEST_CASE("linear fit") {
        SUBCASE("k = 0 line") {
            xia::util::numerics::linear_fit<double> fit;
            fit.update(1.0, 1.0);
            fit.update(2.0, 1.0);
            fit.update(3.0, 1.0);
            fit.calc();
            CHECK(fit.y(1.0) == doctest::Approx(1.0).epsilon(0.001));
            CHECK(fit.y(3.0) == doctest::Approx(1.0).epsilon(0.001));
            CHECK(fit.y(5.0) == doctest::Approx(1.0).epsilon(0.001));
            CHECK(fit.k == doctest::Approx(0.0).epsilon(0.001));
            CHECK(fit.c == doctest::Approx(1.0).epsilon(0.001));
        }
        SUBCASE("k = 1 line") {
            xia::util::numerics::linear_fit<double> fit;
            fit.update(1.0, 1.0);
            fit.update(2.0, 2.0);
            fit.update(3.0, 3.0);
            fit.calc();
            CHECK(fit.y(1.0) == doctest::Approx(1.0).epsilon(0.001));
            CHECK(fit.y(3.0) == doctest::Approx(3.0).epsilon(0.001));
            CHECK(fit.y(5.0) == doctest::Approx(5.0).epsilon(0.001));
            CHECK(fit.k == doctest::Approx(1.0).epsilon(0.001));
            CHECK(fit.c == doctest::Approx(0.0).epsilon(0.001));
        }
        SUBCASE("k = 0.5 line") {
            xia::util::numerics::linear_fit<double> fit;
            fit.update(1.0, 1.0);
            fit.update(2.0, 1.0);
            fit.update(3.0, 2.0);
            fit.calc();
            CHECK(fit.y(3.0) == doctest::Approx(11.0/6.0).epsilon(0.001));
            CHECK(fit.y(5.0) == doctest::Approx(17.0/6.0).epsilon(0.001));
            CHECK(fit.y(7.0) == doctest::Approx(23.0/6.0).epsilon(0.001));
            CHECK(fit.k == doctest::Approx(0.5).epsilon(0.001));
            CHECK(fit.c == doctest::Approx(1.0/3.0).epsilon(0.001));
        }
        SUBCASE("k = -1 line") {
            xia::util::numerics::linear_fit<double> fit;
            fit.update(1.0, 3.0);
            fit.update(2.0, 2.0);
            fit.update(3.0, 1.0);
            fit.calc();
            CHECK(fit.y(1.0) == doctest::Approx(3.0).epsilon(0.001));
            CHECK(fit.y(3.0) == doctest::Approx(1.0).epsilon(0.001));
            CHECK(fit.y(5.0) == doctest::Approx(-1.0).epsilon(0.001));
            CHECK(fit.k == doctest::Approx(-1.0).epsilon(0.001));
            CHECK(fit.c == doctest::Approx(4.0).epsilon(0.001));
        }
    }

    TEST_CASE("data") {
        SUBCASE("data") {
            CHECK(xia::util::data::get_type<xia::util::data::string>() == xia::util::data::type::string);
            CHECK(xia::util::data::get_type<xia::util::data::stringp>() == xia::util::data::type::string);
            CHECK(xia::util::data::get_type<const char*>() == xia::util::data::type::string);
            CHECK(xia::util::data::get_type<char*>() == xia::util::data::type::string);
            CHECK(xia::util::data::get_type<char[123]>() == xia::util::data::type::string);
            CHECK(xia::util::data::get_type<const char[123]>() == xia::util::data::type::string);
            CHECK(xia::util::data::get_type<xia::util::data::boolean>() == xia::util::data::type::boolean);
            CHECK(xia::util::data::get_type<bool>() == xia::util::data::type::boolean);
            CHECK(xia::util::data::get_type<xia::util::data::integer>() == xia::util::data::type::integer);
            CHECK(xia::util::data::get_type<int>() == xia::util::data::type::integer);
            CHECK(xia::util::data::get_type<long>() == xia::util::data::type::integer);
            CHECK(xia::util::data::get_type<long long>() == xia::util::data::type::integer);
            CHECK(xia::util::data::get_type<xia::util::data::uinteger>() == xia::util::data::type::uinteger);
            CHECK(xia::util::data::get_type<unsigned int>() == xia::util::data::type::uinteger);
            CHECK(xia::util::data::get_type<unsigned long>() == xia::util::data::type::uinteger);
            CHECK(xia::util::data::get_type<unsigned long long>() == xia::util::data::type::uinteger);
            CHECK(xia::util::data::get_type<xia::util::data::real>() == xia::util::data::type::real);
            CHECK(xia::util::data::get_type<double>() == xia::util::data::type::real);
            CHECK(xia::util::data::get_type<float>() == xia::util::data::type::real);
            CHECK(xia::util::data::get_type<xia::util::data::timestamp>() == xia::util::data::type::timestamp);
            CHECK(xia::util::data::get_type<std::atomic_int>() == xia::util::data::type::integer);
            CHECK(xia::util::data::get_type<std::atomic_long>() == xia::util::data::type::integer);
            CHECK(xia::util::data::get_type<std::atomic_uint>() == xia::util::data::type::uinteger);
            CHECK(xia::util::data::get_type<std::atomic_ulong>() == xia::util::data::type::uinteger);
            CHECK(xia::util::data::get_type<std::atomic_size_t>() == xia::util::data::type::uinteger);
        }
        std::string ss("hello world");
        const char* sp = "HELLO WORLD";
        const unsigned int ui = 1;
        xia::util::data::timestamp ts = 1 ;
        SUBCASE("data: string") {
            xia::util::data::variable s1(xia::util::data::type::string);
            CHECK(s1.type_is() == xia::util::data::type::string);
            CHECK(s1.type_is() != xia::util::data::type::boolean);
            CHECK_NOTHROW(s1 = ss);
            CHECK(s1 == ss);
            CHECK(s1 != sp);
            CHECK(s1 > sp);
            CHECK(s1 >= sp);
            CHECK_NOTHROW(s1 = sp);
            CHECK(s1 != ss);
            CHECK(s1 == sp);
            CHECK(s1 < ss);
            CHECK(s1 <= ss);
            CHECK_THROWS_WITH_AS(
                s1 = true, "util::data::type: invalid data type: bool for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                s1 = int(1), "util::data::type: invalid data type: int for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                s1 = 1L, "util::data::type: invalid data type: long for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                s1 = 2UL, "util::data::type: invalid data type: unsigned long for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                s1 = ui, "util::data::type: invalid data type: unsigned int for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                s1 = 1.0, "util::data::type: invalid data type: double for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                s1 = ts,
                "util::data::type: invalid data type: " XIA_TIMESTAMP " for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                nop(s1 == 2UL), "util::data::type: invalid data type: unsigned long for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                nop(s1 != 2UL), "util::data::type: invalid data type: unsigned long for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                nop(s1 < ui), "util::data::type: invalid data type: unsigned int for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                nop(s1 <= ui), "util::data::type: invalid data type: unsigned int for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                nop(s1 > ui), "util::data::type: invalid data type: unsigned int for string",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                nop(s1 >= ui), "util::data::type: invalid data type: unsigned int for string",
                xia::util::data::error);
        }
        SUBCASE("data: boolean") {
            xia::util::data::variable b1(xia::util::data::type::boolean);
            CHECK(b1.type_is() == xia::util::data::type::boolean);
            CHECK(b1.type_is() != xia::util::data::type::string);
            CHECK_THROWS_WITH_AS(
                b1 = ss, "util::data::type: invalid data type: " STD_STRING " for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = sp, "util::data::type: invalid data type: " CHAR_CONST_P " for boolean",
                xia::util::data::error);
            CHECK_NOTHROW(b1 = true);
            CHECK(b1 == true);
            CHECK(b1 != false);
            CHECK(b1 > false);
            CHECK(b1 >= true);
            CHECK(b1.get() == "true");
            CHECK_NOTHROW(b1 = false);
            CHECK(b1 == false);
            CHECK(b1 != true);
            CHECK(b1 < true);
            CHECK(b1 <= false);
            CHECK(b1.get() == "false");
            CHECK_THROWS_WITH_AS(
                b1 = int(1), "util::data::type: invalid data type: int for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = 1, "util::data::type: invalid data type: int for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = 1L, "util::data::type: invalid data type: long for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = 1LL, "util::data::type: invalid data type: " LONG_LONG  " for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = ui, "util::data::type: invalid data type: unsigned int for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = 1U, "util::data::type: invalid data type: unsigned int for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = 1UL, "util::data::type: invalid data type: unsigned long for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = 1ULL, "util::data::type: invalid data type: unsigned " LONG_LONG " for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = 1.0, "util::data::type: invalid data type: double for boolean",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                b1 = ts, "util::data::type: invalid data type: " XIA_TIMESTAMP " for boolean",
                xia::util::data::error);
            /* invalid types for comparison operator are in string */
        }
        SUBCASE("data: integer") {
            xia::util::data::variable i1(xia::util::data::type::integer);
            CHECK(i1.type_is() == xia::util::data::type::integer);
            CHECK(i1.type_is() != xia::util::data::type::string);
            CHECK_THROWS_WITH_AS(
                i1 = ss, "util::data::type: invalid data type: " STD_STRING " for integer",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                i1 = sp, "util::data::type: invalid data type: " CHAR_CONST_P " for integer",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                i1 = true, "util::data::type: invalid data type: bool for integer",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                i1 = false, "util::data::type: invalid data type: bool for integer",
                xia::util::data::error);
            CHECK_NOTHROW(i1 = int(1));
            CHECK(i1 == 1);
            CHECK(i1 == 1U);
            CHECK(i1 == 1LL);
            CHECK(i1 == 1ULL);
            CHECK(i1 < 2);
            CHECK(i1 <= 1);
            CHECK(i1 > -1);
            CHECK(i1 >= -1);
            CHECK(i1.get() == "1");
            CHECK_NOTHROW(i1 = -1);
            CHECK(i1.get() == "-1");
            CHECK_NOTHROW(i1 = -1);
            CHECK_NOTHROW(i1 = 1);
            CHECK_NOTHROW(i1 = 1L);
            CHECK_NOTHROW(i1 = 1LL);
            CHECK_NOTHROW(i1 = ui);
            CHECK_NOTHROW(i1 = 1U);
            CHECK_NOTHROW(i1 = 1UL);
            CHECK_NOTHROW(i1 = 1ULL);
            CHECK_THROWS_WITH_AS(
                i1 = 1.0, "util::data::type: invalid data type: double for integer",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                i1 = ts, "util::data::type: invalid data type: " XIA_TIMESTAMP " for integer",
                xia::util::data::error);
            /* invalid types for comparison operator are in string */
        }
        SUBCASE("data: uinteger") {
            xia::util::data::variable u1(xia::util::data::type::uinteger);
            CHECK(u1.type_is() == xia::util::data::type::uinteger);
            CHECK(u1.type_is() != xia::util::data::type::string);
            CHECK_THROWS_WITH_AS(
                u1 = ss, "util::data::type: invalid data type: " STD_STRING " for uinteger",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                u1 = sp, "util::data::type: invalid data type: " CHAR_CONST_P " for uinteger",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                u1 = true, "util::data::type: invalid data type: bool for uinteger",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                u1 = false, "util::data::type: invalid data type: bool for uinteger",
                xia::util::data::error);
            CHECK_NOTHROW(u1 = int(1));
            CHECK_NOTHROW(u1 = 1);
            CHECK_NOTHROW(u1 = 1L);
            CHECK_NOTHROW(u1 = 1LL);
            CHECK_NOTHROW(u1 = ui);
            CHECK(u1 == ui);
            CHECK(u1 < ui + 1);
            CHECK(u1 <= ui);
            CHECK(u1 > 0);
            CHECK(u1 >= ui);
            CHECK(u1.get() == "1");
            CHECK_NOTHROW(u1 = 0x100);
            CHECK(u1.get() == "256");
            CHECK_NOTHROW(u1 = 1U);
            CHECK_NOTHROW(u1 = 1UL);
            CHECK_NOTHROW(u1 = 1ULL);
            CHECK_THROWS_WITH_AS(
                u1 = 1.0, "util::data::type: invalid data type: double for uinteger",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                u1 = ts, "util::data::type: invalid data type: " XIA_TIMESTAMP " for uinteger",
                xia::util::data::error);
            /* invalid types for comparison operator are in string */
        }
        SUBCASE("data: real") {
            xia::util::data::variable r1(xia::util::data::type::real);
            CHECK(r1.type_is() == xia::util::data::type::real);
            CHECK(r1.type_is() != xia::util::data::type::string);
            CHECK_THROWS_WITH_AS(
                r1 = ss, "util::data::type: invalid data type: " STD_STRING " for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = sp, "util::data::type: invalid data type: " CHAR_CONST_P " for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = true, "util::data::type: invalid data type: bool for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = false, "util::data::type: invalid data type: bool for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = int(1), "util::data::type: invalid data type: int for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = 1, "util::data::type: invalid data type: int for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = 1L, "util::data::type: invalid data type: long for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = 1LL, "util::data::type: invalid data type: " LONG_LONG " for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = ui, "util::data::type: invalid data type: unsigned int for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = 1U, "util::data::type: invalid data type: unsigned int for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = 1UL, "util::data::type: invalid data type: unsigned long for real",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                r1 = 1ULL, "util::data::type: invalid data type: unsigned " LONG_LONG " for real",
                xia::util::data::error);
            CHECK_NOTHROW(r1 = 1.0);
            CHECK(r1.get() == "1.000000000");
            CHECK_NOTHROW(r1 = 1.123456789);
            CHECK(r1.get() == "1.123456789");
            CHECK_THROWS_WITH_AS(
                r1 = ts, "util::data::type: invalid data type: " XIA_TIMESTAMP " for real",
                xia::util::data::error);
        }
        SUBCASE("data: timestamp") {
            xia::util::data::variable t1(xia::util::data::type::timestamp);
            CHECK(t1.type_is() == xia::util::data::type::timestamp);
            CHECK(t1.type_is() != xia::util::data::type::string);
            CHECK_THROWS_WITH_AS(
                t1 = ss, "util::data::type: invalid data type: " STD_STRING " for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = sp, "util::data::type: invalid data type: " CHAR_CONST_P " for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = true, "util::data::type: invalid data type: bool for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = false, "util::data::type: invalid data type: bool for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = int(1), "util::data::type: invalid data type: int for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = 1, "util::data::type: invalid data type: int for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = 1L, "util::data::type: invalid data type: long for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = 1LL, "util::data::type: invalid data type: " LONG_LONG " for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = ui, "util::data::type: invalid data type: unsigned int for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = 1U, "util::data::type: invalid data type: unsigned int for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = 1UL, "util::data::type: invalid data type: unsigned long for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = 1ULL, "util::data::type: invalid data type: unsigned " LONG_LONG " for timestamp",
                xia::util::data::error);
            CHECK_THROWS_WITH_AS(
                t1 = 1.0, "util::data::type: invalid data type: double for timestamp",
                xia::util::data::error);
            CHECK_NOTHROW(t1 = ts);
            CHECK(t1.get() == "0.000000001");
            CHECK_NOTHROW(t1 = xia::util::data::timestamp(1123456789));
            CHECK(t1.get() == "1.123456789");
        }
    }
    TEST_CASE("error handler:") {
        xia::util::error::output out = [](const std::string& ){
            return;
        };
        auto xia_error = []() {
            throw xia::pixie::error::error(xia::pixie::error::error::code::internal_failure,
                "test xia error");
        };
        auto std_runtime_error = []() {
            throw std::runtime_error("test runtime error");
        };
        auto std_invalid_argument = []() {
            throw std::invalid_argument("test invalid argument error");
        };
        auto std_bad_alloc = []() {
            throw std::bad_alloc();
        };
        auto std_exception = []() {
            throw std::exception();
        };
        std::function<int()> return_int = []() {
            int test = 5;
            return test;
        };
        std::function<std::string()> return_str = []() {
            return "test";
        };
        SUBCASE("handle all") {
            CHECK_NOTHROW(xia::util::error::handler(xia_error,
                xia::util::error::handle::all, out));
            CHECK_NOTHROW(xia::util::error::handler(std_runtime_error,
                xia::util::error::handle::all, out));
            CHECK_NOTHROW(xia::util::error::handler(std_invalid_argument,
                xia::util::error::handle::all, out));
            CHECK_NOTHROW(xia::util::error::handler(std_bad_alloc,
                xia::util::error::handle::all, out));
            CHECK_NOTHROW(xia::util::error::handler(std_exception,
                xia::util::error::handle::all, out));
        }
        SUBCASE("handle one") {
            CHECK_NOTHROW(xia::util::error::handler(xia_error,
                xia::util::error::handle::xia_error, out));
            CHECK_THROWS_WITH_AS(xia::util::error::handler(std_runtime_error,
                xia::util::error::handle::xia_error, out),
                "test runtime error", std::runtime_error);
        }
        SUBCASE("handle multiple") {
            CHECK_NOTHROW(xia::util::error::handler(xia_error,
                xia::util::error::handle::xia_error
                | xia::util::error::handle::std_bad_alloc, out));
            CHECK_NOTHROW(xia::util::error::handler(std_bad_alloc,
                xia::util::error::handle::xia_error
                | xia::util::error::handle::std_bad_alloc, out));
            CHECK_THROWS_WITH_AS(xia::util::error::handler(std_runtime_error,
                xia::util::error::handle::xia_error
                | xia::util::error::handle::std_bad_alloc, out),
                "test runtime error", std::runtime_error);
        }
        SUBCASE("handle return") {
            int ret_int = 0;
            std::string ret_str;
            CHECK_NOTHROW(xia::util::error::handler(return_int, ret_int,
                xia::util::error::handle::all, out));
            CHECK(ret_int == 5);
            CHECK_NOTHROW(xia::util::error::handler(return_str, ret_str,
                xia::util::error::handle::all, out));
            CHECK(ret_str == "test");
        }
    }
    TEST_CASE("bits") {
        xia::pixie::param::data_type dt8(
            xia::pixie::param::word_format::word_unsigned,
            1, 8, 0);
        xia::pixie::param::data_type dt16(
            xia::pixie::param::word_format::word_unsigned,
            1, 16, 0);
        xia::pixie::param::data_type dt32(
            xia::pixie::param::word_format::word_unsigned,
            1, 32, 0);
        xia::pixie::param::data_type dt64(
            xia::pixie::param::word_format::word_unsigned,
            1, 64, 0);
        xia::pixie::param::description ds8(
            0, xia::pixie::param::scope::controller,
            xia::pixie::param::enable, xia::pixie::param::rw,
            xia::pixie::param::sync_mode::to_hw,
            dt8, "", "d8", "", "", {},
            {}, "");
        xia::pixie::param::description ds16(
            0, xia::pixie::param::scope::controller,
            xia::pixie::param::enable, xia::pixie::param::rw,
            xia::pixie::param::sync_mode::to_hw,
            dt16, "", "d16", "", "", {},
            {}, "");
        xia::pixie::param::description ds32(
            0, xia::pixie::param::scope::controller,
            xia::pixie::param::enable, xia::pixie::param::rw,
            xia::pixie::param::sync_mode::to_hw,
            dt32, "", "d32", "", "", {},
            {}, "");
        xia::pixie::param::description ds64(
            0, xia::pixie::param::scope::controller,
            xia::pixie::param::enable, xia::pixie::param::rw,
            xia::pixie::param::sync_mode::to_hw,
            dt64, "", "d64", "", "", {},
            {}, "");
        SUBCASE("mask") {
            CHECK(xia::util::bit::mask<int>(0) == 1);
            CHECK(xia::util::bit::mask<int>(16) == (1 << 16));
            CHECK(xia::util::bit::mask<int>(31) == (1 << 31));
            CHECK(xia::util::bit::mask<uint64_t>(63) == (1ULL << 63));
        }
        SUBCASE("checks") {
            CHECK(xia::util::bit::is_set(1, 0) == true);
            CHECK(xia::util::bit::is_mask_set(0xaaaa5555, 0x80000001) == true);
            CHECK(
                xia::util::bit::is_mask_set<uint32_t>(
                    0xaaaa5555, 0x00018000) == false);
            CHECK(xia::util::bit::is_mask_set<uint32_t>(
                      0xaaaa5555, 0x00010001) == false);
            xia::pixie::param::variable v32(ds32, 0);
            v32.set<uint32_t>((1 << 21) | (1 << 14));
            CHECK(xia::util::bit::is_set<uint32_t>(v32, 0, 12) == false);
            CHECK(xia::util::bit::is_set<uint32_t>(v32, 0, 21) == true);
            CHECK(v32.get<uint32_t>() != (1 << 21));
        }
        SUBCASE("mask set/clear") {
            xia::pixie::param::variable v32(ds32, 0);
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 12));
            CHECK(xia::util::bit::is_set<uint32_t>(v32, 0, 12) == true);
            CHECK_NOTHROW(xia::util::bit::clear<uint32_t>(v32, 0, 12));
            CHECK(xia::util::bit::is_set<uint32_t>(v32, 0, 12) == false);
            CHECK(v32.get<uint32_t>() == 0);
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 0));
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 1));
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 2));
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 3));
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 8));
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 9));
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 10));
            CHECK_NOTHROW(xia::util::bit::set<uint32_t>(v32, 0, 11));
            CHECK(xia::util::bit::is_mask_set(v32, 0, 0x00000f0f) == true);
            CHECK(xia::util::bit::is_mask_set(v32, 0, 0x00000f01) == true);
            CHECK(xia::util::bit::is_mask_set(v32, 0, 0x00000f10) == false);
            CHECK(xia::util::bit::is_mask_clear(v32, 0, 0x0000f0f0) == true);
            CHECK(xia::util::bit::is_mask_clear(v32, 0, 0x0000f0f1) == false);
        }
        SUBCASE("copy") {
            xia::pixie::param::variable s16(ds16, 0);
            xia::pixie::param::variable d16(ds32, 0);
            xia::pixie::param::variable s32(ds32, 0);
            xia::pixie::param::variable d32(ds32, 0);
            s32.set<uint32_t>(0xaaaaaaaa);
            CHECK_NOTHROW(
                xia::util::bit::copy<uint32_t, uint32_t>(
                    s32, 0, 14, d32, 0, 0));
            CHECK(d32.get<uint32_t>() == 0);
            CHECK_NOTHROW(
                xia::util::bit::copy<uint32_t, uint32_t>(
                    s32, 0, 15, d32, 0, 0));
            CHECK(d32.get<uint32_t>() == 1);
            d32.set(0);
        }
    }
    TEST_CASE("Test post") {
        test_runner_clean();
    }
}
