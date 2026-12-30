/*
 * Copyright (C) 2025 Contemporary Software Pty Ltd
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

#include <algorithm>
#include <cstring>

#include <cs/sync.hpp>
#include <cs/web-shell.hpp>

namespace cs {
namespace web {
namespace shell {
using sessions = std::vector<session_ptr>;

struct websocket {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;

    lock_type lock;
    web::session::websocket<session> socket;
    sessions shells;

    open_func open_shell;
    close_func close_shell;

    websocket(
        const std::string& url, size_t max_sessions, size_t buffer_size,
        open_func& open, close_func& close);
    ~websocket();

    void destroy();

    session_ptr connection(size_t number, web::constrequest& req);
    bool ready(session_ptr shell, web::request& req);
    void disconnection(session_ptr shell);
};

session::session(size_t tty, size_t buffer_size) {
    std::string dev = "/dev/ttyWS" + std::to_string(tty);
    device.create(dev, buffer_size);
    device.writer = [&self = *this](const void* buffer, size_t len) {
        self.transmit(data_type::text, buffer, len);
        return len;
    };
}

bool session::is_open() {
    lock_guard guard(lock);
    bool ok = web::session::session::is_open() && device.is_open();
    return ok;
}

bool session::open(int number_, const web::connection& conn_) {
    lock_guard guard(lock);
    bool ok = false;
    if (!device.is_open()) {
        ok = device.open(io);
        if (ok) {
            web::session::session::open(number_, conn_);
        }
    }
    return ok;
}

void session::close() {
    lock_guard guard(lock);
    device.close(io);
    web::session::session::close();
}

bool session::receive(int , data_type , const void* buffer, size_t len) {
    if (device.is_open()) {
        device.pty_read_input(buffer, len);
        return true;
    }
    return false;
}

websocket::websocket(
    const std::string& url, size_t max_sessions, size_t buffer_size,
    open_func& open_, close_func& close_)
    : socket(url), open_shell(open_), close_shell(close_) {
    socket.connection = [&self = *this](size_t number, web::constrequest& req) {
        return self.connection(number, req);
    };
    socket.ready = [&self = *this](session_ptr shell, web::request& req) {
        return self.ready(shell, req);
    };
    socket.disconnection = [&self = *this](session_ptr shell) {
        self.disconnection(shell);
    };
    for (size_t tty = 0; tty < max_sessions; ++tty) {
        shells.emplace_back(std::make_shared<session>(tty, buffer_size));
    }
    socket.open();
}

websocket::~websocket() {
    destroy();
}

void websocket::destroy() {
    socket.close();
    shells.clear();
}

session_ptr websocket::connection(size_t , web::constrequest& ) {
    lock_guard guard(lock);
    for (auto shell : shells) {
        if (!shell->is_open()) {
            return shell;
        }
    }
    return session_ptr();
}

bool websocket::ready(session_ptr shell, web::request& req) {
    if (shell->ready(req)) {
        return open_shell(shell, req);
    }
    return false;
}

void websocket::disconnection(session_ptr shell) {
    close_shell(shell);
}

using websocket_ptr = std::unique_ptr<websocket>;
static websocket_ptr the_websocket;

void start(
    const std::string& path, size_t max_sessions, size_t buffer_size,
    open_func& open, close_func& close) {
    if (the_websocket) {
        throw std::runtime_error("cs: web: shell: websocket already open");
    }
    the_websocket =
        std::make_unique<websocket>(
            path, max_sessions, buffer_size, open, close);
}

void stop() {
    the_websocket.reset();
}
}  // namespace shell
}  // namespace web
}  // namespace cs
