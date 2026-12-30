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

#include <cs/web-sessions.hpp>

#include <iostream>

namespace cs {
namespace web {
namespace session {
session::session()
    : number(0), conn(nullptr), active(false) {
}

session::session(const session& orig)
    : number(orig.number), conn(orig.conn), active(false) {
    /* this is only to get the seesions vector to resize */
}

session::~session() {
    lock_guard guard(lock);
    number = 0;
    conn = nullptr;
}

bool session::is_open() {
    lock_guard guard(lock);
    return conn != nullptr;
}

bool session::is_conn(const web::connection& conn_) {
    lock_guard guard(lock);
    return conn == &conn_;
}

bool session::open(int number_, const web::connection& conn_) {
    lock_guard guard(lock);
    bool ok = false;
    if (!is_open()) {
        number = number_;
        conn = const_cast<web::connection_ptr>(&conn_);
        ok = true;
    }
    return ok;
}

void session::close() {
    lock_guard guard(lock);
    active = false;
    number = 0;
    conn = nullptr;
    tx = nullptr;
}

bool session::ready(web::request& ) {
    lock_guard guard(lock);
    active = true;
    return true;
}

bool session::receive(int, data_type , const void* , size_t ) {
    return false;
}

ssize_t session::transmit(data_type type, const void* buffer, size_t len) {
    web::connection_ptr target_conn = nullptr;
    transmitter tx_copy;
    {
        lock_guard guard(lock);
        if (conn != nullptr && active && tx) {
            target_conn = conn;
            tx_copy = tx;
        }
    }
    if (target_conn) {
        return tx_copy(*target_conn, type, buffer, len);
    }
    return -1;
}

ssize_t session::write(const char* text) {
    auto len = strnlen(text, 1024);
    return transmit(data_type::text, text, len);
}

ssize_t session::write(const std::string& text) {
    return transmit(data_type::text, text.c_str(), text.size());
}
}  // namespace session
}  // namespace web
}  // namespace cs
