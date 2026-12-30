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

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include <doctest/doctest.h>

#include <cs/net-connect.hpp>
#include <cs/net-pool.hpp>

#if defined(__rtems__)
static constexpr bool is_rtems = true;
#else /* __rtems__ */
static constexpr bool is_rtems = false;
#endif /* __rtems__ */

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
namespace pool {
using strings = std::vector<std::string>;
static constexpr size_t buffer_size = 1024;
using buffer = cs::net::pool::buffer<buffer_size>;
using handle = cs::net::pool::buffer_handle<buffer_size>;
using queue = cs::net::pool::buffer_queue<buffer_size>;
using pool = cs::net::pool::buffer_pool<buffer_size>;
using pool_receiver = cs::net::pool::receiver<buffer_size>;
using pool_transmitter = cs::net::pool::transmitter<buffer_size>;
using address = cs::net::connect::address;
using buf_data = cs::net::connect::buf_data<buffer_size>;
using header = cs::net::connect::header;
using header_fifo = cs::net::connect::header_fifo;
using conn_rx_framer = cs::net::connect::rx_framer<buffer_size>;
using conn_tx_framer = cs::net::connect::tx_framer<buffer_size>;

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

void tcp_server(cs::net::ip::socket& so, bool verbose) {
    if (verbose) {
        std::cout << "tcp_server: " << so.label
                  << std::endl << std::flush;
    }
    size_t bytes = 0;
    std::string buf;
    buf.resize(16 * 1024);
    try {
        cs::net::ip::address addr;
        auto client_fd = so.accept(addr);
        if (verbose) {
            std::cout << "tcp_server: client: " << so.label
                      << ": " << addr.get()
                      << std::endl << std::flush;
        }
        cs::net::ip::socket client("tcp_server:client", client_fd);
        client.timeout = 5000;
        while (true) {
            auto r = client.read(buf.data(), buf.size());
            if (verbose) {
                std::cout << "tcp_server: client: " << so.label
                          << ": " << addr.get() << ": read=" << r
                          << " total=" << bytes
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
            bytes += r;
            client.write(buf.data(), r);
        }
    } catch (std::runtime_error& e) {
        std::cout << "tcp_server: error: " << so.label << ": "
                  << e.what()
                  << std::endl << std::flush;
    } catch (...) {
        std::cout << "tcp_server: error: unhandled exception: "
                  << so.label
                  << std::endl << std::flush;
    }
    if (verbose) {
        std::cout << "tcp_server: done: " << so.label
                  << std::endl << std::flush;
    }
}

void udp_server(cs::net::ip::socket& so, bool verbose) {
    if (verbose) {
        std::cout << "udp_server: " << so.label
                  << std::endl << std::flush;
    }
    std::string buf;
    buf.resize(16 * 1024);
    size_t bytes_rx = 0;
    while (true) {
        try {
            cs::net::ip::address addr;
            auto r = so.read(addr, buf.data(), buf.size());
            if (r > 0) {
                bytes_rx += r;
            }
            if (verbose) {
                std::cout << "udp_server: client: " << so.label
                          << ": read: from=" << addr.get() << ": read=" << r
                          <<  " bytes-rx=" << bytes_rx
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

template<typename T>
void worker(T& wk, bool verbose) {
    if (verbose) {
        std::cout << "worker: " << wk.label
                  << std::endl << std::flush;
    }
    try {
        std::atomic_size_t out_stat;
        wk.worker(out_stat);
    } catch (std::runtime_error& e) {
        std::cout << "worker: error: " << wk.label << ": "
                  << e.what()
                  << std::endl << std::flush;
    } catch (std::invalid_argument& e) {
        std::cout << "worker: error: " << wk.label << ": "
                  << e.what()
                  << std::endl << std::flush;
    } catch (...) {
        std::cout << "worker: error: unhandled exception: "
                  << wk.label
                  << std::endl << std::flush;
    }
    if (verbose) {
        std::cout << "worker: done: " << wk.label
                  << std::endl << std::flush;
    }
    if (verbose) {
        std::cout << "worker: " << wk.label << ": finished"
                  << std::endl << std::flush;
    }
}

template<typename T>
void rx_worker(T& wk, bool verbose) {
    if (verbose) {
        std::cout << "worker: " << wk.rx.label
                  << std::endl << std::flush;
    }
    try {
        wk.rx.worker();
    } catch (std::runtime_error& e) {
        std::cout << "worker: error: " << wk.rx.label << ": "
                  << e.what()
                  << std::endl << std::flush;
    } catch (std::invalid_argument& e) {
        std::cout << "worker: error: " << wk.rx.label << ": "
                  << e.what()
                  << std::endl << std::flush;
    } catch (...) {
        std::cout << "worker: error: unhandled exception: "
                  << wk.rx.label
                  << std::endl << std::flush;
    }
    if (verbose) {
        std::cout << "worker: done: " << wk.rx.label
                  << std::endl << std::flush;
    }
    if (verbose) {
        std::cout << "worker: " << wk.rx.label << ": finished"
                  << std::endl << std::flush;
    }
}

static ssize_t socket_reader(
    cs::net::ip::socket& socket, cs::net::ip::address& from,
    void* buf, const size_t len, cs::net::ip::timestamp& timeout) {
    if (socket.type == cs::net::ip::tcp) {
        from = socket.remote_addr;
        return socket.read(buf, len, timeout);
    } else {
        return socket.read(from, buf, len, timeout);
    }
}

struct receiver : public pool_receiver {
    cs::net::ip::socket& socket;
    receiver(cs::net::ip::socket& socket, buf_pool& pool, buf_queue& outputq);
};

receiver::receiver(
    cs::net::ip::socket& socket_, buf_pool& pool_, buf_queue& outputq_)
    : cs::net::pool::receiver<buffer_size>(pool_, outputq_), socket(socket_) {
    auto so_reader =
        [&socket = socket](
            cs::net::ip::address& from, void* buf, const size_t len,
            cs::net::ip::timestamp& timeout) {
            return socket_reader(socket, from, buf, len, timeout);
        };
    attach(so_reader);
}

struct transmitter : public pool_transmitter {
    cs::net::ip::socket& socket;
    transmitter(cs::net::ip::socket& socket, buf_queue& inputq);
};

transmitter::transmitter(cs::net::ip::socket& socket_, buf_queue& inputq_)
    : cs::net::pool::transmitter<buffer_size>(inputq_), socket(socket_) {
    auto socket_writer =
        [&socket = socket](
            cs::net::ip::address& to, const void* buf, const size_t len,
            cs::net::ip::timestamp& timeout) {
            if (socket.type == cs::net::ip::tcp) {
                return socket.write(buf, len, timeout);
            } else {
                return socket.write(to, buf, len, timeout);
            }
        };
    attach(socket_writer);
}

struct rx_framer : public conn_rx_framer {
    cs::net::ip::socket& socket;
    rx_framer(
        cs::net::ip::socket& socket, const address& addr, pool& pool);
};

rx_framer::rx_framer(
    cs::net::ip::socket& socket_, const address& addr_, pool& pool_)
    : cs::net::connect::rx_framer<buffer_size>(pool_, addr_), socket(socket_) {
    auto so_reader =
        [&socket = socket](
            cs::net::ip::address& from, void* buf, const size_t len,
            cs::net::ip::timestamp& timeout) {
            return socket_reader(socket, from, buf, len, timeout);
        };
    rx.attach(so_reader);
}

using filter_handler = receiver::filter_handler;

struct framed_payload {
    using data_type = uint8_t;
    using buffer_type = std::vector<data_type>;

    buffer_type buffer;
    bool valid_crc;

    framed_payload();

    void clear();

    void make(
        const std::string& data, size_t buf_size = 0, size_t padding = 0);
    void make(size_t size, size_t buf_size = 0, size_t padding = 0);
    void make(
        const void* data, size_t size,
        size_t buf_size = 0, size_t padding = 0);
};

framed_payload::framed_payload() : valid_crc(true) {
}

void framed_payload::clear() {
    buffer.clear();
}

void framed_payload::make(
    const std::string& data, size_t buf_size, size_t padding) {
    make(data.c_str(), data.size(), buf_size, padding);
}

void framed_payload::make(size_t size, size_t buf_size, size_t padding) {
    buffer_type data(size);
    for (size_t i = 0; i < size; ++i) {
        data[i] = ' ' + (i % (126 - 32));
    }
    make(data.data(), size, buf_size, padding);
}

void framed_payload::make(
    const void* data, size_t size, size_t buf_size, size_t padding) {
    clear();
    if ((padding + header::size + size) > buf_size) {
        size = buf_size - (padding + header::size);
    }
    buffer.resize(buf_size);
    if (padding > 0) {
        for (size_t i = 0; i < padding; ++i) {
            buffer[i] = i & 0xff;
        }
    }
    header hdr;
    hdr.set_length(size);
    if (valid_crc) {
        hdr.set_crc();
    }
    cs::net::connect::copy_header(hdr, &buffer[padding]);
    std::memcpy(&buffer[header::size + padding], data, size);
    const size_t end = padding + header::size + size;
    if (end < buf_size) {
        const size_t remainder = buf_size - end;
        for (size_t i = 0; i < remainder; ++i) {
            buffer[end + i] = i & 0xff;
        }
    }
}

void dump(const handle& buf) {
    std::cout << "buf: " << buf
              << " from=" << buf->from
              << " to=" << buf->to
              << " level=" << buf->level
              << std::endl
              << "--" << std::endl;
    for (size_t i = 0; i < buf->level; ++i) {
        std::cout << buf->data[i];
    }
    std::cout << std::endl << std::flush;
}
}
}
}

TEST_SUITE("cs::net::pool") {
    TEST_CASE("/etc files") {
        if (is_rtems) {
            test::net::pool::make_etc_hosts();
            test::net::pool::make_etc_services();
        }
    }
    TEST_CASE("header-fifo") {
        test::net::pool::header_fifo fifo;
        fifo.data.word[test::net::pool::header::crc_word] = 0x2086b52b;
        fifo.data.word[test::net::pool::header::data_word] = 0x00010000;
        CHECK(fifo.data.crc() == fifo.data.get_crc());
        for (size_t b = 0; b < test::net::pool::header::size; ++b) {
            fifo.insert(static_cast<uint8_t>(b));
        }
        CHECK(fifo.data.crc() != fifo.data.get_crc());
        /* Note. bytewise data on the line is network byte order */
        const uint8_t d[test::net::pool::header::size] = {
            0x00, 0x01, 0x00, 0x00, 0x20, 0x86, 0xb5, 0x2b
        };
        for (size_t b = 0; b < test::net::pool::header::size; ++b) {
            fifo.insert(d[b]);
        }
        CHECK(fifo.data.crc() == fifo.data.get_crc());
        CHECK(
            fifo.data.word[test::net::pool::header::data_word] == 0x00010000);
        CHECK(
            fifo.data.word[test::net::pool::header::crc_word] == 0x2086b52b);
    }
    TEST_CASE("buffer") {
        test::net::pool::buffer b1;
        CHECK(b1.from.valid == false);
        CHECK(b1.to.valid == false);
        CHECK(b1.level == 0);
        CHECK(b1.data.size() == test::net::pool::buffer_size);
        CHECK(b1.empty() == true);
        CHECK(b1.remaining() == test::net::pool::buffer_size);
        b1.level = test::net::pool::buffer_size - 100;
        CHECK(b1.empty() == false);
        CHECK(b1.remaining() == 100);
        b1.level = test::net::pool::buffer_size + 100;
        CHECK(b1.empty() == false);
        CHECK(b1.remaining() == 0);
        CHECK_NOTHROW(b1.reset());
        std::string n = "0123456789";
        std::string l = "abcdefghijklmnopqrstuvwxyz";
        std::memcpy(b1.level_at(), n.data(), n.size());
        b1.level += n.size();
        std::memcpy(b1.level_at(), l.data(), l.size());
        b1.level += l.size();
        CHECK_THROWS_WITH_AS(
            b1.compact(test::net::pool::buffer_size, 0),
            "cs: net: pool: buffer: invalid offset: 1024",
            std::invalid_argument);
        CHECK_THROWS_WITH_AS(
            b1.compact(0, test::net::pool::buffer_size + 1),
            "cs: net: pool: buffer: compact: invalid value: length=1025",
            std::invalid_argument);
        CHECK_THROWS_WITH_AS(
            b1.compact(1, test::net::pool::buffer_size),
            "cs: net: pool: buffer: compact: invalid value: from=1 length=1024",
            std::invalid_argument);
        CHECK_NOTHROW(b1.compact(n.size(), l.size()));
        CHECK(b1.level == l.size());
        CHECK(std::memcmp(b1.at(0), l.data(), l.size()) == 0);
        CHECK_NOTHROW(b1.reset());
        std::memcpy(b1.level_at(), n.data(), n.size());
        b1.level += n.size();
        test::net::pool::buffer b2;
        std::memcpy(b2.level_at(), l.data(), l.size());
        b2.level += l.size();
        CHECK_THROWS_WITH_AS(
            b1.copy_data(b2, test::net::pool::buffer_size, 0),
            "cs: net: pool: buffer: invalid offset: 1024",
            std::invalid_argument);
        CHECK_THROWS_WITH_AS(
            b1.copy_data(b2, 1, test::net::pool::buffer_size),
            "cs: net: pool: buffer: copy-data: invalid value: offset=1 length=1024",
            std::invalid_argument);
        CHECK_NOTHROW(b1.copy_data(b2, 0, l.size()));
        CHECK(b1.level == l.size());
        CHECK(std::memcmp(b1.at(0), l.data(), l.size()) == 0);
    }
    TEST_CASE("receiver") {
        SUBCASE("tcp") {
            cs::net::ip::address sa("localhost:8898");
            cs::net::ip::socket s("tcp:server");
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::tcp));
            s.timeout = 5000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(sa));
            CHECK_NOTHROW(s.listen(1));
            std::thread st(test::net::pool::tcp_server, std::ref(s), false);
            cs::net::ip::socket c("tcp:client");
            c.timeout = 5000;
            CHECK_NOTHROW(c.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(c.connect(sa));
            test::net::pool::pool pool(100);
            test::net::pool::queue rxq;
            test::net::pool::receiver rx(c, pool, rxq);
            rx.local_addr = c.local_addr;
            std::thread
                rx_worker(
                    test::net::pool::worker<test::net::pool::receiver>,
                    std::ref(rx), false);
            rx.begin();
            std::string o = "0123456789";
            const size_t buffers = 2;
            const size_t total = test::net::pool::buffer_size * buffers;
            size_t level = 0;
            while (level < total) {
                const size_t size = std::min(o.size(), total - level);
                CHECK_NOTHROW(c.write(o.data(), size));
                level += size;
            }
            std::this_thread::sleep_for(50ms);
            CHECK(rx.buffers == buffers);
            CHECK(rx.bytes == test::net::pool::buffer_size * buffers);
            CHECK(rxq.count() == buffers);
            CHECK_NOTHROW(c.shutdown());
            CHECK_NOTHROW(c.close());
            rx_worker.join();
            st.join();
            CHECK_NOTHROW(s.close());
            level = 0;
            while (!rxq.empty()) {
                auto buf = rxq.pop();
                CHECK(buf->from == sa);
                CHECK(buf->level == test::net::pool::buffer_size);
                size_t offset = 0;
                while (offset < test::net::pool::buffer_size) {
                    const size_t index = level % o.size();
                    const size_t size =
                        std::min(
                            o.size() - index,
                            std::min(
                                o.size(), test::net::pool::buffer_size - offset));
                    CHECK(std::memcmp(buf->at(offset), &o[index], size) == 0);
                    offset += size;
                    level += size;
                }
            }
        }
        SUBCASE("udp") {
            cs::net::ip::address sa("localhost:9989");
            cs::net::ip::address da("localhost:9988");
            cs::net::ip::socket s("udp:server");
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::udp));
            s.timeout = 5000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(da));
            std::thread st(test::net::pool::udp_server, std::ref(s), false);
            cs::net::ip::socket c("udp:client");
            c.timeout = 5000;
            CHECK_NOTHROW(c.open(cs::net::ip::inet, cs::net::ip::udp));
            c.trace = true;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(c.set_option(cs::net::ip::so_reuseport, false));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(c.bind(sa));
            test::net::pool::pool pool(100);
            test::net::pool::queue rxq;
            test::net::pool::receiver rx(c, pool, rxq);
            rx.local_addr = c.local_addr;
            std::thread
                rx_worker(
                    test::net::pool::worker<test::net::pool::receiver>,
                    std::ref(rx), false);
            rx.begin();
            /*
             * UDP receive from call may discard unread message data.
             * Align the writes to the buffer size to avoid data being
             * discarded. In this test we are testing streaming.
             */
            std::string o = "0123456789";
            const size_t buffers = 2;
            const size_t total = test::net::pool::buffer_size * buffers;
            size_t level = 0;
            while (level < total) {
                size_t offset = 0;
                while (offset < test::net::pool::buffer_size) {
                    const size_t index = level % o.size();
                    const size_t size =
                        std::min(
                            o.size() - index,
                            std::min(
                                total - level,
                                test::net::pool::buffer_size - offset));
                    CHECK_NOTHROW(c.write(da, &o[index], size));
                    offset += size;
                    level += size;
                }
            }
            std::this_thread::sleep_for(50ms);
            CHECK(rx.buffers == buffers);
            CHECK(rx.bytes == test::net::pool::buffer_size * buffers);
            CHECK(rxq.count() == buffers);
            std::string e = "END-SESSION";
            CHECK_NOTHROW(c.write(da, e.data(), e.size() + 1));
            CHECK_NOTHROW(c.close());
            rx_worker.join();
            st.join();
            CHECK_NOTHROW(s.close());
            level = 0;
            while (!rxq.empty()) {
                auto buf = rxq.pop();
                CHECK(buf->from == da);
                CHECK(buf->to == sa);
                CHECK(buf->level == test::net::pool::buffer_size);
                size_t offset = 0;
                while (offset < test::net::pool::buffer_size) {
                    const size_t index = level % o.size();
                    const size_t size =
                        std::min(
                            o.size() - index,
                            std::min(
                                o.size(), test::net::pool::buffer_size - offset));
                    CHECK(std::memcmp(buf->at(offset), &o[index], size) == 0);
                    offset += size;
                    level += size;
                }
            }
        }
        SUBCASE("receive") {
            const size_t buffers = 128;
            cs::net::ip::address l("localhost:8898");
            cs::net::ip::address r("localhost:8899");
            cs::net::ip::socket c("tcp:client"); /* not used */
            test::net::pool::pool pool(buffers);
            test::net::pool::queue rxq;
            test::net::pool::receiver rx(c, pool, rxq);
            rx.local_addr = l;
            const size_t total = test::net::pool::buffer_size * buffers;
            const size_t tx_size = buffers * test::net::pool::buffer_size;
            auto* tx_buffer = new uint8_t[tx_size];
            uint32_t* t32 = reinterpret_cast<uint32_t*>(tx_buffer);
            size_t i;
            for (i = 0; i < tx_size / sizeof(uint32_t); ++i) {
                t32[i] = static_cast<uint32_t>(i);
            }
            test::net::pool::handle buf;
            cs::net::ip::timestamp timeout = 0;
            rx.receive(r, buf, tx_buffer, tx_size, timeout);
            CHECK(rx.buffers == buffers);
            CHECK(rx.bytes == total);
            CHECK(rxq.count() == buffers);
            CHECK(buf.get() == nullptr);
            i = 0;
            while (!rxq.empty()) {
                buf = rxq.pop();
                CHECK(buf);
                if (buf) {
                    CHECK(buf->level == test::net::pool::buffer_size);
                    if (buf->level == test::net::pool::buffer_size) {
                        CHECK(
                            std::memcmp(
                                &tx_buffer[i], buf->at(0), buf->level) == 0);
                    }
                    i += buf->level;
                }
            }
            #define Ks(k_) (k_ * 1024UL)
            const std::vector<size_t> lens{
                Ks(1) + 1, Ks(2) - 1, Ks(23) + 459, Ks(48) - 50, Ks(77) + 777,
                Ks(101) + 1, Ks(126) + 13
            };
            buf.reset();
            i = 0;
            for (auto len : lens) {
                rx.receive(r, buf, &tx_buffer[i], len - i, timeout);
                i = len;
            }
            rx.receive(r, buf, &tx_buffer[i], Ks(128) - i, timeout);
            CHECK(rx.buffers == buffers * 2);
            CHECK(rx.bytes == total * 2);
            CHECK(rxq.count() == buffers);
            CHECK(buf.get() == nullptr);
            i = 0;
            while (!rxq.empty()) {
                buf = rxq.pop();
                CHECK(buf);
                if (buf) {
                    CHECK(buf->level == test::net::pool::buffer_size);
                    if (buf->level == test::net::pool::buffer_size) {
                        CHECK(
                            std::memcmp(
                                &tx_buffer[i], buf->at(0), buf->level) == 0);
                        i += buf->level;
                    }
                }
            }
        }
        SUBCASE("filter - framer") {
            cs::net::ip::address sa("localhost:8898");
            cs::net::ip::socket s("tcp:server");
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::tcp));
            s.timeout = 5000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(sa));
            CHECK_NOTHROW(s.listen(1));
            std::thread st(test::net::pool::tcp_server, std::ref(s), false);
            cs::net::ip::socket c("tcp:client");
            c.timeout = 5000;
            CHECK_NOTHROW(c.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(c.connect(sa));
            test::net::pool::pool pool(3000);
            test::net::pool::address a(1, 1);
            test::net::pool::rx_framer rframer(c, a, pool);
            auto default_filter = rframer.rx.filter;
            std::thread
                rx_worker(
                    test::net::pool::rx_worker<test::net::pool::rx_framer>,
                    std::ref(rframer), false);
            rframer.rx.begin();
            test::net::pool::filter_handler reset_all = [](
                test::net::pool::handle& , cs::net::ip::address& ,
                const ssize_t , cs::net::ip::timestamp& ) {
                return cs::net::pool::action::restart;
            };
            rframer.rx.attach(reset_all);
            std::string o = "0123456789";
            const size_t buffers = 2;
            size_t total = test::net::pool::buffer_size * buffers;
            size_t level = 0;
            while (level < total) {
                size_t size = std::min(o.size(), total - level);
                CHECK_NOTHROW(c.write(o.data(), size));
                level += size;
            }
            std::this_thread::sleep_for(50ms);
            CHECK(rframer.rx.buffers == 0);
            CHECK(rframer.rx.bytes == total);
            CHECK(rframer.inputq.count() == 0);
            rframer.rx.filter = default_filter;;
            test::net::pool::framed_payload pl;
            pl.valid_crc = false;
            pl.make(100, 200, 50);
            CHECK_NOTHROW(c.write(pl.buffer.data(), pl.buffer.size()));
            pl.valid_crc = true;
            pl.make(200, 300, 50);
            CHECK_NOTHROW(c.write(pl.buffer.data(), pl.buffer.size()));
            pl.valid_crc = false;
            pl.make(13, 173, 17);
            CHECK_NOTHROW(c.write(pl.buffer.data(), pl.buffer.size()));
            std::string t1 = "01234567890123456789";
            pl.valid_crc = true;
            pl.make(t1, 99, 9);
            CHECK_NOTHROW(c.write(pl.buffer.data(), pl.buffer.size()));
            std::this_thread::sleep_for(50ms);
            CHECK(rframer.stats.in == 2);
            CHECK(rframer.inputq.count() == 2);
            size_t p = 0;
            const size_t sizes_1[2] = { 200, 20 };
            while (!rframer.inputq.empty()) {
                auto buf = rframer.inputq.pop();
                CHECK(buf->level == sizes_1[p++]);
                CHECK(buf->from == sa);
            }
            const std::vector<std::pair<size_t, size_t>> sizes =
                { { 5, 200 }, { 7, 254 }, { 10, 298 }, { 55, 1181 },
                { 101, 2083 } };
            for (auto& spair : sizes) {
                const size_t size_length = std::get<0>(spair);
                const size_t buf_count = std::get<1>(spair);
                rframer.inputq.flush();
                o.clear();
                for (size_t i = 0; i < size_length; ++i) {
                    o += '0' + (i % 10);
                }
                CHECK(o.size() == size_length);
                size_t tx_bad = 0;
                for (size_t t = 1; t <= 200; ++t) {
                    test::net::pool::header hdr;
                    hdr.set_length(t * o.size());
                    hdr.set_crc();
                    try {
                        uint8_t hdata[hdr.size];
                        cs::net::connect::copy_header(hdr, &hdata[0]);
                        c.write(hdata, hdr.size);
                        for (size_t i = 0; i < t; ++i) {
                            c.write(o.data(), o.size());
                        }
                    } catch(...) {
                        ++tx_bad;
                    }
                    std::this_thread::sleep_for(1ms);
                }
                CHECK(tx_bad == 0);
                std::this_thread::sleep_for(100ms);
                CHECK(rframer.inputq.count() == buf_count);
                for (size_t t = 1; t <= 200; ++t) {
                    size_t size = t * o.size();
                    CHECK(rframer.inputq.empty() == false);
                    if (rframer.inputq.empty()) {
                        break;
                    }
                    size_t count = 0;
                    size_t bytes = 0;
                    while (bytes < size) {
                        auto buf = rframer.inputq.pop();
                        CHECK(buf);
                        if (!buf) {
                            break;
                        }
                        CHECK(buf->from == sa);
                        test::net::pool::buf_data bd(buf);
                        if (bytes == 0) {
                            CHECK(bd.is_first());
                        }
                        CHECK(bd.get_payload_size() == size);
                        CHECK(bd.get_count() == count);
                        ++count;
                        size_t level_ = std::min(
                            size - bytes, test::net::pool::buffer_size);
                        CHECK(buf->level == level_);
                        size_t offset = 0;
                        size_t check_offset = bytes % size_length;
                        size_t rx_bad = 0;
                        while (offset < level_) {
                            /* Limit the check size to the level in
                             * the buffer */
                            const size_t check_size =
                                std::min(o.size() - check_offset, level_ - offset);
                            if (std::memcmp(
                                    buf->at(offset),
                                    o.data() + check_offset, check_size) != 0) {
                                ++rx_bad;
                            }
                            offset += check_size;
                            /* Remaining strings in the buffer are
                             * aligned. */
                            check_offset = 0;
                        }
                        CHECK(rx_bad == 0);
                        bytes += level_;
                        if (bytes >= size) {
                            CHECK(bd.is_last() == true);
                        }
                    }
                }
            }
            CHECK(rframer.rx.bytes == 3588620);
            CHECK_NOTHROW(c.shutdown());
            CHECK_NOTHROW(c.close());
            CHECK_NOTHROW(rframer.rx.end());
            CHECK_NOTHROW(rx_worker.join());
            CHECK_NOTHROW(st.join());
            CHECK_NOTHROW(s.close());
        }
        SUBCASE("receive - filter - framer") {
            cs::net::ip::address l("localhost:8898");
            cs::net::ip::address r("localhost:8899");
            cs::net::ip::socket c("tcp:client"); /* not used */
            test::net::pool::pool pool(128);
            test::net::pool::address a(1, 1);
            test::net::pool::conn_rx_framer rframer(pool, a);
            const size_t total = Ks(64);
            const size_t buffers = total / test::net::pool::buffer_size;
            cs::net::ip::timestamp timeout = 0;
            test::net::pool::framed_payload pl;
            test::net::pool::handle buf;
            pl.make(total, total + test::net::pool::header::size, 0);
            rframer.rx.receive(
                r, buf, pl.buffer.data(), pl.buffer.size(), timeout);
            CHECK(rframer.rx.buffers == buffers);
            CHECK(rframer.rx.bytes == total + test::net::pool::header::size);
            CHECK(rframer.inputq.count() == buffers);
            CHECK(buf.get() == nullptr);
            size_t buf_count = 0;
            size_t buf_bytes = 0;
            uint8_t* pld = pl.buffer.data() + test::net::pool::header::size;
            while (!rframer.inputq.empty()) {
                buf = rframer.inputq.pop();
                CHECK(buf);
                if (buf) {
                    size_t check_size = test::net::pool::buffer_size;
                    if (buf_bytes > Ks(64) - test::net::pool::buffer_size) {
                        check_size = Ks(64) - test::net::pool::buffer_size;
                    }
                    CHECK(buf->level == check_size);
                    test::net::pool::buf_data bd(buf);
                    CHECK(bd.get_payload_size() == Ks(64));
                    CHECK(bd.get_count() == buf_count);
                    CHECK(bd.is_inuse() == true);
                    CHECK(bd.is_first() == (buf_count == 0));
                    CHECK(bd.is_last() == (buf_count == buffers - 1));
                    buf_bytes += buf->level;
                    ++buf_count;
                    if (buf->level == check_size) {
                        CHECK(std::memcmp(pld, buf->at(0), buf->level) == 0);
                    }
                    pld += buf->level;
                }
            }
        }
    }
    TEST_CASE("transmitter") {
        SUBCASE("tcp") {
            cs::net::ip::address sa("localhost:8898");
            cs::net::ip::socket s("tcp:server");
            CHECK_NOTHROW(s.open(cs::net::ip::inet, cs::net::ip::tcp));
            s.timeout = 5000;
#if !CS_NET_WINDOWS
            CHECK_NOTHROW(s.set_option(cs::net::ip::so_reuseport, true));
#endif /* !CS_NET_WINDOWS */
            CHECK_NOTHROW(s.bind(sa));
            CHECK_NOTHROW(s.listen(1));
            std::thread st(test::net::pool::tcp_server, std::ref(s), false);
            cs::net::ip::socket c("tcp:client");
            c.timeout = 5000;
            CHECK_NOTHROW(c.open(cs::net::ip::inet, cs::net::ip::tcp));
            CHECK_NOTHROW(c.connect(sa));
            test::net::pool::pool pool(3000);
            test::net::pool::address a(1, 1);
            test::net::pool::rx_framer rframer(c, a, pool);
            rframer.rx.begin();
            std::thread
                rx_worker(
                    test::net::pool::rx_worker<test::net::pool::rx_framer>,
                    std::ref(rframer), false);
            test::net::pool::queue txq;
            test::net::pool::transmitter tx(c, txq);
            tx.begin();
            std::thread
                tx_worker(
                    test::net::pool::worker<test::net::pool::transmitter>,
                    std::ref(tx), false);
            test::net::pool::framed_payload pl;
            size_t buffers = 0;
            size_t no_buffers = 0;
            size_t bytes = 0;
            for (size_t t = 1; t <= 64; ++t) {
                const size_t payload_size = (t * 1024) + 8;
                size_t buf_count = 0;
                size_t offset = 0;
                pl.make(payload_size, 128 * 1024, 0);
                while (offset < payload_size) {
                    const size_t size =
                        std::min(
                            test::net::pool::buffer_size, payload_size - offset);
                    auto buf = pool.request();
                    CHECK(buf);
                    if (buf) {
                        buf->reset();
                        test::net::pool::buf_data bd(buf);
                        bd.set_data(0, payload_size, buf_count);
                        std::memcpy(
                            buf->at<char>(0), pl.buffer.data() + offset, size);
                        if (offset == 0) {
                            bd.set_first();
                        }
                        buf->level = size;
                        offset += size;
                        bytes += size;
                        if (offset >= payload_size) {
                            bd.set_last();
                        }
                        txq.push_back(buf);
                        ++buffers;
                    } else {
                        ++no_buffers;
                        break;
                    }
                }
                std::this_thread::sleep_for(4ms);
            }
            int waits = 20;
            while (!txq.empty() && waits > 0) {
                --waits;
                std::this_thread::sleep_for(100ms);
            }
            std::this_thread::sleep_for(100ms);
            CHECK(buffers == 2144);
            CHECK(no_buffers == 0);
            CHECK(txq.empty() == true);
            CHECK(rframer.rx.bytes == bytes);
            CHECK_NOTHROW(c.shutdown());
            CHECK_NOTHROW(c.close());
            CHECK_NOTHROW(tx.end());
            CHECK_NOTHROW(tx_worker.join());
            CHECK_NOTHROW(rframer.rx.end());
            CHECK_NOTHROW(rx_worker.join());
            CHECK_NOTHROW(st.join());
            CHECK_NOTHROW(s.close());
        }
    }
}
