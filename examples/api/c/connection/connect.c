/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file connect.c
 * @brief Connects to an IP address and gets the controller handle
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
    int rc = xdaqs_log_start("info", "xdaqs_connect.log");
    if (rc != 0) {
        printf("error: xdaqs_log_start: [%i] %s\n", rc, xdaqs_strerror(rc));
        return EXIT_FAILURE;
    }

    int num_ctrls = 0;
    xdaqs_handle handles[MAX_CONTROLLERS];
    for (int arg = 1; arg < argc; arg++) {
        printf("Connecting: %s\n", argv[arg]);
        rc = xdaqs_ctrl_connect(argv[arg], 11111, &handles[arg - 1]);
        if (rc != 0) {
            printf("error: xdaqs_ctrl_connect: [%i] %s\n", rc,
                   xdaqs_strerror(rc));
            goto disconnect;
        }
        num_ctrls++;
    }

    printf("Connected to controller(s):\n");
    for (int c = 0; c < num_ctrls; c++) {
        printf("%2i: group=%i number=%i\n",
               c,
               xdaqs_ctrl_group(handles[c]),
               xdaqs_ctrl_number(handles[c]));
    }

disconnect:
    for (int c = 0; c < num_ctrls; c++) {
        printf("Disconnecting: %s\n",  argv[c + 1]);
        int drc = xdaqs_ctrl_disconnect(handles[c]);
        if (drc != 0) {
            printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
                   xdaqs_strerror(drc));
        }
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}