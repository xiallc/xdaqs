/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file connect.cpp
 * @brief Connects to an IP address and gets the controller handle
 */

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

#include <xdaqs.h>

#include <xdaqs_helpers.hpp>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("error: no controller IP address on command line\n");
        return EXIT_FAILURE;
    }

    int rc = 0;

    try {
        xdaqs::logging log("info", "xdaqs_cpp_connect.log");
        xdaqs::connections conns;

        for (int arg = 1; arg < argc; arg++) {
            conns.emplace_back(argv[arg]);
        }

        std::cout << "Connected to controller(s):" << std::endl;
        size_t c = 0;
        for (auto& conn : conns) {
            std::cout << std::setw(2) << ++c
                      << ": group=" << xdaqs_ctrl_group(conn.handle)
                      << " number=" << xdaqs_ctrl_number(conn.handle)
                      << std::endl;
        }
    } catch (std::exception& e) {
        std::cout << "error: " << e.what() << std::endl;
        rc = 1;
    }

    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
