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

#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <utility>

#include <cs/tcp.hpp>

namespace cs {
namespace tcp {

socket::socket(const std::string& label, const int fd, net::ip::secure secure)
    : sock(label, fd, secure), closing(false) {
}

socket::~socket() {
    try {
        close();
    } catch(...) {
    }
}

void socket::close() {
    /*
     * Handling nesting of close from a disconnect handler call.
     */
    if (!closing.exchange(true)) {
        sock.wake();
        sock.close();
    }
}

std::string socket::label() const {
    return sock.label;
}

net::ip::address socket::local() const {
    return sock.local_addr;
}

net::ip::address socket::remote() const {
    return sock.remote_addr;
}

ssize_t socket::write(const void* buffer, size_t len) {
    return sock.write(buffer, len);
}

ssize_t socket::write(const char* text) {
    auto len = strnlen(text, 1024);
    return write(text, len);
}

ssize_t socket::write(const std::string& text) {
    return write(text.c_str(), text.size());
}

ssize_t socket::write(
    const void* buffer, size_t len, net::ip::timestamp& timeout) {
    return sock.write(buffer, len, timeout);
}

ssize_t socket::write(const char* text, net::ip::timestamp& timeout) {
    auto len = strnlen(text, 1024);
    return write(text, len, timeout);
}

ssize_t socket::write(const std::string& text, net::ip::timestamp& timeout) {
    return write(text.c_str(), text.size(), timeout);
}

server::server(const std::string& label)
    : sock(label), conn_count(0), closing(false) {
}

server::~server() {
    try {
        close();
    } catch(...) {
    }
}

void server::open(
    const net::ip::address bind_addr_, int backlog, net::ip::secure secure_) {
    lock_guard guard(lock);
    if (sock.is_open()) {
        throw std::runtime_error("cs: tcp: server: already open");
    }
    closing = false;
    sock.set(secure_);
    sock.open(net::ip::inet, net::ip::tcp);
    sock.timeout = 0;
    sock.set_option(cs::net::ip::so_reuseport, true);
    sock.bind(bind_addr_);
    sock.listen(backlog);
    bind_addr = bind_addr_;
    secure = secure_;
}

void server::close() {
    if (!closing.exchange(true)) {
        sock.wake();
        lock_guard guard(lock);
        sock.close();
        bind_addr.reset();
        conn_count = 0;
    }
}

void server::set_connect_handler(socket_connect_handler handler) {
    lock_guard guard(lock);
    connect = std::move(handler);
}

void server::accept_processor() {
    while (!closing && sock.is_open()) {
        net::ip::address caddr;
        auto cfd = sock.accept(caddr);
        if (closing) {
            if (cfd >= 0) {
                ::close(cfd);
            }
            break;
        }
        if (cfd >= 0) {
            socket_connect_handler handler;
            socket_ptr sock_ptr;
            {
                lock_guard guard(lock);
                if (closing) {
                    ::close(cfd);
                    break;
                }
                const auto count = ++conn_count;
                handler = connect;
                if (handler) {
                    std::string label =
                        sock.label + '.' + std::to_string(count);
                    sock_ptr = std::make_shared<socket>(label, cfd, secure);
                } else {
                    ::close(cfd);
                }
            }
            if (handler && sock_ptr) {
                handler(sock_ptr);
            }
        } else {
            const int err = errno;
            {
                lock_guard guard(lock);
                sock.close();
            }
            if (closing) {
                break;
            }
            std::ostringstream oss;
            oss << "cs: tcp: accept fail: " << std::strerror(err);
            throw std::runtime_error(oss.str());
        }
    }
}
}  // namespace tcp
}  // namespace cs
