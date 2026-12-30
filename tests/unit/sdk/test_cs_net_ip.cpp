/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2024 Chris Johns, All rights reserved.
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
 * @brief Defines tests for the net ip module
 */

#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include <doctest/doctest.h>

#include <cs/net-ip.hpp>

#ifdef __rtems__
#include <rtems.h>
#endif

#if defined(__rtems__)
static constexpr bool is_rtems = true;
#else /* __rtems__ */
static constexpr bool is_rtems = false;
#endif /* __rtems__ */

#if CS_NET_WINDOWS
/*
 * Windows does not have a unique name for the loopback interface
 * available everywhere and interface names on Windows are not
 * standardised. Get the name from Windows so we can run the test.
 */
#include <iphlpapi.h>

std::string get_loopback_iface_name() {
    ULONG buf_len = 15000;
    std::vector<uint8_t> buf(buf_len);
    auto* addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
        GAA_FLAG_SKIP_DNS_SERVER;

    ULONG r = ::GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, addrs, &buf_len);
    if (r == ERROR_BUFFER_OVERFLOW) {
        buf.resize(buf_len);
        addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        r = ::GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, addrs, &buf_len);
    }
    if (r != NO_ERROR) {
        throw std::runtime_error("GetAdaptersAddresses failed: " + std::to_string(r));
    }

    for (auto* a = addrs; a != nullptr; a = a->Next) {
        if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) {
            return a->AdapterName != nullptr ? a->AdapterName : "";
        }
    }

    throw std::runtime_error("loopback interface not found");
}
static const std::string loopback_iface(get_loopback_iface_name());
#elif __linux__
static const std::string loopback_iface("lo");
#else
static const std::string loopback_iface("lo0");
#endif

using namespace std::chrono_literals;

inline char* strerror_clean(const int errnum) {
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif /* _MSC_VER */
    return strerror(errnum);
#if defined(_MSC_VER)
#pragma warning(pop)
#endif /* _MSC_VER */
}

namespace test {
namespace net {
namespace ip {

using strings = std::vector<std::string>;
void write_strings(const std::filesystem::path name, const strings& lines) {
    std::ofstream out(name);
    for (auto& line : lines) {
        out << line << std::endl;
    }
}
void make_etc_hosts() {
    const std::vector<std::string> etc_hosts = {
        ":1                     localhost localhost.my.domain",
        "127.0.0.1              localhost localhost.my.domain",
        "1.2.3.4                good",
        "300.400.500.600        bad"
    };
    write_strings("/etc/hosts", etc_hosts);
}
void make_etc_services() {
    const std::vector<std::string> etc_services = {
        "tcpmux            1/tcp    #TCP Port Service Multiplexer",
        "tcpmux            1/udp    #TCP Port Service Multiplexer",
        "compressnet       2/tcp    #Management Utility",
        "compressnet       2/udp    #Management Utility",
        "compressnet       3/tcp    #Compression Process",
        "compressnet       3/udp    #Compression Process",
        "rje               5/tcp    #Remote Job Entry",
        "rje               5/udp    #Remote Job Entry",
        "echo              7/tcp",
        "echo              7/udp",
        "echo              7/sctp",
        "discard           9/tcp    sink null",
        "discard           9/udp    sink null",
        "discard           9/sctp   sink null",
        "systat           11/tcp    users        #Active Users",
        "systat           11/udp    users        #Active Users",
        "daytime          13/tcp",
        "daytime          13/udp",
        "daytime          13/sctp",
        "qotd             17/tcp    quote        #Quote of the Day",
        "qotd             17/udp    quote        #Quote of the Day",
        "msp              18/tcp    #Message Send Protocol",
        "msp              18/udp    #Message Send Protocol",
        "chargen          19/tcp    ttytst source   #Character Generator",
        "chargen          19/udp    ttytst source   #Character Generator",
        "chargen          19/sctp   ttytst source   #Character Generator",
        "ftp-data         20/tcp    #File Transfer [Default Data]",
        "ftp-data         20/udp    #File Transfer [Default Data]",
        "ftp-data         20/sctp   #File Transfer [Default Data]",
        "ftp              21/tcp    #File Transfer [Control]",
        "ftp              21/udp    #File Transfer [Control]",
        "ftp              21/sctp   #File Transfer [Control]",
        "ssh              22/tcp    #Secure Shell Login",
        "ssh              22/udp    #Secure Shell Login",
        "ssh              22/sctp   #Secure Shell Login",
        "telnet           23/tcp",
        "telnet           23/udp",
    };
    write_strings("/etc/services", etc_services);
}
void make_etc_ca_cert(std::filesystem::path ca) {
    const std::vector<std::string> etc_ca_cert_pem = {
        "-----BEGIN CERTIFICATE-----",
        "MIIF7zCCA9egAwIBAgIUY/XHB0ilnDxbqvfdw374Rz84cFgwDQYJKoZIhvcNAQEL",
        "BQAwgYYxCzAJBgNVBAYTAlhYMRIwEAYDVQQIDAlTdGF0ZU5hbWUxETAPBgNVBAcM",
        "CENpdHlOYW1lMRQwEgYDVQQKDAtDb21wYW55TmFtZTEbMBkGA1UECwwSQ29tcGFu",
        "eVNlY3Rpb25OYW1lMR0wGwYDVQQDDBRDb21tb25OYW1lT3JIb3N0bmFtZTAeFw0y",
        "NTA0MDYwMjQyNTJaFw0zNTA0MDQwMjQyNTJaMIGGMQswCQYDVQQGEwJYWDESMBAG",
        "A1UECAwJU3RhdGVOYW1lMREwDwYDVQQHDAhDaXR5TmFtZTEUMBIGA1UECgwLQ29t",
        "cGFueU5hbWUxGzAZBgNVBAsMEkNvbXBhbnlTZWN0aW9uTmFtZTEdMBsGA1UEAwwU",
        "Q29tbW9uTmFtZU9ySG9zdG5hbWUwggIiMA0GCSqGSIb3DQEBAQUAA4ICDwAwggIK",
        "AoICAQCmloco3QUWxB4H/iWH0SNZkf4i8tOKpEYxufL8NchkmXUN/J+dNxvh13QE",
        "sm9pQpNB0UJGXjd6mBJ/HkZ6PKybLywEbpq4IQhuIwR87+xYPx9EmPKJg4yX42uV",
        "9vYMFI5kQbfq9bbjjZBIOKllOaawybHZ37dhxxP4xo1XeCS2pvzyuWSH1BqMargO",
        "+Ruclwv3m/eyniyTevYVLE9jTzGILCN9XccejWcVYawSkjDsmrboSB6s3Kq70vj5",
        "pH9vPjZtYsghqUeFtjgh+mkbShQuCfBvgPlSTXESFKghSQMcG6GjvTlO7OTWSfVw",
        "/fhZ5gpFiLju8aUBa45XjJDTvlT68ZQIEN8rLISTGmrmVntGZ2a3C7DId/Hw9Hiy",
        "SSChKYeglJeWNsF0TpRXzyhNByGm2w79iuGlpGb0MSqXBfvVwBk1XbWHIEcPA6x5",
        "FMazDs8t1S2IWNoBykC5uR69V7M+Kh7WnW3YH1RW+8znHy8LDsJ7GF7I9AIMQoiZ",
        "tbeCzsTctS8CmmXNQFnnPEwTdmlAFO50GqB5UVObnpKEegYos0C3NzcR2gafJ01l",
        "zrrx92YoKnn2g6x59UCtFWK+COxWg5dnfZPiQKfdBKIr1rMg5l+0hfo1jdSX89Aj",
        "DoC4Ue6y6wCpnJc1erZAOEtQKNdBCqMF4iTk7Udv1Jqtese6xwIDAQABo1MwUTAd",
        "BgNVHQ4EFgQUJ15Dcmjp4xNIbHv53q4yQq9LJI4wHwYDVR0jBBgwFoAUJ15Dcmjp",
        "4xNIbHv53q4yQq9LJI4wDwYDVR0TAQH/BAUwAwEB/zANBgkqhkiG9w0BAQsFAAOC",
        "AgEALc7EL8W8BYQ0g4TwAL/aMU51Y07B3RTEvFOwzBK2ahGgIaF031+MbmwkuOS/",
        "mkDdaU9zsykXhxCPulYgLIBs3H/QMiqNezoeIs5xqZI70onpbE0+4zE9w0biFLmT",
        "hWYkEiI84RG6tAfZPbRNXmAUDfgyKNp2grZx1kKynQSxQVEFzuJqEBPPrDCLUgXt",
        "JQPUeagqsEaIl8cF9hTXGkIxmwfAaEl+HSIjdnsL88MvRapoQodtl7ma7xN/1nIy",
        "CLYvB7s+s/yT3kcwNjkOO45quYAmoVNEKh6nVkMfiVHn8loTLqgk9c/mINGHI8Gx",
        "2VAnvgi7SbtiC1gyC8XZBdQz+bJDCPAnLw+JH3nkenbGnzufnzCh/WANUG8sJBmH",
        "t2vE8tV69rnxgoSinW91RkojABs4At/Xo+SCdA5MWOZ6zwOW3C0Fpa8NUc5wjjgy",
        "jfNBW1cfhSWdWrfmlxYxj62cA5rdSwvu7Pbprsxm/Gx4ObHUIQIAnoUqOccYzOrf",
        "Uu+METH+wS2YVfQ5YyDTOBM4mZrWj9ROvz5izq8uSmhONmIEf8PVjWz33FztX0HZ",
        "eLKD6m1jZJO4JVY+LaQGDRHZ+5BXGR6nevKpG8/VLOFnWuOZXUHr30HuXzrO/ar0",
        "+1f6+Jd8w1mluTyRexmMYzGB9SpZ08ULdK8FalhnOtg6tXk=",
        "-----END CERTIFICATE-----",
    };
    write_strings(ca / "cert.pem", etc_ca_cert_pem);
}
void make_etc_ca_key(std::filesystem::path ca) {
    const std::vector<std::string> etc_ca_key_pem = {
        "-----BEGIN PRIVATE KEY-----",
        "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",
        "Ma7kL6lcn3F4LocifaFoR7GEdPhLcQ==",
        "-----END PRIVATE KEY-----",
    };
    write_strings(ca / "key.pem", etc_ca_key_pem);
}

std::string get_hosts_name() {
    std::string name;
    if (is_rtems) {
        name = "good";
    } else {
        name = "localhost";
    }
    return name;
}

uint32_t get_hosts_address() {
    uint32_t address;
    if (is_rtems) {
        address = 0x01020304;
    } else {
        address = 0x7f000001;
    }
    return address;
}

void tcp_server_secure(
    cs::net::ip::socket& so, cs::net::ip::secure secure,
    size_t sessions, size_t tx_wait, bool verbose) {
    if (verbose) {
        std::cout << "tcp_server: sessions=" << sessions
                  << " tx-wait=" << tx_wait
                  << " ctx=" << secure
                  << std::endl << std::flush;
    }
    std::string buf;
    buf.resize(2048);
    size_t session = 0;
    while (session++ < sessions) {
        try {
            cs::net::ip::address addr;
            auto client_fd = so.accept(addr);
            if (verbose) {
                std::cout << "tcp_server: client: " << so.label
                          << ": " << addr.get()
                          << ": client-fd=" << client_fd
                          << std::endl << std::flush;
            }
            cs::net::ip::socket
                client("client:" + std::to_string(session),
                       client_fd, secure);
            client.timeout = 5000;
            while (true) {
                auto r = client.read(buf.data(), buf.size());
                if (verbose) {
                    std::cout << "tcp_server: client: " << so.label
                              << ": " << addr.get() << ": read=" << r
                              << std::endl << std::flush;
                }
                if (r < 0) {
                    std::cout << "tcp_server: client: " << so.label
                              << ": " << addr.get() << ": read error:"
                              << ::strerror_clean(errno)
                              << std::endl << std::flush;
                    break;
                }
                if (r == 0) {
                    if (verbose) {
                        std::cout << "tcp_server: client: " << so.label
                                  << ": " << addr.get() << ": close"
                                  << std::endl << std::flush;
                    }
                    client.close();
                    break;
                }
                if (tx_wait != 0) {
                    if (verbose) {
                        std::cout << "tcp_server: tx-wait: " << so.label
                                  << ": period=" << tx_wait
                                  << std::endl << std::flush;
                    }
                    std::this_thread::sleep_for(tx_wait * 1ms);
                }
                client.write(buf.data(), r);
            }
        } catch (std::runtime_error& e) {
            std::cout << "tcp_server: error: " << so.label << ": "
                      << e.what()
                      << std::endl << std::flush;
            break;
        } catch (...) {
            std::cout << "tcp_server: error: unhandled exception: "
                      << so.label
                      << std::endl << std::flush;
            break;
        }
    }
    if (verbose) {
        std::cout << "tcp_server: done: " << so.label
                  << std::endl << std::flush;
    }
}

void tcp_server(
    cs::net::ip::socket& so, size_t sessions, size_t tx_wait, bool verbose) {
    cs::net::ip::secure secure;
    tcp_server_secure(so, secure, sessions, tx_wait, verbose);
}

void udp_server(cs::net::ip::socket& so, bool verbose) {
    if (verbose) {
        std::cout << "udp_server: " << so.label
                  << std::endl << std::flush;
    }
    std::string buf;
    buf.resize(2048);
    while (true) {
        try {
            cs::net::ip::address addr;
            auto r = so.read(addr, buf.data(), buf.size());
            if (verbose) {
                std::cout << "udp_server: client: " << so.label
                          << ": read: from=" << addr.get() << ": read=" << r
                          << std::endl << std::flush;
            }
            if (r < 0) {
                if (verbose) {
                    std::cout << "udp_server: client: " << so.label
                              << ": read error: "
                              << ::strerror_clean(errno)
                              << std::endl << std::flush;
                }
                break;
            }
            if (r == 0) {
                if (verbose) {
                    std::cout << "udp_server: client: " << so.label
                              << ": close"
                              << std::endl << std::flush;
                }
                break;
            }
            std::string statement(buf, 0, r - 1);
            if (statement == "END-SESSION") {
                if (verbose) {
                    std::cout << "udp_server: client: " << so.label
                              << ": end-satement"
                              << std::endl << std::flush;
                }
                break;
            }
            so.write(addr, buf.data(), r);
            if (verbose) {
                std::cout << "udp_server: client: " << so.label
                          << ": write: to=" << addr.get() << ": write=" << r
                          << std::endl << std::flush;
            }
        } catch (std::runtime_error& e) {
            std::cout << "udp_server: error: " << so.label << ": "
                      << e.what()
                      << std::endl << std::flush;
            break;
        } catch (...) {
            std::cout << "udp_server: error: unhandled exception: "
                      << so.label
                      << std::endl << std::flush;
            break;
        }
    }
    if (verbose) {
        std::cout << "udp_server: done: " << so.label
                  << std::endl << std::flush;
    }
}
}
}
}

TEST_SUITE("cs::net::ip") {
    std::filesystem::path ca_base;
    TEST_CASE("/etc files") {
        if (is_rtems) {
            test::net::ip::make_etc_hosts();
            test::net::ip::make_etc_services();
            ca_base = "/etc/ca";
        } else {
            ca_base = "ca";
        }
        std::filesystem::create_directory(ca_base);
        test::net::ip::make_etc_ca_cert(ca_base);
        test::net::ip::make_etc_ca_key(ca_base);
        cs::net::ip::secure_init();
    }
    TEST_CASE("mac") {
        SUBCASE("mac: construct") {
            cs::net::ip::mac m1;
            CHECK(
                (m1[0] == 0 &&
                 m1[1] == 0 &&
                 m1[2] == 0 &&
                 m1[3] == 0 &&
                 m1[4] == 0 &&
                 m1[5] == 0));
            CHECK_THROWS_WITH_AS(
                m1[10], "cs: net: mac: invalid index: 10",
                std::runtime_error);
            m1[0] = 0x11;
            m1[1] = 0x22;
            m1[2] = 0x33;
            m1[3] = 0x44;
            m1[4] = 0x55;
            m1[5] = 0x66;
            cs::net::ip::mac m2(m1);
            CHECK(
                (m2[0] == 0x11 &&
                 m2[1] == 0x22 &&
                 m2[2] == 0x33 &&
                 m2[3] == 0x44 &&
                 m2[4] == 0x55 &&
                 m2[5] == 0x66));
        }
        SUBCASE("mac: set/get") {
            cs::net::ip::mac m1;
            CHECK_NOTHROW(m1.set("11:22:33:44:55:66"));
            CHECK_THROWS_WITH_AS(
                m1.set("11:22:33.44.55.66"),
                "cs: net: mac: invalid delimiter: position: 2",
                std::invalid_argument);
            CHECK_THROWS_WITH_AS(
                m1.set("11:2222:33.44.55.66"),
                "cs: net: mac: invalid value: position: 1",
                std::invalid_argument);
            CHECK_NOTHROW(m1.set("aa:bb:cc:dd:ee:ff"));
            CHECK(
                (m1[0] == 0xaa &&
                 m1[1] == 0xbb &&
                 m1[2] == 0xcc &&
                 m1[3] == 0xdd &&
                 m1[4] == 0xee &&
                 m1[5] == 0xff));
            m1[3] = 0x00;
            CHECK(m1.get() == "aa:bb:cc:00:ee:ff");
            uint32_t o;
            CHECK_NOTHROW(o = m1.get<uint32_t>(2));
        }
        SUBCASE("mac: operators") {
            cs::net::ip::mac m1;
            cs::net::ip::mac m2("aa:bb:cc:dd:ee:ff");
            CHECK(m1 != m2);
            CHECK_NOTHROW(m1 = m2);
            CHECK(m1 == m2);
            m1 = "11:22:33:44:55:66";
            CHECK(m1 == "11:22:33:44:55:66");
            CHECK(m1 != "01:22:33:44:55:66");
        }
    }
    TEST_CASE("address") {
        SUBCASE("address: construct") {
            std::string name(test::net::ip::get_hosts_name());
            uint32_t address(test::net::ip::get_hosts_address());
            cs::net::ip::address a1;
            CHECK(a1.valid == false);
            cs::net::ip::address a2(0x00010203, 0x1234);
            CHECK(a2.valid == true);
            CHECK(a2.get_addr() == 0x00010203);
            CHECK(a2.get_port() == 0x1234);
            a2.reset();
            CHECK(a2.valid == false);
            CHECK_THROWS_WITH_AS(
                    a2.get_addr(), "cs: net: address: not valid",
                    std::runtime_error);
            CHECK_THROWS_WITH_AS(
                    a2.get_port(), "cs: net: address: not valid",
                    std::runtime_error);
            cs::net::ip::address a3(":");
            CHECK(a3.valid == false);
            cs::net::ip::address a4("1.2.3.4");
            CHECK(a4.valid == true);
            CHECK(a4.get_addr() == 0x01020304);
            CHECK_THROWS_WITH_AS(
                    a4.get_port(), "cs: net: address: port not set",
                    std::runtime_error);
            cs::net::ip::address a5(":1234");
            CHECK(a5.valid == true);
            CHECK(a5.get_port() == 1234);
            cs::net::ip::address a6("1.2.3.4:1234");
            CHECK(a6.valid == true);
            CHECK(a6.get_addr() == 0x01020304);
            CHECK(a6.get_port() == 1234);
            cs::net::ip::address a7(name);
            CHECK(a7.valid == true);
            CHECK(a7.get_addr() == address);
            CHECK_THROWS_WITH_AS(
                    a7.get_port(), "cs: net: address: port not set",
                    std::runtime_error);
            cs::net::ip::address a8(name + ":ssh");
            CHECK(a8.valid == true);
            CHECK(a8.get_addr() == address);
            CHECK(a8.get_port() == 22);
#if __linux__
            constexpr const char* emsg =
                "cs: net: address: badxbad: Name or service not known";
#elif CS_NET_WINDOWS
            constexpr const char* emsg =
                "cs: net: address: badxbad: No such host is known. ";
#else
            constexpr const char* emsg =
                "cs: net: address: badxbad: Name does not resolve";
#endif
            CHECK_THROWS_WITH_AS(
                cs::net::ip::address a9("badxbad"), emsg, std::invalid_argument);
            cs::net::ip::address a10(a8);
            CHECK(a10.valid == true);
            CHECK(a10.get_addr() == address);
            CHECK(a10.get_port() == 22);
        }
        SUBCASE("address: set/get") {
            std::string name(test::net::ip::get_hosts_name());
            uint32_t address(test::net::ip::get_hosts_address());
            cs::net::ip::address a1;
            a1.set(name + ":ssh");
            CHECK(a1.valid == true);
            CHECK(a1.get_addr() == address);
            CHECK(a1.get_port() == 22);
            a1.reset();
            a1.set_addr("1.2.3.4");
            CHECK(a1.valid == true);
            CHECK(a1.get_addr() == 0x01020304);
            CHECK_THROWS_WITH_AS(
                    a1.get_port(), "cs: net: address: port not set",
                    std::runtime_error);
            a1.reset();
            a1.set_port("1234");
            CHECK(a1.valid == true);
            CHECK(a1.get_port() == 1234);
            cs::net::ip::address a2 = a1;
            CHECK(a2 == a1);
            CHECK(a2.valid == true);
            cs::net::ip::address a3;
            a3 = a1;
            CHECK(a3 == a1);
            CHECK(a3.valid == true);
            auto ar = [al = a1]() {
              return al;
            };
            cs::net::ip::address a4;
            a4 = ar();
            CHECK(a4 == a1);
            CHECK(a4.valid == true);
        }
        SUBCASE("address: net set/get") {
            cs::net::ip::address a1;
            a1.set_net_addr(0x01020304);
            CHECK(a1.get_addr() == 0x04030201);
            CHECK(a1.get_net_addr() == 0x01020304);
            CHECK_THROWS_WITH_AS(
                    a1.get_port(), "cs: net: address: port not set",
                    std::runtime_error);
            a1.set_net_port(0x1234);
            CHECK(a1.get_port() == 0x3412);
            CHECK(a1.get_net_port() == 0x1234);
        }
        SUBCASE("address: assignment") {
            std::string name(test::net::ip::get_hosts_name());
            uint32_t address(test::net::ip::get_hosts_address());
            cs::net::ip::address a1;
            a1 = 0x01020304;
            CHECK(a1.get_addr() == 0x01020304);
            CHECK(a1.get_net_addr() == 0x04030201);
            CHECK_THROWS_WITH_AS(
                    a1.get_port(), "cs: net: address: port not set",
                    std::runtime_error);
            a1.set_port(0x1234);
            cs::net::ip::address a2;
            a2 = a1;
            CHECK(a2.get_addr() == 0x01020304);
            CHECK(a2.get_net_addr() == 0x04030201);
            CHECK(a2.get_port() == 0x1234);
            a2 = name + ":ssh";
            CHECK(a2.valid == true);
            CHECK(a2.get_addr() == address);
            CHECK(a2.get_port() == 22);
            a2 = "localhost:telnet";
            CHECK(a2.valid == true);
            CHECK(a2.get_addr() == 0x7f000001);
            CHECK(a2.get_port() == 23);
            a2 = std::string("5.6.7.8:1122");
            CHECK(a2.valid == true);
            CHECK(a2.get_addr() == 0x05060708);
            CHECK(a2.get_port() == 1122);
            a2.reset();
            struct sockaddr_in saddr = {};
            saddr.sin_addr.s_addr = 0x98765432;
            saddr.sin_port = 0x9182;
            a2 = saddr;
            CHECK(a2.valid == true);
            CHECK(a2.get_addr() == 0x32547698);
            CHECK(a2.get_port() == 0x8291);
            a2.reset();
            struct in_addr iaddr = {};
            iaddr.s_addr = 0x55667788;
            a2 = iaddr;
            CHECK(a2.valid == true);
            CHECK(a2.get_addr() == 0x88776655);
            CHECK_THROWS_WITH_AS(
                    a2.get_port(), "cs: net: address: port not set",
                    std::runtime_error);
        }
        SUBCASE("address: type operators") {
            std::string name(test::net::ip::get_hosts_name());
            uint32_t address(test::net::ip::get_hosts_address());
            cs::net::ip::address a1(name + ":telnet");
            CHECK(a1.valid == true);
            CHECK(a1.get_addr() == address);
            CHECK(a1.get_port() == 23);
            uint32_t addr = a1;
            CHECK(addr == address);
            uint16_t port = a1;
            CHECK(port == 23);
            struct sockaddr_in saddr = a1;
            CHECK(saddr.sin_addr.s_addr == htonl(address));
            CHECK(saddr.sin_port == 0x1700);
            struct in_addr iaddr = a1;
            CHECK(iaddr.s_addr == htonl(address));
        }
        SUBCASE("address: comparison operators") {
            std::string name(test::net::ip::get_hosts_name());
            uint32_t address(test::net::ip::get_hosts_address());
            cs::net::ip::address a1(name + ":echo");
            CHECK(a1.valid == true);
            CHECK(a1.get_addr() == address);
            CHECK(a1.get_port() == 7);
            cs::net::ip::address a2(name + ":echo");
            CHECK(a2.valid == true);
            CHECK(a2.get_addr() == address);
            CHECK(a2.get_port() == 7);
            CHECK(a1 == a2);
            CHECK((a1 != a2) == false);
            CHECK(a1 == address);
            CHECK((a1 != address) == false);
            CHECK(a1 == uint16_t(7));
            CHECK((a1 != uint16_t(7)) == false);
            cs::net::ip::address a3;
            CHECK(a2 != a3);
        }
        SUBCASE("address: string") {
            cs::net::ip::address a1("localhost:echo");
            CHECK(a1.get() == "127.0.0.1:7");
        }
    }
    TEST_CASE("secure") {
        SUBCASE("secure: construct") {
            cs::net::ip::secure secure = cs::net::ip::make_secure();
            CHECK(secure->is_closed() == true);
            CHECK(secure->is_open() == false);
            CHECK_THROWS_WITH_AS(
                secure->check(), "cs: net: secure: not open",
                std::runtime_error);
        }
        SUBCASE("secure: open/close") {
            cs::net::ip::secure secure = cs::net::ip::make_secure();
            CHECK_THROWS_WITH_AS(
                secure->close(), "cs: net: secure: not open",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                secure->open("XX"),
                "cs: net: secure: invalid protocol: XX",
                std::invalid_argument);
            CHECK_THROWS_WITH_AS(
                secure->close(), "cs: net: secure: not open",
                std::runtime_error);
            CHECK_NOTHROW(secure->open("TLS"));
            CHECK(secure->is_closed() == false);
            CHECK(secure->is_open() == true);
            CHECK_THROWS_WITH_AS(
                secure->open("TLS"), "cs: net: secure: already open",
                std::runtime_error);
            CHECK_NOTHROW(secure->close());
            CHECK(secure->is_closed() == true);
            CHECK(secure->is_open() == false);
            CHECK_NOTHROW(secure->open("SSL"));
            CHECK_NOTHROW(secure->close());
            CHECK_NOTHROW(secure->open("DTLS"));
            CHECK_NOTHROW(secure->close());
        }
        SUBCASE("secure: use cert") {
#if defined(__rtems__) && __RTEMS_MAJOR__ >= 7
            constexpr const char* const error_str =
                "cs: net: secure: error loading cert: " \
                "error:80000002:system library::reason(2)";
#elif CS_NET_WINDOWS
            constexpr const char* const error_str =
                "cs: net: secure: error loading cert: " \
                "error:80000003:system library::No such process";
#else
            constexpr const char* const error_str =
                "cs: net: secure: error loading cert: " \
                "error:80000002:system library::No such file or directory";
#endif
            cs::net::ip::secure secure = cs::net::ip::make_secure();
            CHECK_NOTHROW(secure->open("TLS"));
            CHECK_THROWS_WITH_AS(
                secure->use_cert("/invalid/path", "XX"),
                "cs: net: secure: invalid file type: XX",
                std::invalid_argument);
            CHECK_THROWS_WITH_AS(
                secure->use_cert("/invalid/path", "PEM"),
                error_str,
                std::runtime_error);
            CHECK_NOTHROW(secure->use_cert(ca_base/"cert.pem", "PEM"));
        }
        SUBCASE("secure: use private key") {
#if defined(__rtems__) && __RTEMS_MAJOR__ >= 7
            constexpr const char* const error_str =
                "cs: net: secure: error loading private key: " \
                "error:80000002:system library::reason(2)";
#elif CS_NET_WINDOWS
            constexpr const char* const error_str =
                "cs: net: secure: error loading private key: " \
                "error:80000003:system library::No such process";
#else
            constexpr const char* const error_str =
                "cs: net: secure: error loading private key: " \
                "error:80000002:system library::No such file or directory";
#endif
            cs::net::ip::secure secure = cs::net::ip::make_secure();
            CHECK_NOTHROW(secure->open("TLS"));
            CHECK_THROWS_WITH_AS(
                secure->use_private_key("/invalid/path", "XX"),
                "cs: net: secure: invalid file type: XX",
                std::invalid_argument);
            CHECK_THROWS_WITH_AS(
                secure->use_private_key("/invalid/path", "PEM"),
                error_str,
                std::runtime_error);
            CHECK_NOTHROW(secure->use_private_key(ca_base/"key.pem", "PEM"));
        }
    }
    TEST_CASE("socket") {
        SUBCASE("socket: construct closed checks") {
            CHECK_NOTHROW(cs::net::ip::socket so("tst"));
            cs::net::ip::socket so("tst");
            CHECK(so.is_open() == false);
            CHECK(so.is_closed() == true);
            CHECK(so.has_secure_context() == false);
            CHECK(so.is_secure() == false);
            CHECK(so.fd() == -1);
            CHECK_NOTHROW(so.close());
            CHECK_NOTHROW(so.detach());
            char buf[32];
            const size_t buf_len = sizeof(buf);
            CHECK(so.read(buf, buf_len) == -1);
            CHECK(so.write(buf, buf_len) == -1);
            cs::net::ip::address a("localhost:echo");
            CHECK(so.accept(a) == -1);
            CHECK_THROWS_WITH_AS(
                so.connect(a),
                "cs: net: socket: connect: is closed",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                so.bind(a),
                "cs: net: socket: bind: is closed",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                so.listen(10),
                "cs: net: socket: listen: is closed",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                so.set_option(cs::net::ip::so_debug, true),
                "cs: net: socket: set-option: bool: is closed",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                so.set_option(cs::net::ip::so_sndbuf, 0),
                "cs: net: socket: set-option: int: is closed",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                so.set_linger(false, 0),
                "cs: net: socket: set-linger: is closed",
                std::runtime_error);
            bool b;
            CHECK_THROWS_WITH_AS(
                so.get_option(cs::net::ip::so_debug, b),
                "cs: net: socket: get-option: bool: is closed",
                std::runtime_error);
            int i;
            CHECK_THROWS_WITH_AS(
                so.get_option(cs::net::ip::so_sndbuf, i),
                "cs: net: socket: get-option: int: is closed",
                std::runtime_error);
            CHECK_THROWS_WITH_AS(
                so.get_linger(b, i),
                "cs: net: socket: get-linger: is closed",
                std::runtime_error);
        }
        SUBCASE("socket: open") {
            /* raw needs root so lets leave it out */
            cs::net::ip::socket so("tst");
            CHECK_NOTHROW(so.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK(so.is_open() == true);
            CHECK(so.is_closed() == false);
            CHECK(so.has_secure_context() == false);
            CHECK(so.is_secure() == false);
            CHECK(so.fd() >= 0);
            CHECK_NOTHROW(so.close());
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(so.open(cs::net::ip::local, cs::net::ip::udp));
            CHECK_NOTHROW(so.close());
#endif /* CS_NET_WINDOWS */
            CHECK_NOTHROW(so.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(so.close());
            CHECK_NOTHROW(so.open(cs::net::ip::inet, cs::net::ip::udp));
            CHECK_NOTHROW(so.close());
            CHECK_NOTHROW(so.open(cs::net::ip::inet6, cs::net::ip::tcp));
            CHECK_NOTHROW(so.close());
            CHECK_NOTHROW(so.open(cs::net::ip::inet6, cs::net::ip::udp));
            CHECK_NOTHROW(so.close());
            CHECK_THROWS_WITH_AS(
                so.open(cs::net::ip::connections(111), cs::net::ip::udp),
                "cs: net: socket: open: invalid connection",
                std::invalid_argument);
            CHECK_THROWS_WITH_AS(
                so.open(cs::net::ip::inet, cs::net::ip::types(222)),
                "cs: net: socket: open: invalid type",
                std::invalid_argument);
        }
        SUBCASE("socket: attach") {
            cs::net::ip::socket so("tst");
            CHECK_THROWS_WITH_AS(
                cs::net::ip::socket sa("tst", so.fd()),
                "cs: net: waiter: fd not open",
                std::runtime_error);
            CHECK_NOTHROW(so.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(cs::net::ip::socket sa("tst", so.fd()));
            CHECK_NOTHROW(so.detach());
            CHECK_NOTHROW(so.open(cs::net::ip::inet, cs::net::ip::tcp));
            cs::net::ip::socket sa("tst", so.fd());
            CHECK_NOTHROW(so.detach());
            CHECK_NOTHROW(sa.close());
        }
        SUBCASE("socket: wake") {
            cs::net::ip::address a("localhost:9989");
            cs::net::ip::socket s("tst:wake-on-close");
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::udp));
            s.timeout = 3000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(a));
            std::thread st(test::net::ip::udp_server, std::ref(s), false);
            std::this_thread::sleep_for(10ms);
            CHECK_NOTHROW(s.wake());
            st.join();
            CHECK_NOTHROW(s.close());
        }
        SUBCASE("socket: tcp connect/bind/listen/accept") {
            cs::net::ip::address sa("localhost:8898");
            cs::net::ip::socket s("tcp:server");
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::tcp));
            s.timeout = 10000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(sa));
            CHECK_NOTHROW(s.listen(1));
            std::thread
                st(test::net::ip::tcp_server, std::ref(s), 1, 0, false);
            cs::net::ip::socket c("tcp:client");
            c.timeout = 5000;
            CHECK_NOTHROW(c.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(c.connect(sa));
            CHECK(c.remote_addr == sa);
            CHECK_NOTHROW(c.shutdown());
            CHECK_NOTHROW(c.close());
            st.join();
            CHECK_NOTHROW(s.close());
        }
        SUBCASE("socket: tcp read/write") {
            cs::net::ip::address sa("localhost:8898");
            cs::net::ip::socket s("tcp:server");
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::tcp));
            s.timeout = 10000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(sa));
            CHECK_NOTHROW(s.listen(1));
            std::thread
                st(test::net::ip::tcp_server, std::ref(s), 1, 0, false);
            cs::net::ip::socket c("tcp:client");
            c.timeout = 5000;
            CHECK_NOTHROW(c.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(c.connect(sa));
            std::string o = "send some data";
            CHECK_NOTHROW(c.write(o.data(), o.size() + 1));
            std::string i;
            i.resize(2048);
            CHECK(
                c.read(i.data(), i.size()) ==
                static_cast<ssize_t>(o.size() + 1));
            i.resize(o.size());
            CHECK(o == i);
            CHECK_NOTHROW(c.shutdown());
            CHECK_NOTHROW(c.close());
            st.join();
            CHECK_NOTHROW(s.close());
        }
        SUBCASE("socket: tcp read/write timeout") {
            cs::net::ip::address sa("localhost:8898");
            cs::net::ip::socket s("tcp:server");
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::tcp));
            s.timeout = 5000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(sa));
            CHECK_NOTHROW(s.listen(1));
            std::thread st(
                test::net::ip::tcp_server, std::ref(s), 1, 50, false);
            cs::net::ip::socket c("tcp:client");
            c.timeout = 5000;
            CHECK_NOTHROW(c.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(c.connect(sa));
            /* wait for the server thread to get settled before timing */
            std::this_thread::sleep_for(50ms);
            std::string i;
            i.resize(2048);
            cs::net::ip::timestamp tmo = 100;
            auto from = std::chrono::system_clock::now();
            CHECK(c.read(i.data(), i.size(), tmo) == - 1);
            /* there can be edges cases of tmo being 1 on SMP */
            CHECK(tmo < 5);
            auto to = std::chrono::system_clock::now();
            auto period = (to - from) / 1ms;
            /* there is some slop here and tracing effects the time */
            CHECK(period > 50);
            CHECK(period < 150);
            CHECK(errno == ETIMEDOUT);
            tmo = 100;
            std::string o = "send some data";
            CHECK_NOTHROW(c.write(o.data(), o.size() + 1));
            CHECK(
                c.read(i.data(), i.size(), tmo) ==
                static_cast<ssize_t>(o.size() + 1));
            i.resize(o.size());
            CHECK(o == i);
            CHECK(tmo > 10);
            CHECK(tmo < 80);
            CHECK(c.read(i.data(), i.size(), tmo) == - 1);
            CHECK(tmo < 5);
            CHECK(errno == ETIMEDOUT);
            CHECK_NOTHROW(c.shutdown());
            CHECK_NOTHROW(c.close());
            st.join();
            CHECK_NOTHROW(s.close());
        }
        SUBCASE("socket: udp read/write") {
            cs::net::ip::address sa("localhost:9989");
            cs::net::ip::address da("localhost:9988");
            cs::net::ip::socket ud("udp:dst");
            CHECK_NOTHROW(ud.open(cs::net::ip::inet, cs::net::ip::udp));
            ud.timeout = 5000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(ud.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(ud.bind(da));
            cs::net::ip::socket us("udp:src");
            CHECK_NOTHROW(us.open(cs::net::ip::inet, cs::net::ip::udp));
            us.timeout = 5000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(us.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(us.bind(sa));
            std::thread udt(test::net::ip::udp_server, std::ref(ud), false);
            std::string o = "send some data";
            CHECK_NOTHROW(us.write(da, o.data(), o.size() + 1));
            std::string i;
            i.resize(2048);
            CHECK(
                us.read(sa, i.data(), i.size()) ==
                static_cast<ssize_t>(o.size() + 1));
            o = "END-SESSION";
            CHECK_NOTHROW(us.write(da, o.data(), o.size() + 1));
            CHECK_NOTHROW(us.close());
            udt.join();
            CHECK_NOTHROW(ud.close());
        }
    }
    TEST_CASE("secure socket") {
        SUBCASE("secure socket: open/close") {
            cs::net::ip::secure secure = cs::net::ip::make_secure();
            CHECK_NOTHROW(secure->open("TLS"));
            cs::net::ip::address sa("localhost:8898");
            cs::net::ip::socket s("tcp:server", secure);
            CHECK_THROWS_WITH_AS(
                s.open(cs::net::ip::inet, cs::net::ip::udp),
                "cs: net: socket: open: secured socket is type udp",
                std::runtime_error);
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(s.close());
            CHECK_NOTHROW(secure->close());
        }
        SUBCASE("secure socket: cert/key") {
            cs::net::ip::secure ss = cs::net::ip::make_secure();;
            CHECK_NOTHROW(ss->open("TLS"));
            CHECK_NOTHROW(ss->use_cert(ca_base/"cert.pem", "PEM"));
            CHECK_NOTHROW(ss->use_private_key(ca_base/"key.pem", "PEM"));
            cs::net::ip::address sa("localhost:8898");
            cs::net::ip::socket s("tls:server");
            s.trace = true;
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::tcp));
            s.timeout = 10000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(sa));
            CHECK_NOTHROW(s.listen(1));
            std::thread sst(
                test::net::ip::tcp_server_secure, std::ref(s), ss, 1, 0, false);
            cs::net::ip::secure sc = cs::net::ip::make_secure();
            CHECK_NOTHROW(sc->open(ss->protocol));
            cs::net::ip::socket c("tls:client", sc);
            c.trace = true;
            c.timeout = 5000;
            CHECK_NOTHROW(c.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(c.connect(sa));
            std::string o = "send some data";
            CHECK_NOTHROW(c.write(o.data(), o.size() + 1));
            std::string i;
            i.resize(2048);
            CHECK(
                c.read(i.data(), i.size()) ==
                static_cast<ssize_t>(o.size() + 1));
            i.resize(o.size());
            CHECK(o == i);
            CHECK_NOTHROW(c.shutdown());
            CHECK_NOTHROW(c.close());
            CHECK_NOTHROW(sc->close());
            sst.join();
            CHECK_NOTHROW(s.close());
            CHECK_NOTHROW(ss->close());
        }
    }
    TEST_CASE("interface") {
        SUBCASE("get ip") {
            cs::net::ip::address ip = cs::net::ip::get_iface_address(loopback_iface);
            CHECK(ip == "127.0.0.1");
        }
        SUBCASE("get mac") {
            cs::net::ip::mac mac = cs::net::ip::get_iface_mac(loopback_iface);
            CHECK(mac == "00:00:00:00:00:00");
        }
    }
}
