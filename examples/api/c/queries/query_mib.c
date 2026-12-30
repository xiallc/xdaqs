/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file mib_queries.c
 * @brief Reads and writes values to and from the MIB
 */

#include <stdio.h>
#include <stdlib.h>

#include <xdaqs.h>

#define MAX_CONTROLLERS (16)

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("error: no controller IP address on command line\n");
        return EXIT_FAILURE;
    }
    if ((argc - 1) > MAX_CONTROLLERS) {
        printf("error: too many controller IP addresses on command line\n");
        return EXIT_FAILURE;
    }

    printf("Start log\n");
    int rc = xdaqs_log_start("info", "xdaqs_mib_queries.log");
    if (rc != 0) {
        printf("error: xdaqs_log_start: [%i] %s\n", rc, xdaqs_strerror(rc));
        return EXIT_FAILURE;
    }

    xdaqs_handle handles[MAX_CONTROLLERS];
    for (int arg = 1; arg < argc; arg++) {
        printf("Connecting: %s\n", argv[arg]);
        rc = xdaqs_ctrl_connect(argv[arg], 11111, &handles[arg - 1]);
        if (rc != 0) {
            printf("error: xdaqs_ctrl_connect: [%i] %s\n", rc,
                   xdaqs_strerror(rc));
            goto disconnect;
        }
    }

    int i_value;
    char search_str[50];
    printf("Getting serial number of connected ctrls:\n");
    for (size_t c = 0; c < (argc - 1); c++) {
        snprintf(search_str, sizeof(search_str),
                 "hw.cfg.%i.serial_num", xdaqs_ctrl_number(handles[c]));
        rc = xdaqs_mib_get_int(search_str, &i_value);
        if (rc != 0) {
            printf("error: xdaqs_mib_get_int: [%i] %s\n", rc,
                   xdaqs_strerror(rc));
            goto disconnect;
        }
        printf("%s = %i\n", search_str, i_value);
    }

    printf("Getting MCA MIBs for channel 7:\n");
    char qresp[200];
    rc = xdaqs_mib_query("7.mca", qresp, 200);
    if (rc != 0) {
        printf("error: xdaqs_mib_query: [%i] %s\n", rc, xdaqs_strerror(rc));
        goto disconnect;
    }
    printf("%s\n", qresp);

disconnect:
    for (int arg = 1; arg < argc; ++arg) {
        printf("Disconnecting: %s\n",  argv[arg]);
        int drc = xdaqs_ctrl_disconnect(handles[arg - 1]);
        if (drc != 0) {
            printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
                   xdaqs_strerror(drc));
        }
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}