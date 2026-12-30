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

#ifndef CS_WEB_SHELL_HPP
#define CS_WEB_SHELL_HPP

#include <functional>

#include <cs/pty.hpp>
#include <cs/web-sessions.hpp>

namespace cs {
namespace web {
namespace shell {
struct session : public web::session::session {
    pty::device device;
    pty::stdio io;

    session(size_t number, size_t buffer_size);

    virtual bool is_open() override;

    virtual bool open(int number, const web::connection& conn) override;
    virtual void close() override;

    virtual bool receive(
        int bits, data_type type, const void* buffer, size_t len) override;
};

using session_ptr = std::shared_ptr<session>;
using open_func = std::function<bool(session_ptr, request&)>;
using close_func = std::function<bool(session_ptr)>;
void start(
    const std::string& url, size_t max_sessions, size_t buffer_size,
    open_func& open, close_func& close);
void stop();
}  // namespace shell
}  // namespace web
}  // namespace cs

#endif /* CS_WEB_SHELL_HPP */
