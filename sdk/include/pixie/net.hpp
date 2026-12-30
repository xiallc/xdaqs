/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2025 XIA LLC, All rights reserved.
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

/** @file net.hpp
 * @brief Networking classes.
 */

#ifndef PIXIE_NET_H
#define PIXIE_NET_H

#include <pixie/mib.hpp>

#include <cs/net-connect.hpp>
#include <cs/net-ip.hpp>
#include <cs/net-pool.hpp>

namespace xia {
namespace pixie {
namespace net {
using namespace cs::net::ip;
namespace connect {
using namespace cs::net::connect;
} // connect
namespace pool {
using namespace cs::net::pool;
} // pool

using statistics = connect::statistics;

/*
 * Stats with MIBs
 */
struct statistics_mib {
    struct have_mib {
        bool attach;
        bool detach;
        bool in;
        bool out;
        bool no_buffer;
        bool dropped;
    };
    static constexpr have_mib have_all = {
        true, true, true, true, true, true
    };
    static constexpr have_mib have_attach_detach = {
        true, true, false, false, false, false
    };
    static constexpr have_mib have_in = {
        false, false, true, false, false, false
    };
    static constexpr have_mib have_in_no_buffer = {
        false, false, true, false, true, false
    };
    static constexpr have_mib have_in_dropped = {
        false, false, true, false, false, true
    };
    static constexpr have_mib have_in_out = {
        false, false, true, true, false, false
    };
    static constexpr have_mib have_in_out_no_buffer = {
        false, false, true, true, true, false
    };
    static constexpr have_mib have_in_out_dropped = {
        false, false, true, true, false, true
    };
    statistics& stats;
    mib::read_write_nodes<std::atomic_size_t> mibs;
    statistics_mib(
        statistics& stats, const std::string& base,
        const have_mib& has = have_all);
    statistics_mib(statistics& stats);
    ~statistics_mib();
    void attach(const std::string& base, const have_mib& has = have_all);
    void detach();
    void enable();
    void disable();
};

template<size_t Size>
struct pool_mib {
    using buffer_pool = net::pool::buffer_pool<Size>;
    buffer_pool& pool;
    mib::node number;
    mib::node level;
    mib::node low;
    pool_mib(buffer_pool& pool, const std::string& base);
    pool_mib(buffer_pool& pool);
    ~pool_mib();
    void attach(const std::string& base);
    void clear();
    void enable();
    void disable();
};

template<size_t Size>
struct queue_mib {
    using buffer_queue = net::pool::buffer_queue<Size>;
    buffer_queue& queue;
    mib::node level;
    queue_mib(buffer_queue& queue, const std::string& base);
    queue_mib(buffer_queue& queue);
    ~queue_mib();
    void attach(const std::string& base);
    void clear();
    void enable();
    void disable();
};

template<size_t Size>
pool_mib<Size>::pool_mib(buffer_pool& pool_, const std::string& base)
    : pool(pool_) {
    attach(base);
}

template<size_t Size>
pool_mib<Size>::pool_mib(buffer_pool& pool_)
    : pool(pool_) {
}

template<size_t Size>
pool_mib<Size>::~pool_mib() {
    clear();
}

template<size_t Size>
void pool_mib<Size>::attach(const std::string& base) {
    mib::add_ro_int(base + ".number", pool.number);
    mib::add(base + ".level", mib::type::uinteger);
    mib::add(base + ".low", mib::type::uinteger);
    number = mib::find(base + ".number");
    level = mib::find(base + ".level");
    mib::event_func level_handler = [this](
        mib::event evt, mib::type , mib::data_type& data) {
        if (evt == mib::event::get) {
            data.set(pool.count());
        }
    };
    level.set_event_func(mib::event::get, level_handler);
    low = mib::find(base + ".low");
    mib::event_func low_handler = [this](
        mib::event evt, mib::type , mib::data_type& data) {
        if (evt == mib::event::get) {
            data.set(pool.low());
        }
    };
    low.set_event_func(mib::event::get, low_handler);
}

template<size_t Size>
void pool_mib<Size>::clear() {
    mib::remove_if(number);
    mib::remove_if(level);
    mib::remove_if(low);
}

template<size_t Size>
void pool_mib<Size>::enable() {
    number.enable();
    level.enable();
    low.enable();
}

template<size_t Size>
void pool_mib<Size>::disable() {
    number.disable();
    level.disable();
    low.disable();
}

template<size_t Size>
queue_mib<Size>::queue_mib(buffer_queue& queue_, const std::string& base)
    : queue(queue_) {
    attach(base);
}

template<size_t Size>
queue_mib<Size>::queue_mib(buffer_queue& queue_)
    : queue(queue_) {
}

template<size_t Size>
queue_mib<Size>::~queue_mib() {
    clear();
}

template<size_t Size>
void queue_mib<Size>::attach(const std::string& base) {
    mib::add(base + ".queue", mib::type::uinteger);
    level = mib::find(base + ".queue");
    mib::event_func handler = [this](
        mib::event evt, mib::type , mib::data_type& data) {
        if (evt == mib::event::get) {
            data.set(queue.count());
        }
    };
}

template<size_t Size>
void queue_mib<Size>::clear() {
    mib::remove_if(level);
}

template<size_t Size>
void queue_mib<Size>::enable() {
    level.enable();
}

template<size_t Size>
void queue_mib<Size>::disable() {
    level.disable();
}
} // net
} // pixie
} // xia

#endif // PIXIE_NET_H
