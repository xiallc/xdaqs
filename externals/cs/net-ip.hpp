/*
 * Copyright (C) 2024-2026 Contemporary Software Pty Ltd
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

#ifndef CS_NET_HPP
#define CS_NET_HPP

#if defined(_WIN64) || defined(_WIN32)
#define CS_NET_WINDOWS 1
#endif

#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#if CS_NET_WINDOWS

#define _CRT_NONSTDC_NO_WARNINGS 1
#define _CRT_DECLARE_NONSTDC_NAMES 0
#define NOMINMAX 1
#define WIN32_LEAN_AND_MEAN 1

#include <winsock2.h>
#include <basetsd.h>

#undef read
#undef write

typedef SSIZE_T ssize_t;

#else /* CS_NET_WINDOWS */

#include <arpa/inet.h>
#include <netinet/in.h>
#include <netdb.h>
#include <sys/socket.h>

#endif /* CS_NET_WINDOWS */

#include <openssl/ssl.h>

namespace cs {
namespace net {
namespace ip {

#if CS_NET_WINDOWS
/* Automatic WSA Start up and clean up */
struct wsa_starter {
    wsa_starter();
    ~wsa_starter();
};
using wsa_starter_ptr = std::shared_ptr<wsa_starter>;
__declspec(dllexport) wsa_starter_ptr _stdcall make_wsa_starter();
static wsa_starter_ptr wsa_start = make_wsa_starter();
#endif /* CS_NET_WINDOWS */

using lock_type = std::mutex;
using lock_guard = std::lock_guard<lock_type>;

using random_data = std::vector<char>;
using ssl_type = SSL;
using ssl_ptr = ssl_type*;

enum connections {
    local,
    route,
    inet,
    inet6,
};

enum types {
    none,
    tcp,
    udp,
    raw,
};

enum options {
    so_debug,        /* get/set, bool */
    so_acceptconn,   /* get/set, bool */
    so_reuseaddr,    /* get/set, bool */
    so_reuseport,    /* get/set, bool */
    so_keepalive,    /* get/set, bool */
    so_dontroute,    /* get/set, bool */
    so_broadcast,    /* get/set, bool */
    so_linger,       /* get/set, int, seconds */
    so_oobinline,    /* get/set, bool */
    so_nosigpipe,    /* get/set, bool */
    so_timestamp,    /* get/set, bool */
    so_bintime,      /* get/set, bool */
    so_sndbuf,       /* get/set, int, bytes */
    so_rcvbuf,       /* get/set, int, bytes */
    so_sndlowat,     /* get/set, int, microseconds */
    so_rcvlowat,     /* get/set, int, microseconds */
    so_sndtimeo,     /* get/set, int, microseconds */
    so_rcvtimeo,     /* get/set, int, microseconds */
    so_error,        /* get, int, value */
    so_type          /* get, int, value */
};

enum tcp_options {
    tcp_nodelay,     /* get/set, bool */
    tcp_maxseg,      /* get/set, int, bytes */
    tcp_keepidle,    /* get/set, int, seconds */
    tcp_keepintvl,   /* get/set, int, seconds */
    tcp_keepcnt,     /* get/set, int, count */
    tcp_nopush       /* get/set, bool */
};

/*
 * Wait modes for the waiter
 */
enum struct mode {
    rd,
    wr,
    rdwr
};

using clock = std::chrono::steady_clock;
using timebase = std::chrono::milliseconds;
using timestamp = long;

/**
 * @brief Networking waiter with timeout.
 */
struct waiter {
    bool nonblocking;
    std::atomic_int fd;

    waiter();
    waiter(bool nonblocking);
    waiter(bool nonblocking, int fd);
    virtual ~waiter();

    bool is_open() const { return fd.load() != -1; }
    bool is_closed() const { return fd.load() == -1; }

    virtual void open(int fd);
    virtual void close();
    virtual bool wait(mode what, timestamp& timeout);
    virtual void wake();

    virtual void check();

    virtual void set_nonblocking();

    timestamp get_now() const;
    timestamp update_timeout(timestamp& timeout, timestamp& from) const;

    waiter& operator=(waiter&& from) noexcept;
};

using waiter_ptr = std::shared_ptr<waiter>;

/**
 * @brief A MAC address
 */
struct mac {
    using octet_type = uint8_t;
    static constexpr size_t size = 6;

private:
    octet_type octets[size];

public:
    mac(const mac& right);
    mac(const std::string& mac_str);
    mac(const char* mac_str);
    mac();

    void reset();

    void set(const std::string& mac_str);
    void set(const char* mac_str);
    std::string get() const;

    mac& operator=(const mac& right);
    mac& operator=(const std::string& mac_str);
    mac& operator=(const char* mac_str);

    bool operator==(const mac& right) const;
    bool operator==(const std::string& right) const;
    bool operator==(const char* right) const;
    bool operator!=(const mac& right) const;
    bool operator!=(const std::string& right) const;
    bool operator!=(const char* right) const;

    template<typename T>
    octet_type& operator[](const T index) {
        if (static_cast<size_t>(index) >= size) {
            throw std::runtime_error(
                "cs: net: mac: invalid index: " + std::to_string(index));
        }
        return octets[index];
    }

    template<typename T, typename I>
    T get(const I index) const {
        if (static_cast<size_t>(index) >= size) {
            throw std::runtime_error(
                "cs: net: mac: invalid index: " + std::to_string(index));
        }
        return static_cast<T>(octets[index]);
    }
};

/**
 * @brief An IP address
 */
struct address {
    /*
     * String format control
     */
    enum fmt_type {
        fmt_addr_port,
        fmt_addr,
        fmt_port
    };

    /*
     * Currently only IPv4
     */
    using addr_type = uint32_t;
    using port_type = uint16_t;

    /*
     * Invalid address and port values
     */
    static constexpr addr_type invalid_addr = 0;
    static constexpr port_type invalid_port = 0;

    /*
     * Valid is true if an address _or_ port is set.
     *
     * If getting the address it must not be zero.
     * If getting the port it must not be zero.
     */
    std::atomic_bool valid;

    /*
     * Address and port stored in Network byte order
     *  - access by methods to raise errors when invalid
     */
private:
    addr_type addr;
    port_type port;

public:
    address(const addr_type addr_host, port_type port_host = 0);
    address(const address& right);
    address(const std::string& host_colon_service);
    address(const char* host_colon_service);
    address();

    void reset();

    void set(const std::string& host_colon_service);
    void set(const char* host_colon_service);
    std::string get(fmt_type fmt = fmt_addr_port) const;

    /*
     * Host byte order
     */
    void set_addr(const std::string& host);
    void set_addr(const char* host);
    void set_addr(const addr_type addr_host);
    addr_type get_addr() const;
    std::string get_addr_str() const;

    void set_port(const std::string& port);
    void set_port(const char* port);
    void set_port(const port_type port_host);
    template<typename T> void set_port(const T port_host) {
        set_port(static_cast<port_type>(port_host));
    }
    port_type get_port() const;

    /*
     * Network byte order
     */
    void set_net_addr(const addr_type addr_net);
    addr_type get_net_addr() const;

    void set_net_port(const port_type port_net);
    port_type get_net_port() const;

    /*
     * Host byte order for address and port types
     */
    inline address& operator=(const address& right);
    inline address& operator=(const addr_type addr_host);
    inline address& operator=(const std::string& host_colon_port);
    inline address& operator=(const char* host_colon_port);
    inline address& operator=(const struct sockaddr_in& saddr);
    inline address& operator=(const struct in_addr& saddr);

    /*
     * Network byte order for address and port types
     */
    inline operator addr_type() const;
    inline operator port_type() const;
    operator struct sockaddr_in() const;
    operator struct in_addr () const;

    /*
     * Network and host byte orders are checked
     */
    bool operator==(const address& right) const;
    bool operator!=(const address& right) const;
    bool operator==(const addr_type right_host) const;
    bool operator!=(const addr_type right_host) const;
    bool operator==(const port_type right_host) const;
    bool operator!=(const port_type right_host) const;
    bool operator==(const struct sockaddr_in& saddr) const;

    /*
     * Octet of an address in network byte order
     */
    unsigned char operator[] (const int octet);

    /*
     * Address or port set?
     */
    inline bool has_address() const;
    inline bool has_port() const;
    /*
     * Checks. Raise an error if not true.
     */
    inline void valid_check() const;
    inline void address_check() const;
    inline void port_check() const;
};

/**
 * @brief A secure context for a socket
 */
struct secure_context {
    using context = SSL_CTX*;
    using protocol_type = std::string;
    using file_type = std::string;
    using secure_context_ptr = std::shared_ptr<secure_context>;

    lock_type lock;
    protocol_type protocol;
    context ctx;

    secure_context();
    secure_context(const secure_context&) = delete;
    ~secure_context();

    bool is_open();
    bool is_closed();
    void check();

    void open(const protocol_type protocol = "TLS");
    void close();

    void use_cert(const std::filesystem::path& cert, const file_type& type);
    void use_private_key(
        const std::filesystem::path& key, const file_type& type);

    ssl_ptr ssl_new(int fd);
    void ssl_delete(ssl_ptr ssl);
    void ssl_accept(ssl_ptr ssl);
    void ssl_connect(ssl_ptr ssl);

    /*
     * Read and write can be interleaved as a write may need a read to
     * deal with the protocol. It depends on the implementation.
     */
    ssize_t read(ssl_ptr ssl, void* buf, const size_t len, mode& out_mode);
    ssize_t write(ssl_ptr ssl, const void* buf, const size_t len,
                  mode& out_mode);


    secure_context& operator=(const secure_context&) = delete;

private:
    char error_str[512];
    void check_unprotected() const;
    int error_handler(ssl_ptr ssl, int ret_value, const char* text,
                       mode& out_mode);
    int get_file_type(const file_type& type);
    bool get_error_string();
};

using secure = secure_context::secure_context_ptr;

/*
 * Make a secure context
 */
secure make_secure();

/*
 * An SSL handle holds a reference to the secure context so
 * it cannot be deleted while an SSL handle exists.
 */
struct ssl_handle {
    ssl_ptr ssl;
    secure ctx;
    ssl_handle(secure ctx);
    ssl_handle();
    ~ssl_handle();
    bool has_context() const;
    bool is_secure() const;
    void check() const;
    void reset();
    void open(int fd);
    void close();
    void accept();
    void connect();
    ssize_t read(void* buf, const size_t len, mode& out_mode);
    ssize_t write(const void* buf, const size_t len, mode& out_mode);
    ssl_handle& operator=(const ssl_handle& from);
};

/**
 * @brief A socket
 */
struct socket {
    lock_type lock;
    lock_type tx_lock;
    lock_type rx_lock;

    /*
     * Connection data
     *
     * The local_addr is set when bind is called. The address may
     * wildcard the source address. The remote address is set for TCP
     * connection.
     */
    std::string label;
    connections connection;
    types type;
    address local_addr;
    address remote_addr;

    /*
     * All timeouts are in milliseconds
     */
    timestamp timeout;

    /*
     * Internal data
     */
    waiter_ptr wait;
    ssl_handle ssl;

    /*
     * Debug tracing
     */
    std::atomic_bool trace;

    socket(const std::string& label, secure ctx = secure());
    socket(const std::string& label, const int fd, secure ctx = secure());
    socket();
    virtual ~socket();

    virtual void set(const std::string& label);
    virtual void set(secure ctx);

    virtual void open(connections connection, types type);
    virtual void close();
    virtual void attach(const int fd);
    virtual int detach();
    virtual void wake();

    bool is_open();
    bool is_closed();
    bool has_secure_context();
    bool is_secure();

    int fd();

    /*
     * Connected connections (TCP)
     */
    virtual ssize_t read(void* buf, const size_t len, timestamp& timeout);
    template<typename T>
    ssize_t read(T* buf, const size_t len, timestamp& timeout_) {
        return read(reinterpret_cast<void*>(buf), len, timeout_);
    }
    template<typename T>
    ssize_t read(T* buf, const size_t len) {
        auto tmo = timeout;
        return read(reinterpret_cast<void*>(buf), len, tmo);
    }
    virtual ssize_t write(
        const void* buf, const size_t len, timestamp& timeout);
    template<typename T>
    ssize_t write(T* buf, const size_t len, timestamp& timeout_) {
        return write(reinterpret_cast<const void*>(buf), len, timeout_);
    }
    template<typename T>
    ssize_t write(T* buf, const size_t len) {
        auto tmo = timeout;
        return write(reinterpret_cast<const void*>(buf), len, tmo);
    }

    /*
     * Not connected connections (UDP)
     */
    virtual ssize_t read(
        address& from, void* buf, const size_t len, timestamp& timeout);
    template<typename T>
    ssize_t read(
        address& from, T* buf, const size_t len, timestamp& timeout_) {
        return read(from, reinterpret_cast<void*>(buf), len, timeout_);
    }
    template<typename T>
    ssize_t read(address& from, T* buf, const size_t len) {
        auto tmo = timeout;
        return read(from, reinterpret_cast<void*>(buf), len, tmo);
    }
    virtual ssize_t write(
        const address& to, const void* buf, const size_t len,
        timestamp& timeout);
    template<typename T>
    ssize_t write(
        const address& to, const T* buf, const size_t len,
        timestamp& timeout_) {
        return write(to, reinterpret_cast<const void*>(buf), len, timeout_);
    }
    template<typename T>
    ssize_t write(const address& to, const T* buf, const size_t len) {
        auto tmo = timeout;
        return write(to, reinterpret_cast<const void*>(buf), len, tmo);
    }

    virtual int accept(address& client);
    virtual void connect(const address& addr);
    virtual void bind(const address addr);
    virtual void listen(const int backlog);
    virtual void shutdown(const mode what = mode::rdwr);

    virtual void set_option(options option, bool state);
    virtual void set_option(options option, const int value);
    virtual void set_option(tcp_options option, bool state);
    virtual void set_option(tcp_options option, const int value);
    virtual void set_linger(bool state, int seconds = 0);
    virtual void get_option(options option, bool& state);
    virtual void get_option(options option, int& value);
    virtual void get_option(tcp_options option, bool& state);
    virtual void get_option(tcp_options option, int& value);
    virtual void get_linger(bool& state, int& seconds);

    virtual bool is_blocking() const;
    virtual bool is_nonblocking() const;

    socket& operator=(socket&& from) noexcept;

private:
    bool is_open_unprotected() const;
    int get_connection(connections connection);
    int get_type(types type);
    void raise_error(const char* msg);
};

inline address& address::operator=(const address& right) {
    valid = right.valid.load();
    addr = right.addr;
    port = right.port;
    return *this;
}

inline address& address::operator=(const addr_type addr_host) {
    set_addr(addr_host);
    return *this;
}

inline address& address::operator=(const std::string& host_colon_port) {
    set(host_colon_port);
    return *this;
}

inline address& address::operator=(const char* host_colon_port) {
    set(host_colon_port);
    return *this;
}

inline address& address::operator=(const struct sockaddr_in& saddr) {
    addr = saddr.sin_addr.s_addr;
    port = saddr.sin_port;
    valid = true;
    return *this;
}

inline address& address::operator=(const struct in_addr& saddr) {
    addr = saddr.s_addr;
    valid = true;
    return *this;
}

inline address::operator addr_type() const {
    address_check();
    return ntohl(addr);
}

inline address::operator port_type() const {
    valid_check();
    address_check();
    return ntohs(port);
}

inline bool address::has_address() const {
    return addr != 0;
}

inline bool address::has_port() const {
    return port != 0;
}

inline void address::valid_check() const {
    if (!valid.load()) {
        throw std::runtime_error("cs: net: address: not valid");
    }
}

inline void address::address_check() const {
}

inline void address::port_check() const {
    if (!has_port()) {
        throw std::runtime_error("cs: net: address: port not set");
    }
}

/*
 * Initialise the security system with some random data.
 */
void secure_init();

/*
 * Get the IP address of an interface
 */
address get_iface_address(const std::string& iface);

/*
 * Get the MAC address of an interface
 */
mac get_iface_mac(const std::string& iface);

/*
 * Get the MAC address of an address from the ARP cache
 */
mac get_arp_mac(const address& addr);
}  // namespace ip
}  // namespace net
}  // namespace cs

static inline std::ostream&
operator<<(std::ostream& out, const cs::net::ip::address& addr) {
    out << addr.get();
    return out;
}

static inline std::ostream&
operator<<(std::ostream& out, const cs::net::ip::mac& maddr) {
    out << maddr.get();
    return out;
}

#endif /* CS_NET_HPP */
