/*
 * Copyright (C) 2026 Contemporary Software Pty Ltd
 * All rights reserved.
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

#ifndef CS_TCP_HPP
#define CS_TCP_HPP

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <cs/net-ip.hpp>

namespace cs {
namespace tcp {
struct socket;
using socket_ptr = std::shared_ptr<socket>;

/*
 * Called on the server thread when a connection is accepted
 */
using socket_connect_handler = std::function<void(socket_ptr)>;

/*
 * Socket created when a connection is accepted
 */
struct socket {
    net::ip::socket sock;

    /*
     * Lockless indicator the socket is closing.
     */
    std::atomic_bool closing;

    socket(
        const std::string& label, const int fd, net::ip::secure secure);
    virtual ~socket();

    void close();

    std::string label() const;
    net::ip::address local() const;
    net::ip::address remote() const;

    ssize_t write(const void* buffer, size_t len);
    ssize_t write(const char* text);
    ssize_t write(const std::string& text);

    ssize_t write(const void* buffer, size_t len, net::ip::timestamp& timeout);
    ssize_t write(const char* text, net::ip::timestamp& timeout);
    ssize_t write(const std::string& text, net::ip::timestamp& timeout);
};

/*
 * TCP server waits for connections and connects the socket. The
 * destructor closes the server and when it destructs it
 */
struct server {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;

    mutable lock_type lock;
    net::ip::address bind_addr;
    net::ip::secure secure;
    net::ip::socket sock;
    std::atomic<size_t> conn_count;

    /*
     * Socket handlers.
     */
    socket_connect_handler connect;

    /*
     * Lockless indicator the server is closing.
     */
    std::atomic_bool closing;

    server(const std::string& label);
    virtual ~server();

    void open(
        const net::ip::address bind_addr, int backlog,
        net::ip::secure secure = net::ip::secure());
    void close();

    void set_connect_handler(socket_connect_handler handler);

    /*
     * Run in a thread. Can throw exceptions on error
     */
    void accept_processor();
};

using tcp_server_ptr = std::shared_ptr<server>;
}  // namespace tcp
}  // namespace cs

#endif /* CS_TCP_HPP */
