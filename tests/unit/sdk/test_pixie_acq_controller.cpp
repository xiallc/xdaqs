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

/** @file test_pixie_acq.cpp
 * @brief Provides test coverage for ACQ.
 */

#include <doctest/doctest.h>

#include <pixie/hw.hpp>
#include <pixie/run.hpp>
#include <pixie/system.hpp>
#include <pixie/utils/io.hpp>

#include <pixie/acq/db/db04.hpp>
#include <pixie/acq/db/mb.hpp>
#include <pixie/acq/controller.hpp>

namespace test{
namespace acq {
using eeprom_addr = unsigned long;
using eeprom_data = std::vector<std::string>;
using eeprom_tag_data = std::map<std::string, const eeprom_data&>;

static constexpr size_t eeprom_block_size = 128;

static const eeprom_data rev_h_db04x2 = {
    "00000000 5b 9c f5 a5 f2 ff 0b e1-07 00 00 0c 11 0d 42 0e ................",
    "00000010 02 0f 00 28 04 01 ff ff-ff ff ff ff ff ff ff ff ................",
    "00000020 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000030 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000040 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000050 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000060 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000070 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
};

static const eeprom_data db04_eeprom = {
    "00000000 b4 f0 42 94 f2 ff 0b e1-07 00 00 0c 11 0d 42 0e ................",
    "00000010 02 0f 00 28 04 01 28 04-02 28 04 03 28 04 04 ff ................",
    "00000020 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000030 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000040 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000050 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000060 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
    "00000070 ff ff ff ff ff ff ff ff-ff ff ff ff ff ff ff ff ................",
};

static const eeprom_tag_data eeproms = {
    { "H:DB04", db04_eeprom },
    { "H:DB04x2", rev_h_db04x2 },
};

static const char* sysconfig_db04 =
    "fixture:\n"
    "  db:\n"
    "    id:\n"
    "      defaults:\n"
    "        limits: &lmits-defaults\n"
    "          max_adc_trace_length: 8192\n"
    "          large_histogram_length: 32768\n"
    "          small_histogram_length: 16384\n"
    "          max_large_num_baselines: 3640\n"
    "          max_small_num_baselines: 1927\n"
    "      4:\n"
    "        label: DB04\n"
    "        channels: 8\n"
    "        adcs: 4\n"
    "        adc_bits: 14\n"
    "        adc_msps: 250\n"
    "        adc_clk_div: 2\n"
    "        limits: *lmits-defaults\n"
    "  DB04:\n"
    "    adc:\n"
    "      has:\n"
    "        self-test: false\n"
    "        test-mode: false\n"
    "        bitslip: false\n"
    "        test:\n"
    "          sweet-spot: false\n"
    "          pattern-check: false\n"
    "          channel-swap: false\n"
    "      default:\n"
    "        inverted:\n"
    "          0: false\n"
    "          1: false\n"
    "          2: false\n"
    "          3: false\n"
    "          4: false\n"
    "          5: false\n"
    "          6: false\n"
    "          7: false\n"
    "      bitslip:\n"
    "        bits: 16\n"
    "      swap:\n"
    "        enable: false\n"
    "      test:\n"
    "        mode:\n"
    "          +FS: true\n"
    "          -FS: true\n"
    "          checkerboard: true\n"
    "          midscale: false\n"
    "          one-zero: true\n"
    "  dac:\n"
    "      has:\n"
    "        offset: false\n"
    "      settle-period: 250\n";

static const char* sysconfig_acq_buffers =
    "acq:\n"
    "  ctrl:\n"
    "    list_mode:\n"
    "      max-events: 32768\n"
    "      buffers: 200\n"
    "      poll-period: 2000  # usec\n"
    "    adc:\n"
    "      max-trace-length: 8192\n"
    "      buffers: 50\n"
    "      poll-period: 2000  # usec\n"
    "    mca:\n"
    "      max-bins: 32768\n"
    "      buffers: 200\n"
    "      poll-period: 2000  # usec\n"
    "    stats:\n"
    "      buffers: 200\n"
    "      poll-period: 1000000  # usec\n"
    "      end-delay: 250000 # usec\n";

static const char* sysconfig_hw =
    "hw:\n"
    "  cfg:\n"
    "    asm:\n"
    "      count: 1\n";

struct test_task {
    static constexpr size_t prio = 50;
    static constexpr size_t stack_size = 16 * 1024;
    static constexpr size_t wait_period = 2000; /* usecs */

    xia::pixie::run::task task;

    std::string test;

    std::atomic_size_t events;
    std::atomic_size_t start;
    std::atomic_size_t end;
    std::atomic_size_t wake;
    std::atomic_size_t timer;
    std::atomic_size_t invalid;

    test_task(const char* name, xia::pixie::run::task_type type);
    ~test_task();

    void clear();

    void create();
    void destroy();

    xia::pixie::run::signal task_body(xia::pixie::run::event event);
};

struct task_runners {
    std::atomic_size_t end_timeouts;

    test_task adc_traces;
    test_task mca;
    test_task list_mode;

    task_runners();
    ~task_runners();

    void clear_counts();

    void create();
    void destroy();

    void start_count(
        const xia::pixie::run::task_type task,
        const xia::pixie::acq::channel::range& range, const size_t count,
        const xia::pixie::hw::seconds period);
    void start_duration(
        const xia::pixie::run::task_type task,
        const xia::pixie::acq::channel::range& range,
        const xia::pixie::hw::seconds duration,
        const xia::pixie::hw::seconds period);
    bool active(const xia::pixie::run::task_type task);
    bool wait(const xia::pixie::run::task_type task, size_t msecs);
    void end(const xia::pixie::run::task_type task);
    bool active();
    void end();

    void set_event_handler(
        xia::pixie::run::task_type task,
        xia::pixie::run::task::event_handler handler);

    bool pass() const;

    xia::pixie::run::task& find_task(const xia::pixie::run::task_type task);
};

struct test_mb : public xia::pixie::acq::db::mb {

    xia::pixie::acq::fippi::device fippi;
    task_runners runners;

    test_mb(acq_controller& controller);
    virtual ~test_mb();

    void open() override;
    void close() override;
    void initialize() override;
    void online() override;
    void boot() override;
    void init_values() override;
    void erase_channels() override;
    void init_assemblies() override;
    void init_channels() override;
    void validate_pars() override;
    void sync_hw() override;
    void sync_vars(const xia::pixie::hw::sync_mode sync_mode) override;

    void run_start_count(
        const xia::pixie::run::task_type task,
        const xia::pixie::acq::channel::range& range,
        const size_t count, const xia::pixie::hw::seconds period) override;
    void run_start_duration(
        const xia::pixie::run::task_type task,
        const xia::pixie::acq::channel::range& range,
        const xia::pixie::hw::seconds duration,
        const xia::pixie::hw::seconds period) override;
    bool run_active(const xia::pixie::run::task_type task) override;
    bool run_wait(const xia::pixie::run::task_type task, size_t msecs) override;
    void run_end(const xia::pixie::run::task_type task) override;
    bool run_active() override;
    bool run_active_local() override;
    void run_end() override;
    void run_end_local() override;

    void run_set_event_handler(
        xia::pixie::run::task_type task,
        xia::pixie::run::task::event_handler handler) override;

    /*
     * FIPPI handlers
     */
    xia::pixie::hw::word fippi_reg_name_read(xia::pixie::acq::fippi::reg_name reg);
    void fippi_reg_name_write(
        xia::pixie::acq::fippi::reg_name reg, xia::pixie::hw::word val);
    xia::pixie::acq::fippi::word fippi_reg_read(int reg);
    void fippi_reg_write(int reg, xia::pixie::acq::fippi::word val);
    xia::pixie::hw::word fippi_spi_bus_read(int bus, xia::pixie::hw::word addr);
    void fippi_spi_bus_write(int bus, xia::pixie::hw::word addr, xia::pixie::hw::word val);
    xia::pixie::acq::fippi::word fippi_adc_bitslip_read(int reg);
    void fippi_adc_bitslip_write(int reg, xia::pixie::acq::fippi::word val);
};

struct test_db04 : public xia::pixie::acq::db::db04 {
    test_mb& mb;
    test_db04(
        test_mb& mb, xia::pixie::acq::fippi::device& fippi,
        const xia::pixie::fixture::db_config& config);
    virtual ~test_db04();
    virtual void init_channels() override;
};

struct test_db04_channel : public xia::pixie::acq::db::db04_channel {
    test_db04_channel(
        xia::pixie::acq::channel::channel& chan, test_db04& board,
        const xia::pixie::fixture::asm_config& config_);
    virtual ~test_db04_channel();
};

struct controller_guard {
    const int id;
    xia::pixie::acq::controller::controller_ptr ctrl;
    controller_guard(int device_id);
    ~controller_guard();
};

template<typename T>
static T get_value(const std::string& opt, int base = 10) {
    T value = 0;
    try {
        value = T(std::stoul(opt, nullptr, base));
    } catch (std::invalid_argument& ) {
        throw std::runtime_error("invalid number: " + opt);
    } catch (std::out_of_range& ) {
        throw std::runtime_error("number out of range: " + opt);
    }
    return value;
}

void eeprom_tag_reader(
    const std::string& tag, xia::pixie::eeprom::eeprom& eeprom) {
    eeprom.clear();
    eeprom.data.resize(eeprom_block_size);
    auto edi = eeproms.find(tag);
    if (edi != std::end(eeproms)) {
        for (auto& s : std::get<1>(*edi)) {
            xia::util::string::strings ss;
            xia::util::string::split(ss, s);
            if (ss.size() != 17) {
                throw std::runtime_error("invalid EEPROM format");
            }
            eeprom_addr a = get_value<eeprom_addr>(ss[0], 16);
            if ((a + 16) > eeprom.data.size()) {
                throw std::runtime_error("invalid EEPROM address: " + ss[0]);
            }
            for (int b = 0; b < 7; ++b) {
                eeprom.data[a + b] = get_value<uint8_t>(ss[b + 1], 16);
            }
            xia::util::string::strings ss7_8;
            xia::util::string::split(ss7_8, ss[8], '-');
            if (ss7_8.size() != 2) {
                throw std::runtime_error("invalid EEPROM format");
            }
            eeprom.data[a + 7] = get_value<uint8_t>(ss7_8[0], 16);
            eeprom.data[a + 8] = get_value<uint8_t>(ss7_8[1], 16);
            for (int b = 9; b < 16; ++b) {
                eeprom.data[a + b] = get_value<uint8_t>(ss[b], 16);
            }
        }
        if (false) {
            auto writer = [](const std::string& s) {
                std::cout << "[EEPROM] " << s << std::endl;
            };
            xia::util::io::memdump(
                eeprom.data.data(), eeprom.data.size(), writer);
        }
    }
}

void mb_eeprom_reader(xia::pixie::eeprom::eeprom& eeprom) {
    eeprom_tag_reader("H:DB04x2", eeprom);
}

test_task::test_task(const char* name, xia::pixie::run::task_type type)
    : task(name, type) {
    clear();
    task.set_wait_period(wait_period);
    task.body = [&self = *this](xia::pixie::run::event event) {
        return self.task_body(event);
    };
}

test_task::~test_task() {
}

void test_task::clear() {
    events = 0;
    start = 0;
    end = 0;
    wake = 0;
    timer = 0;
    invalid = 0;
}

void test_task::create() {
    task.create(prio, stack_size);
}

void test_task::destroy() {
    task.destroy();
}

xia::pixie::run::signal test_task::task_body(xia::pixie::run::event event) {
    ++events;
    switch (event) {
        case xia::pixie::run::event::start:
            ++start;
            break;
        case xia::pixie::run::event::end:
            ++end;
            break;
        case xia::pixie::run::event::wake:
            ++wake;
            break;
        case xia::pixie::run::event::timer:
            ++timer;
            break;
        default:
            ++invalid;
            break;
    }
    xia::pixie::run::signal signal = xia::pixie::run::signal::cont;
    if (test == "nothing") {
        /* do nothing */
    } else if (test == "next") {
        if (event == xia::pixie::run::event::wake ||
            event == xia::pixie::run::event::timer) {
            task.next();
        }
    } else if (test == "next-timer") {
        if (event == xia::pixie::run::event::timer) {
            task.next();
        }
    } else if (test == "next-pause-at-5") {
        if (event == xia::pixie::run::event::wake) {
            task.next();
            if (task.get_counter() == 5) {
                signal = xia::pixie::run::signal::pause;
            }
        }
    }
    return signal;
}

task_runners::task_runners()
    : adc_traces("adc_traces", xia::pixie::run::adc_traces),
      mca("mca", xia::pixie::run::histograms),
      list_mode("list_mode", xia::pixie::run::list_mode) {
    clear_counts();
}

task_runners::~task_runners() {
}

void task_runners::clear_counts() {
    end_timeouts = 0;
    adc_traces.clear();
    mca.clear();
    list_mode.clear();
}

void task_runners::create() {
    adc_traces.create();
    mca.create();
    list_mode.create();
}

void task_runners::destroy() {
    list_mode.destroy();
    mca.destroy();
    adc_traces.destroy();
}

void task_runners::start_count(
    const xia::pixie::run::task_type task,
    const xia::pixie::acq::channel::range& , const size_t count,
    const xia::pixie::hw::seconds period) {
    find_task(task).start_count(count, period);
}

void task_runners::start_duration(
    const xia::pixie::run::task_type task,
    const xia::pixie::acq::channel::range& ,
    const xia::pixie::hw::seconds duration,
    const xia::pixie::hw::seconds period) {
    find_task(task).start_duration(duration, period);
}

bool task_runners::active(const xia::pixie::run::task_type task) {
    return find_task(task).active();
}

bool task_runners::wait(const xia::pixie::run::task_type task, size_t msecs) {
    return find_task(task).wait(msecs);
}

void task_runners::end(const xia::pixie::run::task_type task) {
    if (find_task(task).end(1000)) {
        end_timeouts.fetch_add(1);
    }
}

bool task_runners::active() {
    return
        adc_traces.task.active() ||
        mca.task.active() ||
        list_mode.task.active();
}

void task_runners::end() {
    end(xia::pixie::run::adc_traces);
    end(xia::pixie::run::histograms);
    end(xia::pixie::run::list_mode);
}

void task_runners::set_event_handler(
    xia::pixie::run::task_type task,
    xia::pixie::run::task::event_handler handler) {
    find_task(task).events = handler;
}

bool task_runners::pass() const {
    return end_timeouts.load() == 0;
}

xia::pixie::run::task& task_runners::find_task(
    const xia::pixie::run::task_type task) {
    switch (task) {
        case xia::pixie::run::adc_traces:
            return adc_traces.task;
        case xia::pixie::run::histograms:
            return mca.task;
        case xia::pixie::run::list_mode:
            return list_mode.task;
        default:
            break;
    }
    throw std::runtime_error(
        "test: runner: find-task: task not found: " +
        xia::pixie::run::task_label(task));
}

test_mb::test_mb(acq_controller& controller_)
    : xia::pixie::acq::db::mb(controller_, "test"), fippi(0, 0, 16) {
    fippi.reg_name_reader = [&self = *this](
        xia::pixie::acq::fippi::reg_name reg) {
        return self.fippi_reg_name_read(reg);;
    };
    fippi.reg_name_writer = [&self = *this](
        xia::pixie::acq::fippi::reg_name reg, xia::pixie::hw::word val) {
        self.fippi_reg_name_write(reg, val);
    };
    fippi.reg_reader = [&self = *this](int reg) {
        return self.fippi_reg_read(reg);
    };
    fippi.reg_writer = [&self = *this](
        int reg, xia::pixie::acq::fippi::word val) {
        self.fippi_reg_write(reg, val);
    };
    fippi.spi_reader = [&self = *this](
        int bus, xia::pixie::hw::word addr) {
        return self.fippi_spi_bus_read(bus, addr);
    };
    fippi.spi_writer = [&self = *this](
        int bus, xia::pixie::hw::word addr, xia::pixie::hw::word val) {
        self.fippi_spi_bus_write(bus, addr, val);
    };
    fippi.adc_bitslip_reader = [&self = *this](
        int reg) {
        return self.fippi_adc_bitslip_read(reg);
    };
    fippi.adc_bitslip_writer = [&self = *this](
        int reg, xia::pixie::acq::fippi::word val) {
        self.fippi_adc_bitslip_write(reg, val);
    };
}

test_mb::~test_mb() {
}

void test_mb::open() {
    xia::pixie::acq::db::mb::open();
}

void test_mb::close() {
    xia::pixie::acq::db::mb::close();
}

void test_mb::initialize() {
    xia::pixie::acq::db::mb::initialize();
}

void test_mb::online() {
    xia::pixie::acq::db::mb::online();
}

void test_mb::boot() {
    runners.create();
    xia::pixie::acq::db::mb::boot();
}

void test_mb::init_values() {
    xia::pixie::acq::db::mb::init_values();
}

void test_mb::erase_channels() {
    xia::pixie::acq::db::mb::erase_channels();
}

void test_mb::init_assemblies() {
    for (auto& db_assembly : controller.eeprom.dbs) {
        auto assem_fixture =
            std::make_shared<test_db04>(*this, fippi, db_assembly);
        subassemblies.push_back(assem_fixture);
    }
    xia::pixie::acq::db::mb::init_assemblies();
}

void test_mb::init_channels() {
    xia::pixie::acq::db::mb::init_channels();
}

void test_mb::validate_pars() {
    xia::pixie::acq::db::mb::validate_pars();
}

void test_mb::sync_hw() {
    xia::pixie::acq::db::mb::sync_hw();
}

void test_mb::sync_vars(const xia::pixie::hw::sync_mode mode)  {
    xia::pixie::acq::db::mb::sync_vars(mode);
}

void test_mb::run_start_count(
    const xia::pixie::run::task_type task,
    const xia::pixie::acq::channel::range& range,
    const size_t count, const xia::pixie::hw::seconds period) {
    runners.start_count(task, range, count, period);
}

void test_mb::run_start_duration(
    const xia::pixie::run::task_type task,
    const xia::pixie::acq::channel::range& range,
    const xia::pixie::hw::seconds duration,
    const xia::pixie::hw::seconds period) {
    runners.start_duration(task, range, duration, period);
}

bool test_mb::run_active(const xia::pixie::run::task_type task) {
    return runners.active(task);
}

bool test_mb::run_wait(const xia::pixie::run::task_type task, size_t msecs) {
    return runners.wait(task, msecs);
}

void test_mb::run_end(const xia::pixie::run::task_type task) {
    runners.end(task);
}

bool test_mb::run_active() {
    return runners.active();
}

bool test_mb::run_active_local() {
    return runners.active();
}

void test_mb::run_end() {
    runners.end();
}

void test_mb::run_end_local() {
    runners.end();
}

void test_mb::run_set_event_handler(
    xia::pixie::run::task_type task,
    xia::pixie::run::task::event_handler handler) {
    runners.set_event_handler(task, handler);
}

xia::pixie::hw::word test_mb::fippi_reg_name_read(
    xia::pixie::acq::fippi::reg_name ) {
    return 0;
}

void test_mb::fippi_reg_name_write(
    xia::pixie::acq::fippi::reg_name , xia::pixie::hw::word ) {
}

xia::pixie::acq::fippi::word test_mb::fippi_reg_read(int ) {
    return 0;
}

void test_mb::fippi_reg_write(int , xia::pixie::acq::fippi::word ) {
}

xia::pixie::hw::word test_mb::fippi_spi_bus_read(int , xia::pixie::hw::word ) {
    return 0;
}

void test_mb::fippi_spi_bus_write(
    int , xia::pixie::hw::word , xia::pixie::hw::word ) {
}

xia::pixie::acq::fippi::word test_mb::fippi_adc_bitslip_read(int ) {
    return 0;
}

void test_mb::fippi_adc_bitslip_write(int , xia::pixie::acq::fippi::word ) {
}

test_db04::test_db04(
    test_mb& mb_, xia::pixie::acq::fippi::device& fippi_,
    const xia::pixie::fixture::db_config& config_)
    : xia::pixie::acq::db::db04(mb_.controller, fippi_, config_), mb(mb_) {
}

test_db04::~test_db04() {
}

void test_db04::init_channels() {
    init_db_channels<test_db04_channel>(*this);
    db::init_channels();
}

test_db04_channel::test_db04_channel(
    xia::pixie::acq::channel::channel& chan, test_db04& board,
    const xia::pixie::fixture::asm_config& config_)
    : xia::pixie::acq::db::db04_channel(chan, board, config_) {
}

test_db04_channel::~test_db04_channel() {
}

controller_guard::controller_guard(int device_id) : id(device_id) {
    /*
     * Get the controller for this id. It should not exist so the user
     * count should be 0. If it is not 0 it is an error. A non-zero
     * use count inidcate the destroy call failed.
     */
    long use_count = 0;
    try {
        auto ct = xia::pixie::acq::controller::get(id);
        use_count = ct.use_count();
    } catch(...) {
    }
    if (use_count != 0) {
        std::ostringstream oss;
        oss << "controller guard found existing controller: " << id
            << ": use-count=" << use_count;
        throw std::runtime_error(oss.str());
    }
    xia::mib::destroy();
    xia::pixie::system::config::destroy();
    xia::pixie::system::config::load_overlay(sysconfig_hw);
    xia::pixie::system::config::load_overlay(sysconfig_db04);
    xia::pixie::system::config::load_overlay(sysconfig_acq_buffers);
    ctrl = xia::pixie::acq::controller::make(0, 0, id);
    xia::pixie::acq::controller::attach(ctrl);
}

controller_guard::~controller_guard() {
    xia::pixie::acq::controller::detach(ctrl);
    xia::pixie::system::config::destroy();
    xia::mib::destroy();
}

auto make_test_mb = [](xia::pixie::acq::controller::controller& controller) {
    return std::make_shared<test_mb>(controller);
};

void controller_setup(xia::pixie::acq::controller::controller& controller) {
    controller.eeprom.reader = mb_eeprom_reader;
    controller.make_fixtures = make_test_mb;
}

test_mb& controller_get_mb(xia::pixie::acq::controller::controller& controller) {
    return *reinterpret_cast<test_mb*>(controller.fixtures.get());
}

bool run_time_check(size_t time_msecs, size_t target_time_msecs) {
    /* The run time can be less than the computer time as the run can
     * start part way through the wait period, or slightly more due to
     * cumulative wake loop execution overhead.
     */
    const auto wait_period_msecs = test_task::wait_period / 1000;
    return
        (time_msecs >= (target_time_msecs - wait_period_msecs)) &&
        (time_msecs <= (target_time_msecs + (wait_period_msecs * 15)));
}
} /* acq */
} /* test */

TEST_SUITE("xia::pixie::acq::controller") {
    TEST_CASE("seconds to count") {
        CHECK(xia::pixie::hw::seconds_to_count_usecs(0, 1000) == 0);
        CHECK(xia::pixie::hw::seconds_to_count_usecs(xia::pixie::hw::forever, 1000) == 0);
        CHECK(xia::pixie::hw::seconds_to_count_usecs(1.0, 0) == 0);
        CHECK(xia::pixie::hw::seconds_to_count_usecs(1.0, 1000) == 1000);
        CHECK(xia::pixie::hw::seconds_to_count_usecs(0.030, 2000) == 15);
    }
    TEST_CASE("make/destroy") {
        test::acq::controller_guard cguard(0);
    }
    TEST_CASE("get") {
        CHECK_THROWS_WITH_AS(
            xia::pixie::acq::controller::get(),
            "controller: get: number not found: -1",
            xia::mib::error);
        CHECK_THROWS_WITH_AS(
            xia::pixie::acq::controller::get(0),
            "controller: 0: get: number not found: 0",
            xia::mib::error);
        CHECK_THROWS_WITH_AS(
            xia::pixie::acq::controller::get(12),
            "controller: 12: get: number not found: 12",
            xia::mib::error);
        test::acq::controller_guard cguard(0);
        CHECK(xia::pixie::acq::controller::get());
        CHECK(xia::pixie::acq::controller::get(0));
    }
    TEST_CASE("open without fixtures") {
        test::acq::controller_guard cguard(0);
        auto ctrl = xia::pixie::acq::controller::get();
        CHECK(ctrl);
        CHECK(ctrl->present());
        CHECK(!ctrl->hardware_accessible());
        CHECK(!ctrl->opened());
        CHECK(!ctrl->online());
        CHECK_THROWS_WITH_AS(
            ctrl->open(),
            "controller: 0.0: controller has no means to make fixtures",
            xia::mib::error);
        CHECK_NOTHROW(ctrl->close());
        CHECK_THROWS_WITH_AS(
            ctrl->boot(),
            "controller: 0.0: controller not open",
            xia::mib::error);
        CHECK(ctrl->run_active() == false);
        CHECK_THROWS_WITH_AS(
            ctrl->run_wait(xia::pixie::run::task_type::histograms, 100),
            "controller: 0.0: controller is not online",
            xia::mib::error);
        CHECK_THROWS_WITH_AS(
            ctrl->run_end(xia::pixie::run::task_type::histograms),
            "controller: 0.0: controller is not online",
            xia::mib::error);
    }
    TEST_CASE("boot") {
        test::acq::controller_guard cguard(0);
        auto ctrl = xia::pixie::acq::controller::get();
        /* 3, 2 held here in guard and ctrl and one in the controllers container */
        CHECK(ctrl.use_count() == 3);
        if (ctrl) {
            test::acq::controller_setup(*ctrl);
            CHECK_NOTHROW(ctrl->open());
            CHECK_NOTHROW(ctrl->boot());
            CHECK_NOTHROW(ctrl->close());
        }
    }
    TEST_CASE("counting run task") {
        test::acq::controller_guard cguard(0);
        auto ctrl = xia::pixie::acq::controller::get();
        CHECK(ctrl.use_count() == 3);
        if (ctrl) {
            test::acq::controller_setup(*ctrl);
            CHECK_NOTHROW(ctrl->open());
            CHECK_NOTHROW(ctrl->boot());
            CHECK(ctrl->fixtures.get() != nullptr);
            if (ctrl->opened()) {
                xia::pixie::acq::channel::range channels;
                auto& mb = test::acq::controller_get_mb(*ctrl);
                /* do nothing */
                mb.runners.adc_traces.test = "nothing";
                CHECK(ctrl->run_active() == false);
                CHECK_NOTHROW(
                    ctrl->run_start_count(xia::pixie::run::adc_traces, channels, 10));
                CHECK(ctrl->run_active() == true);
                xia::pixie::hw::wait(100000);
                CHECK(ctrl->run_active() == true);
                CHECK(mb.runners.adc_traces.events >= 20);
                CHECK(mb.runners.adc_traces.start == 1);
                CHECK(mb.runners.adc_traces.end == 0);
                CHECK(mb.runners.adc_traces.wake >= 19);
                CHECK(mb.runners.adc_traces.timer == 0);
                CHECK(mb.runners.adc_traces.invalid == 0);
                CHECK_NOTHROW(ctrl->run_end(xia::pixie::run::adc_traces));
                CHECK(ctrl->run_active() == false);
                CHECK(test::acq::run_time_check(
                          mb.runners.adc_traces.task.run_time.msecs(), 100));
                CHECK(mb.runners.end_timeouts == 0);
                /* count */
                mb.runners.clear_counts();
                mb.runners.adc_traces.test = "next";
                CHECK_NOTHROW(
                    ctrl->run_start_count(
                        xia::pixie::run::adc_traces, channels, 10));
                CHECK(ctrl->run_active() == true);
                xia::pixie::hw::wait(100000);
                CHECK(ctrl->run_active() == false);
                CHECK(mb.runners.adc_traces.events == 12);
                CHECK(mb.runners.adc_traces.start == 1);
                CHECK(mb.runners.adc_traces.end == 1);
                CHECK(mb.runners.adc_traces.wake == 10);
                CHECK(mb.runners.adc_traces.timer == 0);
                CHECK(mb.runners.adc_traces.invalid == 0);
                CHECK(
                    test::acq::run_time_check(
                        mb.runners.adc_traces.task.run_time.msecs(), 10 * 2));
                /* count pausing at 5 then wake */
                mb.runners.clear_counts();
                mb.runners.adc_traces.test = "next-pause-at-5";
                CHECK_NOTHROW(
                    ctrl->run_start_count(
                        xia::pixie::run::adc_traces, channels, 10));
                CHECK(ctrl->run_active() == true);
                xia::pixie::hw::wait(100000);
                CHECK(ctrl->run_active() == true);
                CHECK(mb.runners.adc_traces.events == 6);
                CHECK(mb.runners.adc_traces.start == 1);
                CHECK(mb.runners.adc_traces.end == 0);
                CHECK(mb.runners.adc_traces.wake == 5);
                CHECK(mb.runners.adc_traces.timer == 0);
                CHECK(mb.runners.adc_traces.invalid == 0);
                mb.runners.adc_traces.task.wake();
                xia::pixie::hw::wait(100000);
                CHECK(ctrl->run_active() == false);
                CHECK(mb.runners.adc_traces.events == 12);
                CHECK(mb.runners.adc_traces.start == 1);
                CHECK(mb.runners.adc_traces.end == 1);
                CHECK(mb.runners.adc_traces.wake == 10);
                CHECK(mb.runners.adc_traces.timer == 0);
                CHECK(mb.runners.adc_traces.invalid == 0);
                CHECK(
                    test::acq::run_time_check(
                        mb.runners.adc_traces.task.run_time.msecs(),
                        100 + ((10 - 5) * 2)));
                /* count with 20 msec periodic */
                mb.runners.clear_counts();
                mb.runners.adc_traces.test = "next-timer";
                CHECK_NOTHROW(
                    ctrl->run_start_count(
                        xia::pixie::run::adc_traces, channels, 5, 0.020));
                CHECK(ctrl->run_active() == true);
                xia::pixie::hw::wait(200000);
                CHECK(ctrl->run_active() == false);
                CHECK(mb.runners.adc_traces.events == (5 + 2 + mb.runners.adc_traces.wake));
                CHECK(mb.runners.adc_traces.start == 1);
                CHECK(mb.runners.adc_traces.end == 1);
                CHECK(mb.runners.adc_traces.wake >= 15);
                CHECK(mb.runners.adc_traces.timer == 5);
                CHECK(mb.runners.adc_traces.invalid == 0);
                CHECK(
                    test::acq::run_time_check(
                        mb.runners.adc_traces.task.run_time.msecs(), 5 * 20));
            }
            CHECK_NOTHROW(ctrl->close());
        }
    }
    TEST_CASE("duration run task") {
        test::acq::controller_guard cguard(0);
        auto ctrl = xia::pixie::acq::controller::get();
        CHECK(ctrl.use_count() == 3);
        if (ctrl) {
            test::acq::controller_setup(*ctrl);
            CHECK_NOTHROW(ctrl->open());
            CHECK_NOTHROW(ctrl->boot());
            CHECK(ctrl->fixtures.get() != nullptr);
            if (ctrl->opened()) {
                xia::pixie::acq::channel::range channels;
                auto& mb = test::acq::controller_get_mb(*ctrl);
                /* do nothing does not end when it should */
                mb.runners.mca.test = "nothing";
                CHECK(ctrl->run_active() == false);
                CHECK_NOTHROW(
                    ctrl->run_start_duration(
                        xia::pixie::run::histograms, channels, 0.050));
                CHECK(ctrl->run_active() == true);
                CHECK(ctrl->run_active(xia::pixie::run::histograms) == true);
                CHECK(ctrl->run_active(xia::pixie::run::adc_traces) == false);
                CHECK(ctrl->run_active(xia::pixie::run::list_mode) == false);
                xia::pixie::hw::wait(100000);
                CHECK(ctrl->run_active() == true);
                CHECK(mb.runners.mca.events >= 20);
                CHECK(mb.runners.mca.start == 1);
                CHECK(mb.runners.mca.end == 0);
                CHECK(mb.runners.mca.wake >= 19);
                CHECK(mb.runners.mca.timer >= 1);
                CHECK(mb.runners.mca.invalid == 0);
                CHECK_NOTHROW(ctrl->run_end(xia::pixie::run::histograms));
                CHECK(ctrl->run_active() == false);
                CHECK(ctrl->run_active(xia::pixie::run::histograms) == false);
                CHECK(ctrl->run_active(xia::pixie::run::adc_traces) == false);
                CHECK(ctrl->run_active(xia::pixie::run::list_mode) == false);
                CHECK(mb.runners.mca.events >= 21);
                CHECK(mb.runners.mca.start == 1);
                CHECK(mb.runners.mca.end == 1);
                CHECK(mb.runners.mca.wake >= 19);
                CHECK(mb.runners.mca.timer >= 1);
                CHECK(mb.runners.mca.invalid == 0);
                /* do nothing forever */
                mb.runners.clear_counts();
                mb.runners.adc_traces.test = "next";
                CHECK(ctrl->run_active() == false);
                CHECK_NOTHROW(
                    ctrl->run_start_duration(
                        xia::pixie::run::histograms, channels));
                CHECK(ctrl->run_active() == true);
                xia::pixie::hw::wait(100000);
                CHECK(ctrl->run_active() == true);
                CHECK(ctrl->run_active(xia::pixie::run::histograms) == true);
                CHECK(ctrl->run_active(xia::pixie::run::adc_traces) == false);
                CHECK(ctrl->run_active(xia::pixie::run::list_mode) == false);
                CHECK(mb.runners.mca.events >= 20);
                CHECK(mb.runners.mca.start == 1);
                CHECK(mb.runners.mca.end == 0);
                CHECK(mb.runners.mca.wake >= 19);
                CHECK(mb.runners.mca.timer == 0);
                CHECK(mb.runners.mca.invalid == 0);
                CHECK_NOTHROW(ctrl->run_end(xia::pixie::run::histograms));
                CHECK(ctrl->run_active() == false);
                CHECK(ctrl->run_active(xia::pixie::run::histograms) == false);
                CHECK(ctrl->run_active(xia::pixie::run::adc_traces) == false);
                CHECK(ctrl->run_active(xia::pixie::run::list_mode) == false);
                CHECK(mb.runners.mca.events >= 21);
                CHECK(mb.runners.mca.start == 1);
                CHECK(mb.runners.mca.end == 1);
                CHECK(mb.runners.mca.wake >= 19);
                CHECK(mb.runners.mca.timer == 0);
                CHECK(mb.runners.mca.invalid == 0);
                /* next for 30 msec */
                mb.runners.clear_counts();
                mb.runners.mca.test = "next-timer";
                CHECK(ctrl->run_active() == false);
                CHECK_NOTHROW(
                    ctrl->run_start_duration(
                        xia::pixie::run::histograms, channels, 0.030));
                CHECK(ctrl->run_active(xia::pixie::run::histograms) == true);
                xia::pixie::hw::wait(100000);
                CHECK(ctrl->run_active() == false);
                CHECK(ctrl->run_active(xia::pixie::run::histograms) == false);
                CHECK(ctrl->run_active(xia::pixie::run::adc_traces) == false);
                CHECK(ctrl->run_active(xia::pixie::run::list_mode) == false);
                CHECK(mb.runners.mca.events == (1 + 2 + mb.runners.mca.wake));
                CHECK(mb.runners.mca.start == 1);
                CHECK(mb.runners.mca.end == 1);
                CHECK(mb.runners.mca.wake >= 5);
                CHECK(mb.runners.mca.timer == 1);
                CHECK(mb.runners.mca.invalid == 0);
            }
            CHECK_NOTHROW(ctrl->close());
        }
    }
    TEST_CASE("listmode data") {
        constexpr size_t max_events = 1000;
        xia::pixie::acq::list_mode::events_pool pool(10);
        xia::pixie::acq::list_mode::events_queue queue;
        for (size_t i = 0; i < pool.number; ++i) {
            auto events = pool.request();
            events->data.resize(max_events);
            for (size_t j = 0; j < max_events; ++j) {
                events->data[j] = j / 10;
            }
            events->level = max_events;
            queue = events;
        }
        queue.flush();
        auto eventset = [](auto& buf, uint8_t val) {
            std::memset(
                buf->data.data(), val,
                buf->data.size() *
                sizeof(xia::pixie::acq::list_mode::events::event_data));
        };
        auto datacheck =
            [](auto& buf, size_t marker, const uint8_t value,
               const uint8_t val_offset, bool post) {
                const size_t val_base = val_offset % 10;
                const size_t val_off = val_offset / 10;
                for (size_t i = 0; i < (post ? max_events : marker); ++i) {
                    auto val = value;
                    if (i < marker) {
                        val = (i + val_base) / 10 + val_off;
                    }
                    if (buf->data[i] != val) {
                        CHECK(buf->data[i] == val);
                        break;
                    }
                }
            };
        auto buffer = pool.request();
        int val = 0xaa;
        eventset(buffer, val);
        auto events = pool.request();
        constexpr size_t marker = 35;
        CHECK(events->move(buffer->data.data(), marker) == marker);
        CHECK(events->level == max_events - marker);
        datacheck(buffer, marker, val, 0, true);
        datacheck(events, events->level, val, marker, false);
    }
}
