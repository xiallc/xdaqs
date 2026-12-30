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

#include <iostream>
#include <memory>

#include <string.h>

#include <cs/web.hpp>

namespace cs {
namespace web {
#define response_code_num (57)
static const char* response_code_label[response_code_num] = {
    "Continue",
    "Switching Protocols",
    "Processing",
    "Early Hints",
    "OK",
    "Created",
    "Accepted",
    "Non-Authoritative Information",
    "No Content",
    "Reset Content",
    "Partial Content",
    "Multiple Choices",
    "Moved Permanently",
    "Found",
    "See Other",
    "Not Modified",
    "Use Proxy",
    "Temporary Redirect",
    "Permanent Redirect",
    "Bad Request",
    "Unauthorized",
    "Payment Required",
    "Forbidden",
    "Not Found",
    "Method Not Allowed",
    "Not Acceptable",
    "Proxy Authentication Required",
    "Request Timeout",
    "Conflict",
    "Gone",
    "Length Required",
    "Precondition Failed",
    "Content Too Large",
    "URI Too Long",
    "Unsupported Media Type",
    "Range Not Satisfiable",
    "Expectation Failed",
    "Misdirected Request",
    "Unprocessable Content",
    "Locked",
    "Failed Dependency",
    "Too Early",
    "Upgrade Required",
    "Precondition Required",
    "Too Many Requests",
    "Request Header Fields Too Large",
    "Unavailable For Legal Reasons",
    "Internal Server Error",
    "Not Implemented",
    "Service Unavailable",
    "Gateway Timeout",
    "HTTP Version Not Supported",
    "Variant Also Negotiates",
    "Insufficient Storage",
    "Loop Detected",
    "Not Extended",
    "Network Authentication Required"
};

static const int response_code[response_code_num] = {
    100,
    101,
    102,
    103,
    200,
    201,
    202,
    203,
    204,
    205,
    206,
    300,
    301,
    302,
    303,
    304,
    305,
    307,
    308,
    400,
    401,
    402,
    403,
    404,
    405,
    406,
    407,
    408,
    409,
    410,
    411,
    412,
    413,
    414,
    415,
    416,
    417,
    421,
    422,
    423,
    424,
    425,
    426,
    428,
    429,
    431,
    451,
    500,
    501,
    503,
    504,
    505,
    506,
    507,
    508,
    510,
    511
};

static web_server_ptr web_server;

static request make_request(server& serv, connection& conn) {
    const auto* c_conn = &conn;
    const auto* info = mg_get_request_info(c_conn);
    return request(serv, conn, *info);
}

static constrequest make_constrequest(
    server& serv, const connection& conn) {
    const auto* info = mg_get_request_info(&conn);
    return constrequest(serv, conn, *info);
}

server::server(
    const std::vector<std::string> &options,
    const struct CivetCallbacks *callbacks,
    const void *UserContext)
    : CivetServer(options, callbacks, UserContext), closing(false) {

}

server::~server() {
    closing = true;
    close();
}

socket_ptr server::make_socket(const std::string& path) {
    lock_guard guard(lock);
    auto sock = std::make_shared<socket>();
    sock->path = path;
    sock->server_ref = web_server;
    sockets.emplace_front(sock, nullptr);
    addWebSocketHandler(path, *sock);
    return sock;
}

void server::destroy_socket(socket_ptr sock) {
    lock_guard guard(lock);
    socket_ref ref(sock, nullptr);
    sockets.remove(ref);
}

void server::destroy_socket(const socket& sock) {
    lock_guard guard(lock);
    auto sock_ptr = find(sock);
    socket_ref ref(sock_ptr, nullptr);
    sockets.remove(ref);
}

void server::attach(socket& sock, const_connection_ptr conn) {
    lock_guard guard(lock);
    auto sock_ptr = find(sock);
    sockets.emplace_front(sock_ptr, conn);
}

void server::detach(socket& sock, const_connection_ptr conn) {
    if (!closing) {
        lock_guard guard(lock);
        auto sock_ptr = find(sock);
        socket_ref ref(sock_ptr, conn);
        sockets.remove(ref);
    }
}

socket_ptr server::find(const socket& sock) {
    for (auto& ref : sockets) {
        if (ref.device_ptr.get() == &sock && ref.conn == nullptr) {
            return ref.device_ptr;
        }
    }
    throw std::runtime_error(
        "cs: web: server: find socket: not found: " + sock.path);
}

request::request(server& serv_, connection& conn_, const request_info& info_)
    : serv(serv_), conn(conn_), info(info_) {
}

constrequest::constrequest(
    server& serv_, const connection& conn_, const request_info& info_)
    : serv(serv_), conn(conn_), info(info_) {
}

response::response(request& req_) : req(req_) {
}

void response::send_header(
    code_type code, const char* media, const size_t content_length) {
    int c = int(code);
    if (c >= response_code_num) {
        c = int(e501_internal_server_error);
    }
    if (code != s200_ok) {
        mg_send_http_error(&req.conn, response_code[c], response_code_label[c]);
    } else {
        mg_send_http_ok(&req.conn, media, content_length);
    }
}

void response::send(const std::string& str) {
    send(str.c_str(), str.size());
}

void response::send(const char* str) {
    send(str, strlen(str));
}

void response::send(const char* str, const size_t size) {
    mg_write(&req.conn, str, size);
}

void response::send_eol() {
    send("\r\n", 2);
}

page::page() {
}

page::~page() {
    try {
        remove();
    } catch (...) {
    }
}

void page::add() {
    if (!web_server) {
        throw std::runtime_error("cs: web: no server running");
    }
    server_ref = web_server;
    server_ref->addHandler(path, *this);
}

void page::remove() {
    if (server_ref) {
        server_ref->removeHandler(path);
        server_ref.reset();
    }
}

bool page::handleHead(
    server_ptr serv, connection_ptr conn, int* status_code) {
    return dispatch(head, serv, conn, status_code);
}

bool page::handleGet(
    server_ptr serv, connection_ptr conn, int* status_code) {
    return dispatch(get, serv, conn, status_code);
}

bool page::handlePut(
    server_ptr serv, connection_ptr conn, int* status_code) {
    return dispatch(put, serv, conn, status_code);
}

bool page::handlePost(
    server_ptr serv, connection_ptr conn, int* status_code) {
    return dispatch(post, serv, conn, status_code);
}

bool page::handleDelete(
    server_ptr serv, connection_ptr conn, int* status_code) {
    return dispatch(delete_, serv, conn, status_code);
}

bool page::handleOptions(
    server_ptr serv, connection_ptr conn, int* status_code) {
    return dispatch(options, serv, conn, status_code);
}

bool page::dispatch(
    page_handler& req_handler, server_ptr cserv, connection_ptr conn,
    int* status_code) {
    if (req_handler) {
        auto& serv = *reinterpret_cast<server*>(cserv);
        request req = make_request(serv, *conn);
        try {
            return req_handler(req, *status_code);
        } catch (std::exception& e) {
            std::cout << "cs: web: page: error: " << e.what() << std::endl;
        } catch (...) {
            std::cout << "cs: web: page: error: unhandled" << std::endl;
        }
    }
    return false;
}

socket::socket() {
}

socket::~socket() {
    if (server_ref) {
        try {
            server_ref->destroy_socket(*this);
        } catch (...) {
        }
    }
}

void socket::add() {
    if (!web_server) {
        throw std::runtime_error("cs: web: no server running");
    }
    server_ref = web_server;
    web_server->addWebSocketHandler(path, *this);
}

void socket::remove() {
    if (server_ref) {
        server_ref->removeWebSocketHandler(path);
        connect = nullptr;
        ready_state = nullptr;
        data = nullptr;
        close = nullptr;
        server_ref.reset();
    }
}

ssize_t socket::write(
    connection& conn, data_type type, const void* buffer, size_t len) {
    ssize_t written = 0;
    uint8_t opcode;
    if (type == data_type::text) {
        opcode = MG_WEBSOCKET_OPCODE_TEXT;
    } else {
        opcode = MG_WEBSOCKET_OPCODE_BINARY;
    }
    written = mg_websocket_write(
        &conn, opcode, static_cast<const char*>(buffer), len);
    return written;
}

ssize_t socket::write(connection& conn, const char* text) {
    auto len = strnlen(text, 1024);
    return write(conn, data_type::text, text, len);
}

ssize_t socket::write(connection& conn, const std::string& text) {
    return write(conn, data_type::text, text.c_str(), text.size());
}

bool socket::handleConnection(
    server_ptr serv, const_connection_ptr conn) {
    auto sref = server_ref;
    auto r = dispatch(connect, serv, conn);
    if (r && sref) {
        sref->attach(*this, conn);
    }
    return r;
}

void socket::handleReadyState(
    server_ptr serv, connection_ptr conn) {
    dispatch(ready_state, serv, conn);
}

bool socket::handleData(
    server_ptr cserv, connection_ptr conn, int bits, char* data_, size_t len) {
    if (data) {
        auto& serv = *reinterpret_cast<server*>(cserv);
        request req = make_request(serv, *conn);
        data_type type;
        switch (bits & 0xf) {
            case MG_WEBSOCKET_OPCODE_TEXT:
                type = data_type::text;
                break;
            case MG_WEBSOCKET_OPCODE_BINARY:
                type = data_type::binary;
                break;
            default:
                return false;
        }
        return data(req, bits, type, data_, len);
    }
    return false;
}

void socket::handleClose(server_ptr serv, const_connection_ptr conn) {
    auto sref = server_ref;
    dispatch(close, serv, conn);
    if (sref) {
        sref->detach(*this, conn);
    }
}

bool socket::dispatch(
    socket_handler& sock_handler, server_ptr cserv, connection_ptr conn) {
    if (sock_handler) {
        try {
            auto& serv = *reinterpret_cast<server*>(cserv);
            request req = make_request(serv, *conn);
            return sock_handler(req);
        } catch (std::exception& e) {
            std::cout << "cs: web: socket: error: " << e.what() << std::endl;
        } catch (...) {
            std::cout << "cs: web: socket: error: unhandled" << std::endl;
        }
    }
    return false;
}

bool socket::dispatch(
    socket_consthandler& sock_handler, server_ptr cserv,
    const_connection_ptr conn) {
    if (sock_handler) {
        try {
            auto& serv = *reinterpret_cast<server*>(cserv);
            constrequest req = make_constrequest(serv, *conn);
            return sock_handler(req);
        } catch (std::exception& e) {
            std::cout << "cs: web: socket: error: " << e.what() << std::endl;
        } catch (...) {
            std::cout << "cs: web: socket: error: unhandled" << std::endl;
        }
    }
    return false;
}

void start(const server_options& options) {
    if (web_server) {
        throw std::runtime_error("cs: web: server running");
    }
    web_server = std::make_unique<server>(options);
}

void stop() {
    if (web_server) {
        web_server->closing = true;
        web_server->close();
        web_server.reset();
    }
}

socket_ptr make_socket(const std::string& path) {
    if (!web_server) {
        return socket_ptr();
    }
    auto sock = web_server->make_socket(path);;
    return sock;
}

void destroy_socket(socket_ptr sock) {
    if (web_server) {
        web_server->destroy_socket(sock);
    }
}
}  // namespace web
}  // namespace cs
