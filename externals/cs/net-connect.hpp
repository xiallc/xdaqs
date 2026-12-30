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

#ifndef CS_NET_CONNECT_HPP
#define CS_NET_CONNECT_HPP

#include <atomic>
#include <functional>
#include <limits>
#include <sstream>
#include <vector>

#include <cs/net-pool.hpp>
#include <cs/thread.hpp>
#include <cs/unlock.hpp>

namespace cs {
namespace net {
namespace connect {

template<size_t Buffer_Size>
using buffer_handle = pool::buffer_handle<Buffer_Size>;
template<size_t Buffer_Size>
using buffer_queue = pool::buffer_queue<Buffer_Size>;
template<size_t Buffer_Size>
using buffer_pool = pool::buffer_pool<Buffer_Size>;

/*
 * Statistics
 */
struct statistics {
    std::atomic_size_t attach;
    std::atomic_size_t detach;
    std::atomic_size_t in;
    std::atomic_size_t out;
    std::atomic_size_t no_buffer;
    std::atomic_size_t dropped;
   statistics();
    ~statistics();
    statistics& operator=(const statistics& from);
    void clear();
    void delta(const statistics& current, const statistics& prev);
};

/*
 * Addresses are a protocol and an address on the protocol. The
 * address is a unique number, for example the session slot number.
 */
struct address {
    static constexpr size_t invalid = std::numeric_limits<size_t>::max();
    static constexpr size_t bcast = invalid >> 1;

    size_t proto;
    size_t addr;

    address();
    address(const address& from);
    address(const size_t proto, const size_t addr);
    address(const std::string& from);

    bool valid() const;

    void invalidate();

    void set_bcast();
    void set_proto_bcast();

    /*
     * Broadcasting is to all or to a protocol. You cannot send to a
     * session address on all protocols. You have no idea what the
     * session mix is across protocols.
     *
     * You can send all connections or all connections on a protocol.
     */
    bool is_bcast() const;
    bool is_unique() const;
    bool is_proto_bcast() const;

    address& operator=(const address& from);
    address& operator=(const std::string& from);
    bool operator==(const address& right) const;
    bool operator!=(const address& right) const;
    operator bool() const;

    bool match(const address to) const;

    std::string str() const;
};

using addresses = std::vector<address>;

/*
 * A fixed size address switch. The switch is sequential so you
 * need to provide locking.
 *
 * The switch can be configured to be:
 *  -  sessions by protocols
 *  -  sessions by rows, eg the rows are channels
 */
template<size_t Buffer_Size>
struct address_switch {
    using queue = buffer_queue<Buffer_Size>;

    using addr_switch = std::vector<addresses>;

    using config_handler = std::function<size_t(const size_t)>;
    using send_handler = std::function<void(const address&,queue&)>;

    send_handler sender;
    addr_switch addrs;

    statistics stats;

    address_switch();
    ~address_switch();

    /*
     * Configure the switch for all sessions on all protocols
     */
    void configure(const size_t size, config_handler config);
    /*
     * Configure the switch two have a number of rows that support a
     * number of addresses to match.
     */
    void configure(const size_t size, size_t num_addresses);

    void clear();

    void attach(const address& addr);
    void attach(const size_t num, const address& addr);
    void attach(
        const size_t num, const size_t slot, const address& addr);
    void detach(const address& addr);

    /*
     * Sending can be to broadcast addresses following the boardcast
     * rules for addresses and the switch still filters the sends.
     */
    void send(const address& to, queue& bufs);
    void send(const size_t row, queue& bufs);
};

/*
 * Buffer data is held in the user data field of a buffer and is used
 * to sequence together a payload with addressing details.
 *
 * The protocol field is the type of connection, ie web socket or
 * TCP. The address is the connection number and the port is the
 * framer data port.
 */
template<size_t Buffer_Size>
struct buf_data {
    using handle = buffer_handle<Buffer_Size>;

    using data_type = typename pool::buffer<Buffer_Size>::user_data_type;

    /*
     * Flags, tags for buffer sequences.
     */
    static constexpr size_t flags_bits = 8;
    static constexpr size_t flags_base = 0;
    static constexpr data_type flags_mask = (1ULL << flags_bits) - 1;
    static constexpr data_type buf_inuse = 1ULL << (flags_base + 0);
    static constexpr data_type buf_first = 1ULL << (flags_base + 1);
    static constexpr data_type buf_last = 1ULL << (flags_base + 2);

    /*
     * Buffer Count in sequence.
     */
    static constexpr size_t count_bits = 8;
    static constexpr size_t count_base = flags_base + flags_bits;
    static constexpr data_type count_mask = (1ULL << count_bits) - 1;

    /*
     * Protocol, all ones for broadcast.
     */
    static constexpr size_t proto_bits = 4;
    static constexpr size_t proto_base = count_base + count_bits;
    static constexpr data_type proto_mask = (1ULL << proto_bits) - 1;

    /*
     * Address, all ones for broadcast.
     */
    static constexpr size_t addr_bits = 6;
    static constexpr size_t addr_base = proto_base + proto_bits;
    static constexpr data_type addr_mask = (1ULL << addr_bits) - 1;

    /*
     * Comparsion operator mask, only the address part checked.
     */
    static constexpr data_type proto_addr_mask =
        (proto_mask << proto_base) | (addr_mask << addr_base);

    /*
     * Port, must be unique.
     */
    static constexpr size_t port_bits = 8;
    static constexpr size_t port_base = addr_base + addr_bits;
    static constexpr data_type port_mask = (1ULL << port_bits) - 1;

    /*
     * Payload size
     */
    static constexpr size_t payload_size_bits = 18;
    static constexpr data_type payload_size_base = port_base + port_bits;
    static constexpr data_type payload_size_mask =
        (1ULL << payload_size_bits) - 1;

    data_type& data;

    buf_data(handle buf);

    operator data_type() const;

    buf_data& operator=(handle& buf);
    buf_data& operator=(data_type data);

    bool operator==(const buf_data& other) const;
    bool operator!=(const buf_data& other) const;

    bool bcast_proto() const;
    bool bcast_addr() const;

    void set_proto(size_t proto);
    size_t get_proto() const;

    void set_addr(size_t addr);
    size_t get_addr() const;

    void set_port(size_t addr);
    size_t get_port() const;

    void set_data(size_t port, size_t payload_size, size_t count);

    void set_first();
    void set_last();

    void set_count(size_t count);
    size_t get_count() const;

    void set_payload_size(size_t size);
    size_t get_payload_size() const;

    operator address () const;
    buf_data& operator=(const address& from);
    bool operator==(const address& right);
    bool operator!=(const address& right);

    bool is_inuse() const;
    bool is_first() const;
    bool is_last() const;

    std::string output(bool show_port = false) const;
};

/*
 * A 32bit variant of a GFP header.
 */
struct header {
    /* Bytes in the header, data word and crc word */
    static constexpr size_t size = 8;
    static constexpr size_t data_word = 1;
    static constexpr size_t crc_word = 0;
    /* Bit map of the data word */
    static constexpr size_t payload_size_bits = 18;
    static constexpr size_t payload_size_base = 0;
    static constexpr size_t payload_size_mask = (1UL << payload_size_bits) - 1;
    static constexpr size_t port_bits = 8;
    static constexpr size_t port_base = payload_size_base + payload_size_bits;
    static constexpr size_t port_mask = (1UL << port_bits) - 1;
    static constexpr size_t flags_bits = 6;
    static constexpr size_t flags_base = port_base + port_bits;
    static constexpr size_t flags_mask = (1UL << flags_bits) - 1;

    union {
        uint8_t byte[size];
        uint32_t word[size / sizeof(uint32_t)];
    };

    header();

    uint32_t crc();
    void set_crc();
    uint32_t get_crc() const;

    uint32_t length() const;
    void set_length(size_t len);

    uint32_t port() const;
    void set_port(size_t port_);

    const void* data() const;
};

/*
 * A header FIFO to sync to the incoming byte stream
 */
struct header_fifo {
    header data;
    header_fifo();
    uint32_t get(size_t index);
    void insert(uint8_t byte);
};

/*
 * Receive framing
 */
template<size_t Buffer_Size>
struct rx_framer {
    using handle = buffer_handle<Buffer_Size>;
    using queue = buffer_queue<Buffer_Size>;
    using pool = buffer_pool<Buffer_Size>;
    using receiver = net::pool::receiver<Buffer_Size>;

    const address addr;

    queue inputq;
    receiver rx;

    char state;
    header_fifo fifo;
    size_t buf_count;
    size_t payload_size;
    size_t port;
    size_t size;
    size_t errors;

    statistics stats;

    bool trace;

    rx_framer(pool& buffers, const address addr = address());
    ~rx_framer();

    net::pool::action filter(
        handle& buf, net::ip::address& from, const ssize_t buffered,
        net::ip::timestamp& tmo);
};

/*
 * Transmit framing
 */
template<size_t Buffer_Size>
struct tx_framer {
    using queue = buffer_queue<Buffer_Size>;
    using pool = buffer_pool<Buffer_Size>;

    /*
     * Reserve this amount of data at the start of the first buffer.
     */
    size_t header_reserve;

    /*
     * Timeout on an empty buffer pool in milli-seconds
     */
    size_t buffers_timeout;

    statistics stats;

    tx_framer();
    ~tx_framer();

    /*
     * Frame the data as buffers to a queue. Return true if
     * framed else false.
     */
    template<typename T>
    bool output(
        pool& buffers, queue& outputq, const address& to, const size_t port,
        const T& data) {
        if (std::is_same<T, std::string>::value == true) {
            return
                output(buffers, outputq, to, port, data.c_str(), data.size());
        } else {
            return
                output(buffers, outputq, to, port, data.data(), data.size());
        }
    }
    template<typename T>
    bool output(
        pool& buffers, queue& outputq, const address& to, const size_t port,
        const T* data, const size_t size) {
        return output(
            buffers, outputq, to, port, static_cast<const void*>(data), size);
    }
    bool output(
        pool& buffers, queue& outputq, const address& to, const size_t port,
        const void* data, const size_t size);
};

/*
 * A common processor to run receivers and senders in a thread. The
 * worker thread waits to run and calls the worker.
 */
struct processor {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;
    using worker_handler = std::function<void()>;
    using event_handler = std::function<void()>;
    using error_handler = std::function<void(const std::string&)>;

    lock_type lock;
    thread::thread thread;
    sync::variable waiter;
    std::atomic_bool running;
    bool pending;

    worker_handler worker;

    event_handler onbegin;
    event_handler onend;
    error_handler onerror;

    processor();
    ~processor();

    /*
      Start and stop the worker thread. Wakes to be run.
    */
    void start(
        const std::string& label, size_t priority, size_t stack_size);
    void stop();

    /*
     * Run the worker
     */
    void run();

    void worker_body();
};

/*
 * A receive thread
 */
template<size_t Buffer_Size>
struct rx_receive {
    using queue = buffer_queue<Buffer_Size>;
    using pool = buffer_pool<Buffer_Size>;
    using receive_framer = rx_framer<Buffer_Size>;

    receive_framer framer;
    processor worker;

    statistics stats;

    rx_receive(pool& buffers, const address addr = address());
    ~rx_receive();

    void begin();
    void end();
};

/*
 * A send thread
 */
template<size_t Buffer_Size>
struct tx_send {
    using lock_type = std::mutex;
    using lock_guard = std::lock_guard<lock_type>;

    using queue = buffer_queue<Buffer_Size>;
    using transmitter = pool::transmitter<Buffer_Size>;

    queue outputq;
    transmitter tx;
    processor worker;

    statistics stats;

    tx_send();
    ~tx_send();

    void begin();
    void end();
};

inline address::address() {
    invalidate();
}

inline address::address(const address& from)
    : proto(from.proto), addr(from.addr) {}


inline address::address(const size_t proto_, const size_t addr_)
    : proto(proto_), addr(addr_) {}

inline bool address::valid() const {
    return proto != invalid && addr != invalid;
}

inline void address::invalidate() {
    proto = invalid;
    addr = invalid;
}

inline void address::set_bcast() {
    proto = bcast;
    addr = bcast;
}

inline void address::set_proto_bcast() {
    addr = bcast;
}

inline bool address::is_bcast() const {
    return proto == bcast;
}

inline bool address::is_unique() const {
    return proto != bcast && addr != bcast;
}

inline bool address::is_proto_bcast() const {
    return addr == bcast;
}

inline address& address::operator=(const address& from) {
    proto = from.proto;
    addr = from.addr;
    return *this;
}

inline bool address::operator==(const address& right) const {
    return proto == right.proto && addr == right.addr;
}

inline bool address::operator!=(const address& right) const {
    return !(*this == right);
}

inline address::operator bool() const {
    return valid();
}

inline bool address::match(const address to) const {
    return
        to.is_bcast() ||
        (to.proto == proto &&
         (to.is_proto_bcast() || to.addr == addr));
}

template<size_t Buffer_Size>
buf_data<Buffer_Size>::buf_data(handle buf) : data(buf->user_data) {
}

template<size_t Buffer_Size>
buf_data<Buffer_Size>::operator data_type() const {
    return data;
}

template<size_t Buffer_Size>
buf_data<Buffer_Size>& buf_data<Buffer_Size>::operator=(handle& rhs) {
    data = rhs->user_data;
    return *this;
}

template<size_t Buffer_Size>
buf_data<Buffer_Size>& buf_data<Buffer_Size>::operator=(data_type rhs) {
    data = rhs;
    return *this;
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::operator==(const buf_data& other) const {
    return
        (data & proto_addr_mask) == (other & proto_addr_mask);
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::operator!=(const buf_data& other) const {
    return !(*this == other);
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::bcast_proto() const {
    return (data & proto_mask) == proto_mask;
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::bcast_addr() const {
    return (data & addr_mask) == addr_mask;
}

template<size_t Buffer_Size>
void buf_data<Buffer_Size>::set_proto(size_t proto) {
    data &= ~(proto_mask << proto_base);
    data |= (proto & proto_mask) << proto_base;
}

template<size_t Buffer_Size>
size_t buf_data<Buffer_Size>::get_proto() const {
    return (data >> proto_base) & proto_mask;
}

template<size_t Buffer_Size>
void buf_data<Buffer_Size>::set_addr(size_t addr) {
    data &= ~(addr_mask << addr_base);
    data |= (addr & addr_mask) << addr_base;
}

template<size_t Buffer_Size>
size_t buf_data<Buffer_Size>::get_addr() const {
    return (data >> addr_base) & addr_mask;
}

template<size_t Buffer_Size>
void buf_data<Buffer_Size>::set_port(size_t addr) {
    data &= ~(port_mask << port_base);
    data |= (addr & port_mask) << port_base;
}

template<size_t Buffer_Size>
size_t buf_data<Buffer_Size>::get_port() const {
    return (data >> port_base) & port_mask;
}

template<size_t Buffer_Size>
void buf_data<Buffer_Size>::set_data(
    size_t port, size_t payload_size, size_t count) {
    if (data == 0) {
        data =
            ((count & count_mask) << count_base) |
            ((port & port_mask) << port_base) |
            ((payload_size & payload_size_mask) << payload_size_base) |
            buf_inuse;
    }
}

template<size_t Buffer_Size>
void buf_data<Buffer_Size>::set_first() {
    data |= buf_first;
}

template<size_t Buffer_Size>
void buf_data<Buffer_Size>::set_last() {
    data |= buf_last;
}

template<size_t Buffer_Size>
void buf_data<Buffer_Size>::set_count(size_t count) {
    data &= ~(count_mask << count_base);
    data |= (count & count_mask) << count_base;
}

template<size_t Buffer_Size>
size_t buf_data<Buffer_Size>::get_count() const {
    return (data >> count_base) & count_mask;
}

template<size_t Buffer_Size>
void buf_data<Buffer_Size>::set_payload_size(size_t size) {
    data &= ~(payload_size_mask << payload_size_base);
    data |= (size & payload_size_mask) << payload_size_base;
}

template<size_t Buffer_Size>
size_t buf_data<Buffer_Size>::get_payload_size() const {
    return (data >> payload_size_base) & payload_size_mask;
}

template<size_t Buffer_Size>
buf_data<Buffer_Size>::operator address () const {
    address addr;
    if (bcast_proto()) {
        addr.set_proto_bcast();
    } else {
        addr.proto = get_proto();
    }
    if (bcast_addr()) {
        addr.set_proto_bcast();
    } else {
        addr.addr = get_addr();
    }
    return addr;
}

template<size_t Buffer_Size>
buf_data<Buffer_Size>& buf_data<Buffer_Size>::operator=(const address& from) {
    if (from.valid()) {
        set_proto(from.is_bcast() ? proto_mask : from.proto);
        set_addr(from.is_proto_bcast() ? addr_mask : from.addr);
    }
    return *this;
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::operator==(const address& right) {
    /* handle bcast's at the point of test because you know the direction */
    return get_proto() == right.proto && get_addr() == right.addr;
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::operator!=(const address& right) {
    return !(*this == right);
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::is_inuse() const {
    return (data & buf_inuse) != 0;
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::is_first() const {
    return (data & buf_first) != 0;
}

template<size_t Buffer_Size>
bool buf_data<Buffer_Size>::is_last() const {
    return (data & buf_last) != 0;
}

template<size_t Buffer_Size>
std::string buf_data<Buffer_Size>::output(bool show_port) const {
    std::ostringstream oss;
    oss << get_proto() << '.' << get_addr();
    if (show_port) {
        oss << ':' << get_port();
    }
    return oss.str();
}

template<size_t Buffer_Size>
address_switch<Buffer_Size>::address_switch() {
}

template<size_t Buffer_Size>
address_switch<Buffer_Size>::~address_switch() {
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::configure(
    const size_t size, config_handler config) {
    addrs.clear();
    addrs.resize(size);
    for (size_t row = 0; row < size; ++row) {
        auto num_addresses = config(row);
        if (num_addresses != 0) {
            addrs[row].resize(num_addresses);
        }
    }
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::configure(
    const size_t size, size_t num_addresses) {
    addrs.clear();
    addrs.resize(size);
    for (auto& row : addrs) {
        row.resize(num_addresses);
    }
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::clear() {
    addrs.clear();
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::attach(const address& addr) {
    attach(addr.proto, addr.addr, addr);
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::attach(
    const size_t num, const address& addr) {
    if (addr.is_bcast() || addr.is_proto_bcast()) {
        std::ostringstream oss;
        oss << "cs: address switch: attach: invalid addr: " << addr;
        throw std::runtime_error(oss.str());
    }
    if (num >= addrs.size()) {
        std::ostringstream oss;
        oss << "cs: address switch: attach: invalid row number: " << num;
        throw std::runtime_error(oss.str());
    }
    auto& row = addrs[num];
    for (auto& col : row) {
        if (!col) {
            if (col == addr) {
                return;
            }
        }
    }
    for (auto& col : row) {
        if (!col) {
            ++stats.attach;
            col = addr;
            return;
        }
    }
    std::ostringstream oss;
    oss << "cs: address switch: attach: too many: row : " << num;
    throw std::runtime_error(oss.str());
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::attach(
    const size_t num, const size_t slot, const address& addr) {
    if (addr.is_bcast() || addr.is_proto_bcast()) {
        std::ostringstream oss;
        oss << "cs: address switch: attach: invalid addr: " << addr;
        throw std::runtime_error(oss.str());
    }
    if (num >= addrs.size()) {
        std::ostringstream oss;
        oss << "cs: address switch: attach: invalid number: " << num;
        throw std::runtime_error(oss.str());
    }
    auto& row = addrs[num];
    if (slot >= row.size()) {
        std::ostringstream oss;
        oss << "cs: address switch: attach: invalid slot: @" << this << ' '
            << num << '.' << slot << " (" << row.size() << ", "
            << addrs.size() << ')';
        throw std::runtime_error(oss.str());
    }
    if (row[slot]) {
        std::ostringstream oss;
        oss << "cs: address switch: slot insue: " << num << '.' << slot;
        throw std::runtime_error(oss.str());
    }
    ++stats.attach;
    row[slot] = addr;
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::detach(const address& addr) {
    for (auto& row : addrs) {
        for (auto& col : row) {
            if (col == addr) {
                ++stats.detach;
                col.invalidate();
            }
        }
    }
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::send(const address& to, queue& bufs) {
    if (sender) {
        for (auto& row : addrs) {
            for (auto addr : row) {
                if (addr) {
                    if (addr.match(to)) {
                        ++stats.out;
                        sender(to, bufs);
                        if (!bufs) {
                            /* If the buffers have been moved there no
                             * point carring on */
                            return;
                        }
                    }
                }
            }
        }
    }
    bufs.flush();
}

template<size_t Buffer_Size>
void address_switch<Buffer_Size>::send(const size_t row, queue& bufs) {
    if (row >= addrs.size()) {
        std::ostringstream oss;
        oss << "cs: address switch: attach: invalid row: " << row;
        throw std::runtime_error(oss.str());
    }
    if (sender) {
        for (auto addr : addrs[row]) {
            if (addr.valid()) {
                ++stats.out;
                sender(addr, bufs);
                if (!bufs) {
                    /* If the buffers have been moved there no
                     * point carring on */
                    return;
                }
            }
        }
    }
    bufs.flush();
}

inline header::header() {
    word[0] = word[1] = 0;
}

inline uint32_t header::get_crc() const {
    return word[crc_word];
}

inline uint32_t header::length() const {
    return (word[data_word] >> payload_size_base) & payload_size_mask;
}

inline void header::set_length(size_t len) {
    word[data_word] &= ~(payload_size_mask << payload_size_base);
    word[data_word] |= (len & payload_size_mask) << payload_size_base;
}

inline uint32_t header::port() const {
    return (word[data_word] >> port_base) & port_mask;
}

inline void header::set_port(size_t port_) {
    word[data_word] &= ~(port_mask << port_base);
    word[data_word] |= (port_ & port_mask) << port_base;
}

inline const void* header::data() const {
    return &byte[0];
}

static inline void copy_header(const header& hdr, uint8_t* dst) {
    const uint8_t* src = &hdr.byte[hdr.size - 1];
    for (size_t b = 0; b < hdr.size; ++b) {
        *dst++ = *src--;
    }
}

template<size_t Buffer_Size>
static inline void copy_header(
    const header& hdr, buffer_handle<Buffer_Size>& buf) {
    if (buf->remaining() >= hdr.size) {
        uint8_t* dst = buf->template level_at<uint8_t>();
        copy_header(hdr, dst);
        buf->level += hdr.size;
    }
}

template<size_t Buffer_Size>
rx_framer<Buffer_Size>::rx_framer(pool& pool_, const address addr_)
    : addr(addr_), rx(pool_, inputq), state('S'), buf_count(0),
      payload_size(0), port(0), size(0), errors(0), trace(false) {
    auto this_filter = [this](
        handle& buf, net::ip::address& from, const ssize_t buffered,
        net::ip::timestamp& tmo) {
        return filter(buf, from, buffered, tmo);
    };
    rx.attach(this_filter);
}

template<size_t Buffer_Size>
rx_framer<Buffer_Size>::~rx_framer() {
}

template<size_t Buffer_Size>
pool::action rx_framer<Buffer_Size>::filter(
    handle& buf, net::ip::address& from, const ssize_t buffered,
    net::ip::timestamp& tmo) {
    /* The filter is a frame header parser */
    const char* data = buf->template level_at<char>();
    const char* data_end = data + buffered;
    size_t data_len = buffered;
    auto action = cs::net::pool::action::cont;
    while (true) {
        buf_data bd(buf);
        switch (state) {
            default:
                state = 'S';
                /* fall through */
            case 'S':
                /* Synchronize: hunting for the header */
                while (state == 'S') {
                    fifo.insert(*data++);
                    uint32_t crc = fifo.data.crc();
                    if (crc == fifo.data.get_crc() &&
                        fifo.data.length() != 0) {
                        state = 'P';
                        size = 0;
                        buf_count = 0;
                        payload_size = fifo.data.length();
                        port = fifo.data.port();
                    }
                    if (data == data_end) {
                        /* Reject all buffered data */
                        tmo = 100; /* wait 100ms */
                        return cs::net::pool::action::restart;
                    }
                }
                break;
            case 'P':
                /* Payload: get the payload data */
                /* At the start of the payload? */
                if (bd.get_payload_size() == 0) {
                    bd.set_data(port, payload_size, buf_count);
                    ++buf_count;
                }
                bd = addr;
                if (size == 0) {
                    /* Remove the data before the payload */
                    data_len = data_end - data;
                    if (data_len != 0) {
                        const size_t offset =
                            data - buf->template at<char>(0);
                        buf->compact(offset, data_len);
                    }
                    /* Reset the level as the payload data is
                     * processing next */
                    buf->level = 0;
                    bd.set_first();
                }
                /* The buffered data may have this payload plus the
                 * next request. If there is more data than the
                 * payload split the remaining data out into a new
                 * buffer and push the current buffer. */
                size_t payload_piece;
                if (size + data_len <= payload_size) {
                    payload_piece = data_len;
                } else {
                    payload_piece = payload_size - size;
                }
                /* Add the payload peice to the payload in the buffer */
                buf->level += payload_piece;
                size += payload_piece;
                /* More payload to come? */
                if (size < payload_size) {
                    tmo = 100; /* wait 100ms */
                    return cs::net::pool::action::cont;
                }
                /* Any remaining data is for the next frame */
                const auto next_frame_data = data_len - payload_piece;
                bd.set_last();
                buf_count = 0;
                /* The payload is all that is left in the buffer */
                if (next_frame_data == 0) {
                    ++stats.in;
                    state = 'S';
                    size = 0;
                    tmo = 100; /* wait 100ms */
                    return cs::net::pool::action::output;
                }
                /* Split the remaining data into a new buffer and
                 * queue the last part of the payload to the output
                 * queue */
                auto next =
                    rx.unprotected_split(buf, buf->level, next_frame_data);
                rx.unprotected_push(buf);
                action = cs::net::pool::action::output;
                ++stats.in;
                buf = next;
                next.reset();
                buf->from = from;
                buf->level = 0;
                data = buf->template level_at<char>();
                data_end = data + next_frame_data;
                state = 'S';
                size = 0;
                break;
        }
    }
    return action;
}

template<size_t Buffer_Size>
tx_framer<Buffer_Size>::tx_framer()
    : header_reserve(0), buffers_timeout(0) {
}

template<size_t Buffer_Size>
tx_framer<Buffer_Size>::~tx_framer() {
}

template<size_t Buffer_Size>
bool tx_framer<Buffer_Size>::output(
    pool& buffers, queue& outputq, const address& to, const size_t port,
    const void* data, const size_t size) {
    const size_t payload_size = size + header_reserve;
    size_t remaining = payload_size;
    const uint8_t* out = reinterpret_cast<const uint8_t*>(data);
    size_t count = 0;
    while (remaining != 0) {
        auto buf = buffers.request(buffers_timeout);
        /*
         * If a timeout is set and there is a timeout return false and
         * account for the no buffer error.
         */
        if (!buf) {
            outputq.flush();
            ++stats.no_buffer;
            return false;
        }
        buf->reset();
        buf_data bd(buf);
        bd.set_data(port, payload_size, count);
        bd = to;
        if (count == 0) {
            bd.set_first();
            header hdr;
            hdr.set_length(size);
            hdr.set_port(port);
            hdr.set_crc();
            copy_header(hdr, buf);
            buf->level += header_reserve;
        }
        ++count;
        const size_t send = std::min(remaining, buf->remaining());
        std::memcpy(buf->level_at(), out, send);
        buf->level += send;
        out += send;
        remaining -= send;
        if (remaining == 0) {
            bd.set_last();
        }
        outputq.push_back(buf);
        ++stats.out;
    }
    return true;
}

template<size_t Buffer_Size>
rx_receive<Buffer_Size>::rx_receive(pool& buffers, const address addr)
    : framer(buffers, addr) {
    worker.worker = [this]() {
        framer.rx.worker();
    };
}

template<size_t Buffer_Size>
rx_receive<Buffer_Size>::~rx_receive() {
}

template<size_t Buffer_Size>
void rx_receive<Buffer_Size>::begin() {
    framer.rx.begin();
    worker.run();
    ++stats.attach;
}

template<size_t Buffer_Size>
void rx_receive<Buffer_Size>::end() {
    framer.rx.end();
    ++stats.detach;
}

template<size_t Buffer_Size>
tx_send<Buffer_Size>::tx_send() : tx(outputq) {
    worker.worker = [this]() {
        tx.worker(stats.out);
    };
}

template<size_t Buffer_Size>
tx_send<Buffer_Size>::~tx_send() {
}

template<size_t Buffer_Size>
void tx_send<Buffer_Size>::begin() {
    tx.begin();
    worker.run();
    ++stats.attach;
}

template<size_t Buffer_Size>
void tx_send<Buffer_Size>::end() {
    tx.end();
    ++stats.detach;
}
}  // namespace connect
}  // namespace net
}  // namespace cs

#endif /* CS_NET_CONNECT_HPP */
