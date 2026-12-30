/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file mca.cpp
 * @brief Connects to an IP address and reads MCA data
 *
 * This example show how to read MCA and event stats in separate
 * threads while maintaining a control in the main loop.
 */

#include <atomic>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include <nolhmann/json.hpp>

#include <xdaqs_helpers.hpp>

using json = nlohmann::json;

static bool parse_args(
    int argc, char *argv[], std::string& addr, std::string& output,
    double& duration, double& period) {

    for (int a = 1; a < argc; ++a) {
        std::string arg = argv[a];
        if (arg[0] == '-') {
            std::size_t index;
            if (arg == "-h") {
                std::cout << argv[0]
                          << " [-d seconds] [-o file-basename] ip-address" << std::endl
                          << "   -d seconds: duration in seconds" << std::endl
                          << "   -p seconds: period in seconds" << std::endl
                          << "   -o file: output file name" << std::endl;
                return false;
            } else if (arg == "-d") {
                ++a;
                if (a == argc) {
                    throw std::invalid_argument("missing duration");
                }
                arg = argv[a];
                index = 0;
                duration = std::stod(arg, &index);
                if (index != arg.size()) {
                    throw std::invalid_argument("invalid duration: " + arg);
                }
            } else if (arg == "-p") {
                ++a;
                if (a == argc) {
                    throw std::invalid_argument("missing period");
                }
                arg = argv[a];
                index = 0;
                period = std::stod(arg, &index);
                if (index != arg.size()) {
                    throw std::invalid_argument("invalid period: " + arg);
                }
            } else if (arg == "-o") {
                ++a;
                if (a == argc) {
                    throw std::invalid_argument("missing output file name");
                }
                arg = argv[a];
                output = arg;
            } else {
                throw std::invalid_argument("unknown option (see -h): " + arg);
            }
        } else {
            if (!addr.empty()) {
                throw std::invalid_argument("extra controller IP found");
            }
            addr = arg;
        }
    }

    if (addr.empty()) {
        throw std::invalid_argument("no controller IP address (see -h)");
    }

    return true;
}

static void mca_reader(
    xdaqs::connection& conn, size_t max_length, std::ofstream& out,
    std::atomic_size_t& bytes, std::atomic<int>& run_id,
    std::atomic<int>& count, std::atomic_bool& end,
    std::atomic_bool& running) {
    std::cout << "MCA: reader running" << std::endl;
    std::vector<uint8_t> histogram(max_length);
    bytes = 0;
    /* Run receiving MCA looking for the start histogram for this
     * run. Record the run id and only process histograms with that id
     * until the end histogram has been received. */
    while (running) {
        if (end) {
            /* The run has ended, wait to be told to finish so the
             * console is kept clean */
            using namespace std::chrono_literals;
            std::this_thread::sleep_for(50ms);
            continue;
        }
        int rc =
            xdaqs_ctrl_mca_read(
                conn.handle, histogram.data(), histogram.size(), 0.250);
        if (rc < 0) {
            /* Error */
            std::cout << "error: mca_reader: "
                      << xdaqs::error_str("xdaqs_ctrl_mca_read", rc)
                      << std::endl;
            break;
        }
        if (rc == 0) {
            /* Timeout */
            continue;
        }
        uint32_t mca_flags;
        rc = xdaqs_mca_get_run_flags(histogram.data(), &mca_flags);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_mca_get_run_flags", rc);
        }
        int mca_run_id;
        if (run_id == 0) {
            if (XDAQS_CTRL_WAVEFORM_START(mca_flags)) {
                rc = xdaqs_mca_get_run_id(histogram.data(), &mca_run_id);
                if (rc != 0) {
                    xdaqs::raise_error("xdaqs_mca_get_run_id", rc);
                }
                run_id = mca_run_id;
            } else {
                continue;
            }
        } else {
            rc = xdaqs_mca_get_run_id(histogram.data(), &mca_run_id);
            if (rc != 0) {
                xdaqs::raise_error("xdaqs_mca_get_run_id", rc);
            }
            if (mca_run_id != run_id) {
                std::cout << "invalid run_id: " << mca_run_id << std::endl;
                end = true;
                break;
            }
        }
        int mca_count;
        rc = xdaqs_mca_get_run_index(histogram.data(), &mca_count);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_mca_get_run_index", rc);
        }
        if (mca_count != count) {
            std::cout << "invalid count: " << mca_count
                      << " (expected " << count << ')' << std::endl;
            end = true;
            break;
        }
        size_t mca_length;
        rc = xdaqs_mca_get_data_length(histogram.data(), &mca_length);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_mca_get_data_length", rc);
        }
        int mca_channel;
        rc = xdaqs_mca_get_channel(histogram.data(), &mca_channel);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_mca_get_channel", rc);
        }
        const xdaqs_mca_data* mca_data;
        rc = xdaqs_mca_get_data(histogram.data(), &mca_data);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_mca_get_data", rc);
        }
        ++count;
        uint32_t words[4];
        words[0] = static_cast<uint32_t>(mca_length);
        words[1] = static_cast<uint32_t>(mca_run_id);
        words[2] = static_cast<uint32_t>(mca_count);
        words[3] = static_cast<uint32_t>(mca_channel);
        out.write(reinterpret_cast<const char*>(&words[0]), sizeof(words));
        out.write(reinterpret_cast<const char*>(mca_data), mca_length);
        bytes += sizeof(words) + mca_length;
        if (XDAQS_CTRL_WAVEFORM_END(mca_flags)) {
            end = true;
        }
    }
    running = false;
    std::cout << "MCA: reader finished" << std::endl;
}

static void mca_start(xdaqs::connection& conn, double duration, double period) {
    std::cout << "MCA run starting: Duration: "
              << std::setprecision(3) << duration << 's'
              << " Period: " << std::setprecision(3) << period << 's'
              << std::endl;
    int rc = xdaqs_ctrl_mca_run_start(conn.handle, duration, period, false);
    if (rc != 0) {
        xdaqs::raise_error("xdaqs_ctrl_mca_run_start", rc);
    }
}

static void es_reader(
    xdaqs::connection& conn, size_t num_channels, std::ofstream& out,
    std::atomic<uint32_t>& run_id, std::atomic<double>& run_time,
    std::atomic<double>& icr, std::atomic_bool& end,
    std::atomic_bool& running) {
    std::cout << "Event stats: reader running" << std::endl;
    xdaqs_ctrl_evt_stats ctrl_stats;
    std::vector<xdaqs_channel_evt_stats> chan_stats(num_channels);
    std::string jstr;
    size_t run_index = 0;
    /* Run receiving stats records looking for the start record for
     * this run. Record the run id and only process records with that
     * id until the end record has been received. */
    while (running) {
        if (end) {
            /* The run has ended, wait to be told to finish so the
             * console is kept clean */
            using namespace std::chrono_literals;
            std::this_thread::sleep_for(50ms);
            continue;
        }
        int rc =
            xdaqs_ctrl_evt_stats_read(
                conn.handle, &ctrl_stats, chan_stats.data(), 0.250);
        if (rc < 0) {
            /* Error */
            std::cout << " ] error: es_reader: "
                      << xdaqs::error_str("xdaqs_ctrl_evt_stats_read", rc)
                      << std::endl;
            continue;
        }
        if (rc == 0)
            /* Timeout */{
            continue;
        }
        if (run_id == 0) {
            if (XDAQS_CTRL_EVT_STATS_START(ctrl_stats)) {
                run_id = ctrl_stats.run_id;
            } else {
                continue;
            }
        } else if (ctrl_stats.run_id != run_id) {
            std::cout << " ] invalid run_id: " << ctrl_stats.run_id << std::endl;
            continue;
        }
        if (ctrl_stats.run_index != run_index) {
            std::cout << " ] invalid run index: " << ctrl_stats.run_index
                      << " (expected " << run_index
                      << ", lost " << ctrl_stats.run_index - run_index
                      << ')' << std::endl;
            run_index = ctrl_stats.run_index - 1;
        }
        ++run_index;
        run_time = ctrl_stats.run_time;
        icr = chan_stats[0].icr;
        json jstats = {
            {
                "controller", {
                  { "run_id", ctrl_stats.run_id },
                  { "run_flags", ctrl_stats.run_flags },
                  { "run_time", ctrl_stats.run_time },
                  { "in_events", ctrl_stats.in_events },
                  { "out_events", ctrl_stats.out_events },
                },
            }
        };
        for (const auto& cs : chan_stats) {
            json jchan = {
                { "channel", cs.channel },
                { "live_time", cs.live_time },
                { "in_events", cs.in_events },
                { "out_events", cs.out_events },
                { "pass_pileup", cs.pass_pileup },
                { "ftdt", cs.ftdt },
                { "icr", cs.icr },
                { "ocr", cs.ocr },
                { "dead_time", cs.dead_time },
                { "oor", cs.oor }
            };
            std::string chan_label = "channel_" + std::to_string(cs.channel);
            jstats["channels"].push_back(jchan);
        }
        jstr = jstats.dump();
        jstr += '\n';
        out.write(jstr.data(), jstr.size());
        if (XDAQS_CTRL_EVT_STATS_END(ctrl_stats)) {
            end = true;
        }
    }
    running = false;
    std::cout << "Event stats: reader finished" << std::endl;
}

int main(int argc, char *argv[]) {
    int rc = 0;

    try {
        std::string addr;
        std::string output;
        double duration = 3.0;
        double period = 0.500;

        auto have_args = parse_args(argc, argv, addr, output, duration, period);

        if (have_args) {
            using namespace std::chrono_literals;
            xdaqs::logging log("debug", "xdaqs_cpp_mca.log");
            xdaqs::connection conn(addr);

            auto num_channels = conn.num_channels();
            if (output.empty()) {
                output = "xdaqs_mca_" + conn.label();
            }

            auto mca_max_length = conn.mca_max_length();

            std::string mca_name = output + "_data.bin";
            std::string es_name = output + "_es.jsonl";
            std::cout << "MCA Data: " << mca_name << std::endl
                      << "Event Stats Data: " << es_name << std::endl;
            std::ofstream mca_out(mca_name, std::ios::binary);
            std::ofstream es_out(es_name, std::ios::binary);

            mca_start(conn, duration, period);

            std::atomic_size_t mca_bytes = 0;
            std::atomic<int> mca_run_id = 0;
            std::atomic<int> mca_count = 0;
            std::atomic_bool mca_end = false;
            std::atomic_bool mca_running = true;
            bool mca_active = true;
            std::thread mca_thread(
                mca_reader, std::ref(conn), mca_max_length, std::ref(mca_out),
                std::ref(mca_bytes), std::ref(mca_run_id), std::ref(mca_count),
                std::ref(mca_end), std::ref(mca_running));
            mca_thread.detach();

            std::atomic<uint32_t> es_run_id = 0;
            std::atomic<double> es_run_time = 0.;
            std::atomic<double> es_irc = 0.;
            std::atomic_bool es_end = false;
            std::atomic_bool es_running = true;
            std::thread es_thread(
                es_reader, std::ref(conn), num_channels, std::ref(es_out),
                std::ref(es_run_id), std::ref(es_run_time), std::ref(es_irc),
                std::ref(es_end), std::ref(es_running));
            es_thread.detach();

            std::this_thread::sleep_for(1ms);
            double seconds = 0.;
            int no_active_tenths = 5 * 10;

            /* Wait while MCA run is active */
            while (!mca_end || mca_active) {
                std::this_thread::sleep_for(100ms);
                seconds += 0.100;
                std::cout << "\rRun Id: " << std::setw(3) << mca_run_id
                          << "  Run time: "
                          << std::fixed << std::setprecision(3) << seconds << "s "
                          << "  Data Size=" << xdaqs::humanize(mca_bytes.load(), 3, "b")
                          << "  Stats: count=" << mca_count << ' '
                          << std::flush;
                mca_active = xdaqs_ctrl_run_active(conn.handle, xdaqs_run_mca);
                if (!mca_active) {
                    --no_active_tenths;
                    if (no_active_tenths == 0) {
                        /* No waveform end? Force an exit */
                        mca_end = true;
                    }
                    continue;
                }
            }
            std::cout << "\rRun Id: " << std::setw(3) << mca_run_id
                      << "  Run time: "
                      << std::fixed << std::setprecision(3) << seconds << "s "
                      << "  Data Size=" << xdaqs::humanize(mca_bytes.load(), 3, "b")
                      << "  Stats: count=" << mca_count
                      << std::endl;
            mca_running = false;
            es_running = false;
            if (mca_thread.joinable()) {
                mca_thread.join();
            }
            if (es_thread.joinable()) {
                es_thread.join();
            }
        }
    } catch (std::exception& e) {
        std::cout << "error: " << e.what() << std::endl;
        rc = 1;
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
