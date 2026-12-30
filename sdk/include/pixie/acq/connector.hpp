/* SPDX-License-Identifier: Apache-2.0 */

/*
 * Copyright 2026 XIA LLC, All rights reserved.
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

/** @file connector.hpp
 * @brief Defines a remote Signal Processor System connector
 */

#ifndef PIXIE_ACQ_CONNECTOR_H
#define PIXIE_ACQ_CONNECTOR_H

#include <pixie/eeprom.hpp>
#include <pixie/fixture.hpp>
#include <pixie/net.hpp>
#include <pixie/utils/string.hpp>

#include <cs/net-connect.hpp>
#include <cs/net-pool.hpp>

namespace xia {
namespace pixie {
namespace acq {
namespace connector {
/*
 * Size of a buffer in the pool
 */
static constexpr size_t buffer_size = 1024;

/*
 * ACQ Connector networking components keyed to the buffer size
 */
using buffer = cs::net::pool::buffer<buffer_size>;
using handle = cs::net::pool::buffer_handle<buffer_size>;
using queue = cs::net::pool::buffer_queue<buffer_size>;
using pool = cs::net::pool::buffer_pool<buffer_size>;
using receiver = cs::net::pool::receiver<buffer_size>;
using transmitter = cs::net::pool::transmitter<buffer_size>;
using address = cs::net::connect::address;
using buf_data = cs::net::connect::buf_data<buffer_size>;
using header = cs::net::connect::header;
using header_fifo = cs::net::connect::header_fifo;
using rx_framer = cs::net::connect::rx_framer<buffer_size>;
using tx_framer = cs::net::connect::tx_framer<buffer_size>;
using tx_send = cs::net::connect::tx_send<buffer_size>;

struct stats_type {
    std::atomic_size_t in_in;
    std::atomic_size_t in_cmd;
    std::atomic_size_t in_announce;
    std::atomic_size_t in_adc;
    std::atomic_size_t in_mca;
    std::atomic_size_t in_dropped;

    std::atomic_size_t lm_in_bytes;
    std::atomic_size_t lm_in_packets;
    std::atomic_size_t lm_out_bytes;
    std::atomic_size_t lm_out_buffers;
    std::atomic_size_t lm_overrun_bytes;
    std::atomic_size_t lm_overrun_buffers;

    stats_type();

    void reset();
    void reset_in();
    void reset_lm();
};

/*
 * Collect buffers from a port into a buffer
 */
template<typename T>
struct port_collector {
    std::string label;
    queue inq;
    size_t buffer_size;
    T buffer;
    address from;
    size_t payload_size;
    size_t payload_in;
    char state;

    size_t bufs_in;
    size_t data_in;
    size_t frames_out;
    size_t lost_end;
    size_t invalid_from;

    port_collector(std::string label, const size_t buffer_size);

    /*
     * Wait for the next frame. Return true if there is a timeout.
     */
    bool wait(size_t timeout = queue::wait_for_ever);

    /*
     * Poll the queue and return true if a buffer has
     * arrived.
     */
    bool poll();

    /*
     * Process a buffer
     */
    bool process(handle buf);

    /*
     * Reset the parser
     */
    void reset();
};

/*
 * MIB values, a key value pair.
 */
using mib_query = std::vector<std::string>;
using mib_value = std::pair<std::string, std::string>;
using mib_values = std::vector<mib_value>;

/*
 * Command response processing
 */
struct command_response {
    const format::json& resp;
    bool has_data;

    command_response(format::json& resp);

    bool successful() const;
    size_t version() const;
    std::string status() const;
    size_t tid() const;
    std::string cmd() const;
    uint64_t timestamp() const;
    size_t eventid() const;
    const format::json& data() const;
    std::string what() const;
};

struct connector : public fixture::assembly {
    using lock_type = std::recursive_mutex;
    using lock_guard = std::lock_guard<lock_type>;

    using rx_receive = cs::net::connect::rx_receive<buffer_size>;
    using frame_buffer_type = std::vector<uint8_t>;
    using frame_collector = port_collector<frame_buffer_type>;
    using string_collector = port_collector<std::string>;

    using mib_nodes = std::vector<std::string>;

    lock_type lock;

    /*
     * We need to move to the controller and channel feature sets. A
     * comma separated list.
     */
    std::string feature_sets;

    /*
     * Network connections
     */
    pool buffers;
    net::address caddr;
    net::socket csock;
    net::address laddr;
    net::socket lsock;

    /*
     * Configuration
     */
    std::string model;

    /*
     * Input
     */
    rx_receive in;

    /*
     * Output
     */
    tx_send out;
    tx_framer framer;

    /*
     * Announcements
     */
    size_t announce_port;
    string_collector announce_in;

    /*
     * Commands
     */
    lock_type cmd_lock;
    size_t cmd_port;
    string_collector cmd_in;
    size_t cmd_tid;
    queue cmdsendq;

    /*
     * Cached run task states
     */
    run::state run_state_cache;

    /*
     * ADC
     */
    size_t adc_port;
    frame_collector adc_in;

    /*
     * MCA
     */
    size_t mca_port;
    frame_collector mca_in;

    /*
     * List Mode
     */
    pixie::thread::thread lm_worker;
    std::atomic_bool lm_running;
    std::atomic_bool lm_finished;

    /*
     * MIB modes reflected here
     */
    mib_nodes mibs_ro;

    /*
     * Once a second
     */
    pixie::thread::thread once_a_sec;
    std::atomic_bool once_a_sec_running;

    /*
     * Network stats
     */
    net::statistics conn_stats;
    net::statistics_mib conn_stats_mib;
    net::statistics cmd_stats;
    net::statistics_mib cmd_stats_mib;
    net::statistics announce_stats;
    net::statistics_mib announce_stats_mib;
    net::statistics adc_stats;
    net::statistics_mib adc_stats_mib;
    net::statistics mca_stats;
    net::statistics_mib mca_stats_mib;
    net::statistics lm_stats;
    net::statistics lm_stats_last;
    net::statistics_mib lm_stats_mib;
    net::statistics lm_bytes_stats;
    net::statistics lm_bytes_stats_last;
    net::statistics_mib lm_bytes_stats_mib;
    net::statistics lm_overrun_stats;
    net::statistics_mib lm_overrun_stats_mib;
    net::statistics lm_overrun_bytes_stats;
    net::statistics_mib lm_overrun_bytes_stats_mib;
    net::statistics run_stats_stats;
    net::statistics_mib run_stats_stats_mib;
    net::statistics lm_psec_stats;
    net::statistics_mib lm_psec_stats_mib;
    net::statistics lm_bytes_psec_stats;
    net::statistics_mib lm_bytes_psec_stats_mib;

    connector(
        net::address caddr, net::address laddr,
        acq_controller& controller, std::string label);
    virtual ~connector();

    void open() override;
    void close() override;

    void initialize() override;
    void online() override;

    void forced_online() override;
    void forced_offline() override;
    void boot() override;
    void erase_parameters(param::parameter_set& params) override;
    void erase_values() override;
    void erase_channels() override;
    void init_parameters(param::parameter_set& params) override;
    void init_values() override;
    void init_assemblies() override;
    void init_channels() override;
    void validate_pars() override;
    void sync_hw() override;
    void sync_vars(const hw::sync_mode sync_mode_) override;

    /*
     * Run task management and status. Wait returns true for timeouts
     * and 0 msecs means wait forever
     */
    void run_start_count(
        const run::task_type task, const channel::range& range,
        const size_t count, const hw::seconds period) override;
    void run_start_duration(
        const run::task_type task, const channel::range& range,
        const hw::seconds duration, const hw::seconds period) override;
    bool run_active(const run::task_type task) override;
    bool run_active() override;
    bool run_active_remote(const run::task_type task);
    bool run_active_remote();
    bool run_active_local() override;
    bool run_wait(const run::task_type task, size_t msecs) override;
    void run_end(const run::task_type task) override;
    void run_end() override;
    void run_end_local() override;

    /*
     * Set the run states at boot
     */
    void run_state_boot();

    /*
     * Get the state of a task
     */
    void run_state(
        const run::task_type task, run::task_mode& mode,
        acq::channel::range& range, size_t& count, hw::seconds& duration,
        hw::seconds& period) override;

    /*
     * Set or clear a run task event handler
     */
    void run_set_event_handler(
        run::task_type task,
        run::task::event_handler handler) override;
    void run_clear_event_handler(run::task_type task) override;

    std::string log_label() const override;

    /*
     * EEPROM
     */
    void eeprom_reader(eeprom::eeprom& eeprom);
    void eeprom_parser(eeprom::eeprom& eeprom);

    /*
     * MIB
     */
    void get_mibs(const std::string& mib, mib_values& mibs);
    void get_mibs(const mib_query& query, mib_values& mibs);

    /*
     * Commands
     */
    size_t command_req(const char* cmd, const format::json& data);
    bool command_resp(format::json& resp);

    /*
     * Announcements
     */
    void process_announce(handle buf);
    void process_log(format::json& log);
    void process_event(format::json& event);
    void process_runstats(format::json& stats);

    /*
     * ADC
     */
    void process_adc(handle buf);

    /*
     * MCA
     */
    void process_mca(handle buf);

    /*
     * Event processors
     */
    void process_run_event(format::json& event);
    void process_param_event(format::json& event);

    /*
     * Configuration helpers
     */
    void config_mib_open();
    void config_mib_boot();
    void config_mib_hw_cfg();

    using mib_parse_func =
        std::function<void(const std::string&,const std::string&)>;
    void mib_parser(const mib_query& query, mib_parse_func func);

    /*
     * Parameter helpers
     */
    void fetch_value(const std::string& name, param::scope scope);
    void set_values(
        const std::string& name, param::scope scope, format::json& param);
    void set_value(format::json& param);
    void get_value(param::variable& par, format::json& param);

    /*
     * Runtask helpers
     */
    void fetch_runtask(run::task_type& task, run::task_mode& mode);

    /*
     * List Mode support
     */
    void lm_start(format::json& req);
    void lm_stop();
    void lm_reader();


    /*
     * Connection
     */
    void create_pool();
    bool connected();
    void connect_tcp();
    void connect_lm();
    void disconnect();
    void disconnect_lm();
    void connected_check();

    void rx_end();
    void rx_error(const std::string& error);

    void tcp_receiver();
    void tcp_input();

    uint64_t timestamp();

    /*
     * Variable events
     */
    void var_change_event(const param::variable& var, size_t offset);

    /*
     * MIB support
     */
    void clear_ro_mibs();
    void attach_stats_mibs();
    void detach_stats_mibs();

    /*
     * Once a second processors
     */
    void oas_lm_stats();
    void once_a_sec_processor();
};

using connector_ptr = std::shared_ptr<connector>;

template<typename T>
port_collector<T>::port_collector(
    std::string label_, const size_t buffer_size_)
    : label(label_), buffer_size(buffer_size_), bufs_in(0),
      frames_out(0), lost_end(0), invalid_from(0) {
    buffer.reserve(buffer_size);
    reset();
}

template<typename T>
bool port_collector<T>::wait(size_t timeout) {
    reset();
    while (true) {
        auto buf = inq.pop(timeout);
        if (!buf) {
            xia_log(log::warning) << "acq: connector: command: "
                                  << label << ": response timeout";
            return false;
        }
        auto done = process(buf);
        if (done) {
            return true;
        }
    }
}

template<typename T>
bool port_collector<T>::poll() {
    if (!inq) {
        return false;
    }
    return process(inq.pop());
}

template<typename T>
bool port_collector<T>::process(handle buf) {
    ++bufs_in;
    buf_data bd(buf);
    if (bd.is_first()) {
        if (state != 'f') {
            xia_log(log::warning) << "acq: connector: command: "
                                  << label << ": first without end";
            ++lost_end;
        }
        payload_size = bd.get_payload_size();
        buffer.resize(payload_size);
        from = bd;
        payload_in = 0;
        state = 'd';
    }
    if (bd != from) {
        xia_log(log::warning) << "acq: connector: command: "
                              << label << ": invalid from address";
        ++invalid_from;
        reset();
        return false;
    }
    if (state != 'd') {
        return false;
    }
    data_in += buf->level;
    std::memcpy(buffer.data() + payload_in, buf->at<char>(0), buf->level);
    payload_in += buf->level;
    if (bd.is_last()) {
        buffer.resize(payload_size);
        if (payload_in != payload_size || buffer.size() != payload_size) {
            xia_log(log::warning) << "acq: connector: command: "
                                  << label
                                  << ": invalid buffer levels for payload:"
                                  << " in=" << payload_in
                                  << " resp=" << buffer.size()
                                  << " payload-size=" << payload_size;
        }
        ++frames_out;
        data_in += payload_size;
        reset();
        return true;
    }
    return false;
}

template<typename T>
void port_collector<T>::reset() {
    from.invalidate();
    payload_size = 0;
    payload_in = 0;
    state = 'f';
}

}  // namespace connector
}  // namespace acq
}  // namespace pixie
}  // namespace xia

#endif  // PIXIE_ACQ_CONNECTOR_H
