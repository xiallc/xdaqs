/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file rw_ctrl_parameter.c
 * @brief Reads and writes a controller parameter
 */

#include <stdio.h>
#include <stdlib.h>

#include <xdaqs.h>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("error: no controller IP address on command line\n");
        return EXIT_FAILURE;
    }

    xdaqs_handle handle;
    printf("Start log\n");
    int rc = xdaqs_log_start("info", "xdaqs_rw_ctrl_parameter.log");
    if (rc != 0) {
        printf("error: xdaqs_log_start: [%i] %s\n", rc, xdaqs_strerror(rc));
        return EXIT_FAILURE;
    }

    printf("Connecting: %s\n", argv[1]);
    rc = xdaqs_ctrl_connect(argv[1], 11111, &handle);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_connect: [%i] %s\n", rc, xdaqs_strerror(rc));
        return EXIT_FAILURE;
    }

    unsigned int value;
    rc = xdaqs_ctrl_par_read_uint(handle, "SLOW_FILTER_RANGE", &value, 0);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_par_read_uint: [%i] %s\n",
               rc, xdaqs_strerror(rc));
        goto disconnect;
    }
    printf("SLOW_FILTER_RANGE %i\n", value);

    printf("Writing 2 to SLOW_FILTER_RANGE\n");
    rc = xdaqs_ctrl_par_write_uint(handle, "SLOW_FILTER_RANGE", 2, 0);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_par_write_uint: [%i] %s\n",
               rc, xdaqs_strerror(rc));
        goto disconnect;
    }
    rc = xdaqs_ctrl_par_read_uint(handle, "SLOW_FILTER_RANGE", &value, 0);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_par_read_uint: [%i] %s\n",
               rc, xdaqs_strerror(rc));
        goto disconnect;
    }
    printf("SLOW_FILTER_RANGE %i\n", value);

disconnect:
    printf("Disconnecting: %s\n", argv[1]);
    int drc = xdaqs_ctrl_disconnect(handle);
    if (drc != 0) {
        printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
               xdaqs_strerror(drc));
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}