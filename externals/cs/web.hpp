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

#ifndef CS_WEB_HPP
#define CS_WEB_HPP

#include <atomic>
#include <cstdint>
#include <forward_list>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

#include <cs/net-ip.hpp>

#include <CivetServer.h>

namespace cs {
namespace web {
using server_ptr = CivetServer*;
using server_options = std::vector<std::string>;
using connection = struct mg_connection;
using connection_ptr = connection*;
using const_connection_ptr = const connection*;
using request_info = struct mg_request_info;

/*
 * Civet Devices can only be referenced with a shared pointer.  The
 * server holds pointers to these handler objects when a connection is
 * actve even when closing and it will call the close handler when
 * closing itself.
 */
template<typename T> struct device_ref {
    T device_ptr;
    const_connection_ptr conn;
    device_ref(const T& device_ptr_, const_connection_ptr conn_)
        : device_ptr(device_ptr_), conn(conn_) {}
    bool operator==(const device_ref& rhs) {
        return conn == rhs.conn && device_ptr == rhs.device_ptr;
    }
};

struct socket;
using socket_ptr = std::shared_ptr<socket>;
using socket_ref = device_ref<socket_ptr>;

/*
 * Web server is a kind of Civet Server that contains the devices used
 * for connections. The destructor closes the server and when it
 * destructs it
 */
struct server : public CivetServer {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;
    using socket_refs = std::forward_list<socket_ref>;

    lock_type lock;
    socket_refs sockets;

    /*
     * Lockless indicator the server is closing. Do not remove pages
     * or sockets to make sure the sockets are not removed before
     *  the server closes.
     */
    std::atomic_bool closing;

    server(
        const std::vector<std::string> &options,
        const struct CivetCallbacks *callbacks = 0,
        const void *UserContext = 0);
    virtual ~server() override;

    socket_ptr make_socket(const std::string& path);
    void destroy_socket(socket_ptr sock);
    void destroy_socket(const socket& sock);

    void attach(socket& sock, const_connection_ptr conn);
    void detach(socket& sock, const_connection_ptr conn);

private:
    socket_ptr find(const socket& sock);
};

using web_server_ptr = std::shared_ptr<server>;

struct request {
    server& serv;
    connection& conn;
    const request_info& info;
    request(server& serv, connection& conn, const request_info& info);
};

struct constrequest {
    server& serv;
    const connection& conn;
    const request_info& info;
    constrequest(
        server& serv, const connection& conn, const request_info& info);
};

/*
 * A response.
 */
struct response {
    /*
     * https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Status
     */
    enum code_type {
        i100_continue,
        i101_switching_protocol,
        i102_processing,
        i103_early_hints,
        s200_ok,
        s201_created,
        s202_accepted,
        s203_non_auth_info,
        s204_no_content,
        s205_reset_content,
        s206_partial_content,
        r300_multiple_choice,
        r301_moved_permanently,
        r302_not_found,
        r303_see_other,
        r304_not_modified,
        r305_use_proxy,
        r307_temp_redirect,
        r308_permanent_redirect,
        e400_bad_request,
        e401_unauthorised,
        e402_payment_required,
        e403_forbidden,
        e404_not_found,
        e405_method_not_allowed,
        e406_not_acceptable,
        e407_proxy_auth_required,
        e408_req_timeout,
        e409_conflict,
        e410_gone,
        e411_length_required,
        e412_precondition_failed,
        e413_content_too_large,
        e414_url_too_long,
        e415_unsupported_media_type,
        e416_range_not_satisfiable,
        e417_expectation_failed,
        e421_misdirected_request,
        e422_unprocessable_content,
        e423_locked,
        e424_fail_dependency,
        e425_too_early,
        e426_upgrade_required,
        e428_precondition_required,
        e429_too_many_requests,
        e431_req_header_too_large,
        e451_unavailable_for_legal_reasons,
        e501_internal_server_error,
        e502_bad_gateway,
        e503_service_unavailable,
        e504_gateway_timeout,
        e505_http_ver_not_supported,
        e506_variant_also_negotiates,
        e507_insufficent_storage,
        e508_loop_detected,
        e510_not_extended,
        e511_net_auth_required
    };

    request& req;

    response(request& reg);

    void send_header(
        code_type code, const char* media = nullptr,
        const size_t content_length = 0);
    void send(const std::string& str);
    void send(const char* str);
    void send(const char* str, const size_t size);
    void send_eol();
};

/*
 * A web page.
 */
using page_handler = std::function<bool(request&,int&)>;
struct page : public CivetHandler {
    std::string path;

    page_handler head;
    page_handler get;
    page_handler put;
    page_handler post;
    page_handler delete_;
    page_handler options;

    page();
    virtual ~page();

    void add();
    void remove();

private:
    web_server_ptr server_ref;

    bool handleHead(
        server_ptr serv, connection_ptr conn, int* status_code) override;
    bool handleGet(
        server_ptr serv, connection_ptr conn, int* status_code) override;
    bool handlePut(
        server_ptr serv, connection_ptr conn, int* status_code) override;
    bool handlePost(
        server_ptr serv, connection_ptr conn, int* status_code) override;
    bool handleDelete(
        server_ptr serv, connection_ptr conn, int* status_code) override;
    bool handleOptions(
        server_ptr serv, connection_ptr conn, int* status_code) override;
    bool dispatch(
        page_handler& req_handler, server_ptr serv, connection_ptr conn,
        int* status_code);
};

/*
 * A web socket.
 */
enum struct data_type {
    text,
    binary
};
using socket_handler = std::function<bool(request&)>;
using socket_consthandler = std::function<bool(constrequest&)>;
using socket_data_handler =
    std::function<bool(request&, int, data_type, const void*, size_t)>;
struct socket : public CivetWebSocketHandler {
    std::string path;

    socket_consthandler connect;
    socket_handler ready_state;
    socket_data_handler data;
    socket_consthandler close;

    socket();
    virtual ~socket();

    void add();
    void remove();

    ssize_t write(
        connection& conn, data_type type, const void* buffer, size_t len);
    ssize_t write(connection& conn, const char* text);
    ssize_t write(connection& conn, const std::string& text);

private:
    friend struct server;

    web_server_ptr server_ref;

    bool handleConnection(server_ptr serv, const_connection_ptr conn) override;
    void handleReadyState(server_ptr serv, connection_ptr conn) override;
    bool handleData(
        server_ptr serv, connection_ptr conn,
        int bits, char* data, size_t len) override;
    void handleClose(server_ptr serv, const_connection_ptr conn) override;

    bool dispatch(
        socket_handler& sock_handler, server_ptr serv, connection_ptr conn);
    bool dispatch(
        socket_consthandler& sock_handler, server_ptr serv,
        const_connection_ptr conn);
};

void start(const server_options& options);
void stop();

socket_ptr make_socket(const std::string& path);
void destroy_socket(socket_ptr sock);
}  // namespace web
}  // namespace cs

#endif /* CS_WEB_HPP */
