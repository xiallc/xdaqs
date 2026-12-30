/*
 * Copyright (C) 2024 Contemporary Software Pty Ltd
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

#ifndef CS_NET_POOL_HPP
#define CS_NET_POOL_HPP

#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <cs/net-ip.hpp>
#include <cs/pool.hpp>
#include <cs/unlock.hpp>

namespace cs {
namespace net {
namespace pool {

using lock_type = std::mutex;
using lock_guard = std::lock_guard<lock_type>;
using time_clock = std::chrono::steady_clock;
using time_point = std::chrono::time_point<time_clock>;

using data_type = uint8_t;
using data_ptr = data_type*;
using const_data_ptr = const data_ptr;

/*
 * A buffer of data
 */
template<size_t Size>
struct buffer {
    using buffer_type = std::array<data_type, Size>;
    using user_data_type = uint64_t;

    ip::address from;
    ip::address to;
    time_point timestamp;

    /*
     * User data to hold values and flags.
     */
    user_data_type user_data;

    /*
     * Data, used by the receiver and transmitter
     */
    size_t level;
    buffer_type data;

    buffer();
    buffer(const buffer&) = delete;
    ~buffer() = default;

    buffer& operator=(const buffer&) = delete;

    void reset();
    size_t remaining();
    bool empty() const;

    template<typename T = void> T* at(size_t offset);
    template<typename T = const void> T* at(size_t offset) const;
    template<typename T = void> T* level_at();
    template<typename T = const void> T* level_at() const;

    void compact(size_t length);
    void compact(size_t from, size_t length);
    void copy_data(const buffer& from, size_t offset, size_t length);
};

/*
 * The buffer handle, queue and pool
 */
template<size_t Size>
using buffer_type = cs::pool::object_type<buffer<Size>>;
template<size_t Size>
using buffer_handle = cs::pool::handle_type<buffer_type<Size>>;
template<size_t Size>
using buffer_queue = cs::pool::queue<buffer_type<Size>>;
template<size_t Size>
using buffer_pool = cs::pool::pool<buffer_type<Size>>;

/*
 * Worker actions returned from a filter
 */
enum struct action {
    cont,    /* continue the buffer for the hold period */
    output,  /* push the buffer to the output queue */
    restart  /* reset the buffer level */
};

/*
 * Receiver
 */
template<size_t Size>
struct receiver {
    using buf_handle = buffer_handle<Size>;
    using buf_queue = buffer_queue<Size>;
    using buf_pool = buffer_pool<Size>;

    /*
     * Read data with a handler. The lock is not held.
     */
    using read_handler =
        std::function<ssize_t(ip::address&, void*, const size_t,
                              ip::timestamp&)>;
    inline static const read_handler no_reader = read_handler(nullptr);
    /*
     * Filter the incoming data with a handler. The lock is held.
     */
    using filter_handler =
        std::function<action(buf_handle&, net::ip::address&, const ssize_t,
                             ip::timestamp&)>;
    inline static const filter_handler no_filter = filter_handler(nullptr);
    /*
     * Read data with a handler. The lock is not held.
     */
    using output_handler = std::function<void()>;
    inline static const output_handler no_output = output_handler(nullptr);

    lock_type lock;
    std::string label;
    ip::address local_addr;

    buf_pool& pool;
    buf_queue& outputq;

    /*
     * Read handler. Receive the data with this handler.
     */
    read_handler reader;

    /*
     * Filter handler. All received data is passed to the filter and
     * the lock is held when the handler is called.
     */
    filter_handler filter;

    /*
     * Output handler. Called if set when the output action is
     * returned by a filter. If there is no filter this handler will
     * not be called.
     */
    output_handler output;

    /*
     * Period to wait for a buffer to return to the pool
     */
    size_t pool_req_wait;

    /*
     * The hold_period is the period to wait for a buffer to fill. If
     * the hold timeout is reached and the buffer contains some data
     * it is pushed the output queue. Filters can play with the
     * timeout value and this hold period is only used as an initial
     * read timeout value. Setting the timeout to 0 in a filter will
     * block the read call until data arrives.
     */
    size_t hold_period;

    /*
     * If non-zero it is the reason for the receiver finishing
     */
    int error_num;

    size_t buffers;
    size_t bytes;

    bool trace;

    receiver(buf_pool& pool, buf_queue& outputq);
    ~receiver();

    bool is_running();
    bool has_finished();
    bool has_error();

    /*
     * Begin receiving.
     */
    void begin();

    /*
     * End receiving and finish processing.
     */
    void end();

    /*
     * Attach a reader, filter or output handler. Use nullptr to
     * detach.
     */
    void attach(read_handler reader);
    void attach(filter_handler filter);
    void attach(output_handler output);

    /*
     * The unprotected calls do not touch the lock and assume it is
     * held.
     */

    /*
     * Requst a buffer and initialise it.
     */
    void unprotected_request(receiver::buf_handle& buf);

    /*
     * Reset a buffer.
     */
    void unprotected_reset(buf_handle& buf);
    void unprotected_push(buf_handle& buf);
    void unprotected_purge(buf_handle& buf);
    buf_handle unprotected_split(
        buf_handle& buf, size_t offset, size_t length);

    /*
     * Input data processing. Call holding the lock.
     */
    void input(
        net::ip::address& from, buf_handle& buf, const ssize_t buffered,
        ip::timestamp& timeout);

    /*
     * Receive a buffer of data.
     */
    void receive(
        net::ip::address& from, buf_handle& buf, const void* buffer,
        const size_t size, ip::timestamp& timeout);

    /*
     * The worker. Call as the body of a thread. It will only return
     * if running is set to false and the timeout is not 0, an error
     * or the reader closes (which returns an error).
     */
    void worker(const size_t read_buf_size = 1024);

private:
    std::atomic_bool running;
    std::atomic_bool finished;
};

/*
 * Transmitter
 */
template<size_t Size>
struct transmitter {
    using buf_handle = buffer_handle<Size>;
    using buf_queue = buffer_queue<Size>;
    using buf_pool = buffer_pool<Size>;

    /*
     * Write data with a handler. The lock is not held.
     */
    using write_handler =
        std::function<ssize_t(ip::address&, const void*, const size_t,
                              ip::timestamp&)>;

    std::string label;

    buf_queue& inputq;

    /*
     * Write handler. Write the data with this handler.
     */
    write_handler writer;

    /*
     * Period to wait for a buffer to return to the pool
     */
    size_t pool_req_wait;

    /*
     * Period of time to wait when sending
     */
    size_t send_wait_period;

    size_t buffers;
    size_t bytes;

    transmitter(buf_queue& inputq);
    ~transmitter();

    bool is_running();
    bool has_finished();

    /*
     * Begin transmission
     */
    void begin();

    /*
     * End the transmitter and finish processing.
     */
    void end();

    /*
     * Attach a writer handler.
     */
    void attach(write_handler writer);

    /*
     * The worker. Call as the body of a thread. It will only return
     * if running is set to false and the timeout is not 0, an error
     * or the writer closes (which returns an error).
     */
  void worker(std::atomic_size_t& out_stat);

private:
    std::atomic_bool running;
    std::atomic_bool finished;

    /*
     * Output data processing. Call holding the lock.
     */
    void output(buf_handle& buf);
};

template<size_t Size>
buffer<Size>::buffer() : user_data(0), level(0) {
}

template<size_t Size>
void buffer<Size>::reset() {
    from.reset();
    to.reset();
    timestamp = std::chrono::steady_clock::now();
    user_data = 0;
    level = 0;
}

template<size_t Size>
size_t buffer<Size>::remaining() {
    if (level >= data.size()) {
        return 0;
    }
    return data.size() - level;
}

template<size_t Size>
bool buffer<Size>::empty() const {
    return level == 0;
}

template<size_t Size>
template<typename T> T* buffer<Size>::at(size_t offset) {
    if (offset >= Size) {
        throw std::invalid_argument(
            "cs: net: pool: buffer: invalid offset: " + std::to_string(offset));
    }
    return reinterpret_cast<T*>(&data[offset]);
}

template<size_t Size>
template<typename T> T* buffer<Size>::at(size_t offset) const {
    if (offset >= Size) {
        throw std::invalid_argument(
            "cs: net: pool: buffer: invalid offset: " + std::to_string(offset));
    }
    return reinterpret_cast<T*>(&data[offset]);
}

template<size_t Size>
template<typename T> T* buffer<Size>::level_at() {
    return at<T>(level);
}

template<size_t Size>
template<typename T> T* buffer<Size>::level_at() const {
    return at<T>(level);
}

template<size_t Size>
void buffer<Size>::compact(size_t length) {
    compact(level, length);
}

template<size_t Size>
void buffer<Size>::compact(size_t from, size_t length) {
    if (length > Size) {
        throw std::invalid_argument(
            "cs: net: pool: buffer: compact: invalid value: length=" +
            std::to_string(length));
    }
    if (from + length > Size) {
        throw std::invalid_argument(
            "cs: net: pool: buffer: compact: invalid value: from=" +
            std::to_string(from) + " length=" + std::to_string(length));
    }
    level = length;
    if (from > 0) {
        std::memmove(at(0), at(from), length);
    }
}

template<size_t Size>
void buffer<Size>::copy_data(
    const buffer<Size>& from, size_t offset, size_t length) {
    if (offset + length > Size) {
        throw std::invalid_argument(
            "cs: net: pool: buffer: copy-data: invalid value: offset=" +
            std::to_string(offset) + " length=" + std::to_string(length));
    }
    if (level + length > Size) {
        throw std::invalid_argument(
            "cs: net: pool: buffer: copy-data: invalid value: length=" +
            std::to_string(length));
    }
    std::memcpy(at(0), from.at(offset), length);
    level = length;
}

template<size_t Size>
receiver<Size>::receiver(
  receiver<Size>::buf_pool& pool_, receiver<Size>::buf_queue& outputq_)
    : pool(pool_), outputq(outputq_), pool_req_wait(buf_pool::wait_for_ever),
      hold_period(0), error_num(0), buffers(0), bytes(0), trace(false),
      running(false), finished(false) {
}

template<size_t Size>
receiver<Size>::~receiver() {
    end();
}

template<size_t Size>
bool receiver<Size>::is_running() {
    lock_guard guard(lock);
    return running;
}

template<size_t Size>
bool receiver<Size>::has_finished() {
    lock_guard guard(lock);
    return finished;
}

template<size_t Size>
bool receiver<Size>::has_error() {
    lock_guard guard(lock);
    return error_num != 0;
}

template<size_t Size>
void receiver<Size>::begin() {
    /* non-blocking */
    if (!running && reader) {
        finished = false;
        running = true;
    }
}

template<size_t Size>
void receiver<Size>::end() {
    /* non-blocking */
    if (running) {
        running = false;
        while (!finished) {
            pool.wake();
            using namespace std::chrono_literals;
            std::this_thread::sleep_for(20ms);
        }
    }
}

template<size_t Size>
void receiver<Size>::attach(read_handler reader_) {
    lock_guard guard(lock);
    reader = reader_;
}

template<size_t Size>
void receiver<Size>::attach(filter_handler filter_) {
    lock_guard guard(lock);
    filter = filter_;
}

template<size_t Size>
void receiver<Size>::attach(output_handler output_) {
    lock_guard guard(lock);
    output = output_;
}

template<size_t Size>
void receiver<Size>::unprotected_request(receiver::buf_handle& buf) {
    /*
     * Request a buffer from the pool and wait the request wait period
     * if the pool is empty.
     */
    buf = pool.request(pool_req_wait);
    if (buf) {
        unprotected_reset(buf);
    }
}

template<size_t Size>
void receiver<Size>::unprotected_reset(receiver::buf_handle& buf) {
    buf->reset();
    buf->to = local_addr;
}

template<size_t Size>
void receiver<Size>::unprotected_push(receiver::buf_handle& buf) {
    if (buf) {
        if (!buf->empty()) {
            ++buffers;
            outputq.push_back(buf);
        }
        buf.reset();
    }
}

template<size_t Size>
void receiver<Size>::unprotected_purge(receiver::buf_handle& buf) {
    unprotected_push(buf);
    buf.reset();
}

template<size_t Size>
typename receiver<Size>::buf_handle
receiver<Size>::unprotected_split(
    receiver<Size>::buf_handle& buf, size_t offset, size_t length) {
    buf_handle next;
    unprotected_request(next);
    next->copy_data(*buf, offset, length);
    return next;
}

template<size_t Size>
void receiver<Size>::input(
    net::ip::address& from, buf_handle& buf, const ssize_t buffered,
    ip::timestamp& timeout) {
    if (buffered <= 0) {
        return;
    }
    /* If the data is from a different host place this buffered data
     * in a new (next) buffer. The previous from address owns the
     * buffered data from origin to the buffer's level. */
    if (!buf->from.valid) {
        buf->from = from;
    } else {
        if (buf->from != from) {
            auto next =
                unprotected_split(buf, buf->level, buffered);
            unprotected_push(buf);
            buf = next;
            buf->from = from;
        }
    }
    bool do_output = false;
    if (filter) {
        auto act = filter(buf, from, buffered, timeout);
        switch (act) {
            case action::cont:
            default:
                break;
            case action::output:
                do_output = true;
                break;
            case action::restart:
                unprotected_reset(buf);
                break;
        }
    } else {
        buf->level += buffered;
    }
    if (do_output || buf->remaining() == 0) {
        unprotected_push(buf);
        buf.reset();
        if (output) {
            output();
        }
    }
}

template<size_t Size>
void receiver<Size>::receive(
    net::ip::address& from, buf_handle& buf, const void* buffer,
    const size_t size, ip::timestamp& timeout) {
    /* Not sure about this. It is not using a clean conversion */
    const data_type* src = (const data_type*) buffer;
    size_t rx_remaining = size;
    lock_guard guard(lock);
    bytes += size;
    while (rx_remaining > 0) {
        if (!buf) {
            unprotected_request(buf);
        }
        const size_t buf_remaining = buf->remaining();
        const ssize_t buffered =
            buf_remaining < rx_remaining ? buf_remaining : rx_remaining;
        std::memcpy(buf->level_at(), src, buffered);
        src += buffered;
        rx_remaining -= buffered;
        input(from, buf, buffered, timeout);
    }
}

template<size_t Size>
void receiver<Size>::worker(const size_t ) {
    lock_guard guard(lock);
    if (running && !reader) {
        running = false;
    }
    try {
        buf_handle buf;
        while (running.load()) {
            net::ip::timestamp timeout = hold_period;
            /*
             * Receive data until the complete conditions have been met.
             */
            unprotected_request(buf);
            while (buf) {
                net::ip::address from;
                ssize_t buffered;
                {
                    mutex::unlock_guard uguard(lock);
                    /* Using the buffer is a single copy */
                    buffered = reader(
                        from, buf->level_at(), buf->remaining(), timeout);
                }
                if (buffered > 0) {
                    bytes += buffered;
                    input(from, buf, buffered, timeout);
                } else if (buffered == 0) {
                    running = false;
                } else {
                    switch (errno) {
                        case ETIMEDOUT:
                            if (hold_period != 0) {
                                unprotected_push(buf);
                            }
                            break;
                        default:
                            error_num = errno;
                            running = false;
                            break;
                    }
                }
                if (!running) {
                    unprotected_purge(buf);
                }
            }
        }
    } catch (...) {
        finished = true;
        throw;
    }
    finished = true;
}

template<size_t Size>
transmitter<Size>::transmitter(transmitter<Size>::buf_queue& inputq_)
    : inputq(inputq_), buffers(0), bytes(0),
      running(false), finished(false) {
}

template<size_t Size>
transmitter<Size>::~transmitter() {
    end();
}

template<size_t Size>
bool transmitter<Size>::is_running() {
    return running.load();
}

template<size_t Size>
bool transmitter<Size>::has_finished() {
    return finished.load();
}

template<size_t Size>
void transmitter<Size>::begin() {
    /* non-blocking */
    if (!running && writer) {
        running = true;
        finished = false;
    }
}

template<size_t Size>
void transmitter<Size>::end() {
    /* non-blocking */
    if (running) {
        running = false;
        while (!finished) {
            inputq.wake();
            using namespace std::chrono_literals;
            std::this_thread::sleep_for(20ms);
        }
    }
}

template<size_t Size>
void transmitter<Size>::attach(write_handler writer_) {
    writer = writer_;
}

template<size_t Size>
void transmitter<Size>::output(buf_handle& buf) {
    if (!buf && !writer) {
        return;
    }
    auto size = buf->level;
    auto offset = 0;
    while (size != 0) {
        net::ip::timestamp timeout = send_wait_period;
        ssize_t sent = writer(buf->to, buf->at(offset), size, timeout);
        if (sent <= 0) {
            running = false;
            break;
        }
        size -= sent;
    }
}

template<size_t Size>
void transmitter<Size>::worker(std::atomic_size_t& out_stat) {
    if (running && !writer) {
        running = false;
    }
    try {
        while (running.load()) {
            buf_handle buf = inputq.pop(250);
            if (!running) {
                break;
            }
            if (buf) {
                ++out_stat;
                output(buf);
            }
        }
    } catch (...) {
        finished = true;
        throw;
    }
    finished = true;
}
}  // namespace pool
}  // namespace net
}  // namespace cs

#endif /* CS_NET_POOL_HPP */
