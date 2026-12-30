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

#ifndef CS_WEB_SESSION_HPP
#define CS_WEB_SESSION_HPP

#include <forward_list>
#include <mutex>

#include <cs/web.hpp>

namespace cs {
namespace web {
namespace session {

/*
 * A web socket session
 */
struct session {
    using lock_type = std::recursive_mutex;
    using lock_guard = std::lock_guard<lock_type>;
    using data_type = web::data_type;

    using transmitter =
        std::function<
        ssize_t(web::connection&, data_type, const void*, size_t)>;

    int number;

    lock_type lock;
    web::connection_ptr conn;
    bool active;

    session();
    session(const session& orig);
    virtual ~session();

    virtual bool is_open();
    virtual bool is_conn(const web::connection& conn);

    virtual bool open(int number, const web::connection& conn);
    virtual void close();
    virtual bool ready(web::request& req);
    virtual bool receive(
        int bits, data_type type, const void* buffer, size_t len);
    virtual ssize_t transmit(data_type type, const void* buffer, size_t len);

    virtual ssize_t write(const char* text);
    virtual ssize_t write(const std::string& text);

    /* Use functions to avoid any dependence issues */
    transmitter tx;
};

template<typename S> struct websocket {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;
    using unique_lock = std::unique_lock<lock_type>;
    using data_type = web::data_type;

    using session_ptr = std::shared_ptr<S>;
    using sessions_type = std::forward_list<session_ptr>;
    using session_connect =
        std::function<session_ptr(size_t, web::constrequest&)>;
    using session_ready = std::function<bool(session_ptr, web::request&)>;
    using session_disconnect = std::function<void(session_ptr)>;

    lock_type lock;
    bool active;
    int number;
    web::socket_ptr socket;

    sessions_type sessions;

    session_connect connection;
    session_ready ready;
    session_disconnect disconnection;

    websocket(const std::string& url);
    ~websocket();

    void open();
    void close();

    session_ptr find_locked(const web::connection& conn);
    session_ptr find(const web::connection& conn);

    bool connect(web::constrequest& req);
    bool ready_state(web::request& req);
    bool data(
        request& req, int bits, data_type type, const void* data, size_t len);
    bool close(web::constrequest& req);
};

/*
 * A web socket for a type of session
 */
template<typename S>
websocket<S>::websocket(const std::string& url)
    : active(false), number(0) {
    socket = web::make_socket(url);
    socket->connect = [&self = *this](web::constrequest& req) {
        return self.connect(req);
    };
    socket->ready_state = [&self = *this](web::request& req) {
        return self.ready_state(req);
    };
    socket->data = [&self = *this](
        web::request& req, int bits, data_type type,
        const void* data, size_t len) {
        return self.data(req, bits, type, data, len);
    };
    socket->close = [&self = *this](web::constrequest& req) {
        return self.close(req);
    };
}

template<typename S>
websocket<S>::~websocket() {
    close();
    web::destroy_socket(socket);
}

template<typename S>
void websocket<S>::open() {
    lock_guard guard(lock);
    if (!connection || !disconnection) {
        throw std::runtime_error(
            "cs: web: sessions: no connection or disconnection");
    }
    if (!active) {
        active = true;
        socket->add();
    }
}

template<typename S>
void websocket<S>::close() {
    sessions_type local_sessions;
    session_disconnect disc_cb;
    bool was_active = false;
    {
        lock_guard guard(lock);
        if (active) {
            was_active = true;
            active = false;
            local_sessions.swap(sessions);
            disc_cb = disconnection;
        }
    }
    if (was_active) {
        if (disc_cb) {
            for (auto& sess : local_sessions) {
                disc_cb(sess);
            }
        }
        for (auto& sess : local_sessions) {
            sess->close();
        }
        socket->remove();
    }
}

template<typename S>
typename websocket<S>::session_ptr
websocket<S>::find_locked(const web::connection& conn) {
    for (auto& sess : sessions) {
        if (sess->is_conn(conn)) {
            return sess;
        }
    }
    return session_ptr();
}

template<typename S>
typename websocket<S>::session_ptr
websocket<S>::find(const web::connection& conn) {
    lock_guard guard(lock);
    return find_locked(conn);
}

template<typename S>
bool websocket<S>::connect(web::constrequest& req) {
    int sess_num = 0;
    session_connect conn_cb;
    {
        lock_guard guard(lock);
        if (!active) {
            return false;
        }
        ++number;
        sess_num = number;
        conn_cb = connection;
    }

    auto sess = conn_cb ? conn_cb(sess_num, req) : session_ptr();
    if (!sess) {
        return false;
    }

    lock_guard guard(lock);
    if (!active) {
        return false;
    }
    session::lock_guard sess_guard(sess->lock);
    sessions.push_front(sess);
    auto sock = socket;
    sess->tx = [sock](
        web::connection& conn, data_type type,
        const void* buffer, size_t len) {
        return sock->write(conn, type, buffer, len);
    };
    sess->open(sess_num, req.conn);
    return true;
}

template<typename S>
bool websocket<S>::ready_state(web::request& req) {
    session_ptr sess;
    session_ready ready_cb;
    {
        lock_guard guard(lock);
        sess = find_locked(req.conn);
        ready_cb = ready;
    }
    if (sess && sess->is_open() && ready_cb) {
        return ready_cb(sess, req);
    }
    socket->write(req.conn, "No session found");
    return false;
}

template<typename S>
bool websocket<S>::data(
    request& req, int bits, web::data_type type,
    const void* data, size_t len) {
    session_ptr sess;
    {
        lock_guard guard(lock);
        /* Looping to find the connection is the simplest. This is low
         * speed data and there is nothing easily accessable to hold a
         * reference. */
        sess = find_locked(req.conn);
    }
    if (sess) {
        return sess->receive(bits, type, data, len);
    }
    return false;
}

template<typename S>
bool websocket<S>::close(web::constrequest& req) {
    session_ptr sess;
    session_disconnect disc_cb;
    {
        lock_guard guard(lock);
        sess = find_locked(req.conn);
        if (sess) {
            sessions.remove(sess);
            disc_cb = disconnection;
        }
    }
    if (sess) {
        if (disc_cb) {
            disc_cb(sess);
        }
        sess->close();
        return true;
    }
    return false;
}
}  // namespace session
}  // namespace web
}  // namespace cs

#endif /* CS_WEB_SESSION_HPP */
