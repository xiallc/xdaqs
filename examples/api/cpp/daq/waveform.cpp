/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file waveform.cpp
 * @brief Connects to an IP address and reads waveform data
 *
 * This example show how to read wavefrom in a separate thread while
 * maintaining a control in the main loop.
 */

#include <atomic>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include <xdaqs_helpers.hpp>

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

static void wfm_reader(
    xdaqs::connection& conn, size_t num_channels, size_t max_length,
    std::ofstream& out, std::atomic_size_t& bytes, std::atomic<int>& run_id,
    std::atomic<int>& count, std::atomic_bool& end,
    std::atomic_bool& running) {
    std::cout << "Waveform: reader running" << std::endl;
    std::vector<uint8_t> waveform(max_length);
    bytes = 0;
    /* Run receiving waveforms looking for the start waveform for
     * this run. Record the run id and only process waveforms with that
     * id until the end waveform has been received. */
    while (running) {
        if (end) {
            /* The run has ended, wait to be told to finish so the
             * console is kept clean */
            using namespace std::chrono_literals;
            std::this_thread::sleep_for(50ms);
            continue;
        }
        int rc =
            xdaqs_ctrl_wfm_read(
                conn.handle, waveform.data(), waveform.size(), 0.250);
        if (rc < 0) {
            /* Error */
            std::cout << "error: wfm_reader: "
                      << xdaqs::error_str("xdaqs_ctrl_wfm_read", rc)
                      << std::endl;
            break;
        }
        if (rc == 0) {
            /* Timeout */
            continue;
        }
        uint32_t wfm_flags;
        rc = xdaqs_wfm_get_run_flags(waveform.data(), &wfm_flags);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_wfm_get_run_flags", rc);
        }
        int wfm_run_id;
        if (run_id == 0) {
            if (XDAQS_CTRL_WAVEFORM_START(wfm_flags)) {
                rc = xdaqs_wfm_get_run_id(waveform.data(), &wfm_run_id);
                if (rc != 0) {
                    xdaqs::raise_error("xdaqs_wfm_get_run_id", rc);
                }
                run_id = wfm_run_id;
            } else {
                continue;
            }
        } else {
            rc = xdaqs_wfm_get_run_id(waveform.data(), &wfm_run_id);
            if (rc != 0) {
                xdaqs::raise_error("xdaqs_wfm_get_run_id", rc);
            }
            if (wfm_run_id != run_id) {
                std::cout << " ] invalid run_id: " << wfm_run_id << std::endl;
                continue;
            }
        }
        int wfm_count;
        rc = xdaqs_wfm_get_run_index(waveform.data(), &wfm_count);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_wfm_get_run_index", rc);
        }
        if (wfm_count != count) {
            std::cout << " ] invalid count: " << wfm_count
                      << ", lost " << wfm_count - count
                      << ')' << std::endl;
            count = wfm_count - 1;
        }
        size_t wfm_length;
        rc = xdaqs_wfm_get_data_length(waveform.data(), &wfm_length);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_wfm_get_data_length", rc);
        }
        int wfm_channel;
        rc = xdaqs_wfm_get_channel(waveform.data(), &wfm_channel);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_wfm_get_channel", rc);
        }
        int wfm_msps;
        rc = xdaqs_wfm_get_msps(waveform.data(), &wfm_msps);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_wfm_get_msps", rc);
        }
        int wfm_bits;
        rc = xdaqs_wfm_get_bits(waveform.data(), &wfm_bits);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_wfm_get_bits", rc);
        }
        int wfm_cps;
        rc = xdaqs_wfm_get_cps(waveform.data(), &wfm_cps);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_wfm_get_cps", rc);
        }
        const xdaqs_wfm_data* wfm_data;
        rc = xdaqs_wfm_get_data(waveform.data(), &wfm_data);
        if (rc != 0) {
            xdaqs::raise_error("xdaqs_wfm_get_data", rc);
        }
        ++count;
        uint32_t words[7];
        words[0] = static_cast<uint32_t>(wfm_length / sizeof(uint16_t));
        words[1] = static_cast<uint32_t>(wfm_run_id);
        words[2] = static_cast<uint32_t>(wfm_channel);
        words[3] = static_cast<uint32_t>(wfm_count);
        words[4] = static_cast<uint32_t>(wfm_msps);
        words[5] = static_cast<uint32_t>(wfm_bits);
        words[6] = static_cast<uint32_t>(wfm_cps);
        out.write(reinterpret_cast<const char*>(&words[0]), sizeof(words));
        out.write(reinterpret_cast<const char*>(wfm_data), wfm_length);
        bytes += sizeof(words) + wfm_length;
        if (XDAQS_CTRL_WAVEFORM_END(wfm_flags)) {
            end = true;
        }
    }
    running = false;
    std::cout << "Waveform: reader finished" << std::endl;
}

static void wfm_start(
    xdaqs::connection& conn, size_t count, double period, size_t num_channels) {
    std::cout << "Waveform run starting: Count: " << count
              << " (total: " << count * num_channels
              << ") Period: " << std::setprecision(3) << period << 's'
              << std::endl;
    int rc = xdaqs_ctrl_wfm_run_start(conn.handle, count, period);
    if (rc != 0) {
        xdaqs::raise_error("xdaqs_ctrl_wfm_run_start", rc);
    }
}

int main(int argc, char *argv[]) {
    int rc = 0;

    try {
        std::string addr;
        std::string output;
        double duration = 3.0;
        double period = 0.100;

        auto have_args = parse_args(argc, argv, addr, output, duration, period);

        if (have_args) {
            using namespace std::chrono_literals;
            xdaqs::logging log("debug", "xdaqs_cpp_waveform.log");
            xdaqs::connection conn(addr);

            auto num_channels = conn.num_channels();
            if (output.empty()) {
                output = "xdaqs_wfm_" + conn.label();
            }

            auto wfm_max_length = conn.waveform_max_length();

            std::string wfm_name = output + "_data.bin";
            std::cout << "Waveform Data: " << wfm_name << std::endl;
            std::ofstream wfm_out(wfm_name, std::ios::binary);

            const size_t count = duration / period;
            wfm_start(conn, count, period, num_channels);

            std::atomic_size_t wfm_bytes = 0;
            std::atomic<int> wfm_run_id = 0;
            std::atomic<int> wfm_count = 0;
            std::atomic_bool wfm_end = false;
            std::atomic_bool wfm_running = true;
            bool wfm_active = true;
            std::thread wfm_thread(
                wfm_reader, std::ref(conn), num_channels, wfm_max_length,
                std::ref(wfm_out), std::ref(wfm_bytes), std::ref(wfm_run_id),
                std::ref(wfm_count), std::ref(wfm_end), std::ref(wfm_running));

            std::this_thread::sleep_for(1ms);
            double seconds = 0.;
            int no_active_tenths = 5 * 10;

            /* Wait while waveform run is active */
            while (!wfm_end || wfm_active) {
                std::this_thread::sleep_for(100ms);
                seconds += 0.100;
                std::cout << "\rRun Id: " << std::setw(3) << wfm_run_id
                          << "  Run time: "
                          << std::fixed << std::setprecision(3) << seconds << "s "
                          << "  Data Size=" << xdaqs::humanize(wfm_bytes.load(), 3, "b")
                          << "  Stats: count=" << wfm_count << ' '
                          << std::flush;
                wfm_active = xdaqs_ctrl_run_active(conn.handle, xdaqs_run_wfm);
                if (!wfm_active) {
                    --no_active_tenths;
                    if (no_active_tenths == 0) {
                        /* No waveform end? Force an exit */
                        wfm_end = true;
                    }
                    continue;
                }
            }
            std::cout << "\rRun Id: " << std::setw(3) << wfm_run_id
                      << "  Run time: "
                      << std::fixed << std::setprecision(3) << seconds << "s "
                      << "  Data Size=" << xdaqs::humanize(wfm_bytes.load(), 3, "b")
                      << "  Stats: count=" << wfm_count
                      << std::endl;
            wfm_running = false;
            if (wfm_thread.joinable()) {
                wfm_thread.join();
            }
        }
    } catch (std::exception& e) {
        std::cout << "error: " << e.what() << std::endl;
        rc = 1;
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
