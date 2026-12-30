/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file list_mode.c
 * @brief Starts a list mode run and collects list mode data
 *
 * This example shows reading LM data by blocking in the LM data read
 * call until the run ends. We recommend this method of reading list
 * mode data be used as it scales. In high data rate applications the
 * reads should be performed using a reader thread.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include <xdaqs.h>

#define XDAQS_LIST_MODE_BUFFER_SIZE (64*1024)

int main(int argc, char *argv[]) {
    const char* addr = NULL;
    double duration = 3.0;

    for (int arg = 1; arg < argc; ++arg) {
        char* endptr = NULL;
        if (argv[arg][0] == '-') {
            if (argv[arg][2] != '\0') {
                printf("error: invalid option: %s\n", argv[arg]);
                return EXIT_FAILURE;
            }
            switch (argv[arg][1]) {
                case 'h':
                    printf("%s [-d seconds] ip-address\n", argv[0]);
                    printf("   -d seconds: duration in second, eg 3.5 seconds\n");
                    return EXIT_SUCCESS;
                case 'd':
                    ++arg;
                    if (arg == argc) {
                        printf("error: missing duration\n");
                        return EXIT_FAILURE;
                    }
                    duration = strtod(argv[arg], &endptr);
                    if (endptr != NULL) {
                        if (duration == 0 || *endptr != '\0') {
                            printf("error: invalid duration: %s\n", argv[arg]);
                            return EXIT_FAILURE;
                        }
                    }
                    break;
                default:
                    printf("error: unknown option (see -h): %s\n", argv[arg]);
                    return EXIT_FAILURE;
            }
        } else {
            if (addr != NULL) {
                printf("error: extra controller IP found\n");
                return EXIT_FAILURE;
            }
            addr = argv[arg];
        }
    }

    if (addr == NULL) {
        printf("error: no controller IP address on command line (see -h)\n");
        return EXIT_FAILURE;
    }

    const xdaqs_timeout timeout = 0.250; /* or 1/4 second */
    xdaqs_handle handle;

    printf("Start log\n");
    int rc = xdaqs_log_start("info", "xdaqs_c_list_mode.log");
    if (rc != 0) {
        printf("error: xdaqs_log_start: [%i] %s\n", rc, xdaqs_strerror(rc));
        return EXIT_FAILURE;
    }

    printf("Connecting: %s\n", addr);
    rc = xdaqs_ctrl_connect(addr, 11111, &handle);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_connect: [%i] %s\n", rc, xdaqs_strerror(rc));
        return EXIT_FAILURE;
    }

    printf("List mode run starting: Duration: %4.3f s\n", duration);
    rc = xdaqs_ctrl_lm_run_start(handle, duration, "10G");
    if (rc != 0) {
        printf("error: xdaqs_ctrl_lm_run_start: [%i] %s\n",
               rc, xdaqs_strerror(rc));
        goto disconnect;
    }

    size_t num_event_data_bytes = XDAQS_LIST_MODE_BUFFER_SIZE;
    xdaqs_list_mode_data events[XDAQS_LIST_MODE_BUFFER_SIZE];
    size_t reads = 0;
    size_t total_events = 0;
    size_t timeouts = 0;

    printf(" %5zu - events=%-6zu total=%zu ", (size_t) 0, (size_t) 0, (size_t) 0);
    fflush(stdout);

    /* A blocking read will return less than the requested length when
     * the run ends. A 100msec timeout catches the case of the run
     * ending with the requested size */
    while (true) {
        int events_read =
            xdaqs_ctrl_lm_read(handle, events, num_event_data_bytes, timeout);
        /* less than 0 is an error */
        if (events_read < 0) {
            printf("error: xdaqs_ctrl_lm_read: [%i] %s\n",
                   rc, xdaqs_strerror(events_read));
            goto disconnect;
        }
        /* less than num_events_data_bytes means a timeout or the end
         * of the run? */
        if (events_read != num_event_data_bytes) {
            bool active = xdaqs_ctrl_run_active(handle, xdaqs_run_lm);
            if (active) {
                /* A timeout is fine if the data rates are low. It provides
                 * with a simple keep alive event in your code.
                 */
                if (events_read == 0) {
                    ++timeouts;
                }
                continue;
            }
            break;
        }
        if (events_read > 0) {
            total_events += events_read;
            ++reads;
            printf("\r %5zu - events=%-5i total=%zu ",
                   reads, events_read, total_events);
            fflush(stdout);
        }
    }

    printf("\nTotal bytes of list mode data read: %zu\n",
           total_events * sizeof(xdaqs_list_mode_data));
    if (timeouts > 0) {
        printf(" Warning: %zu timeouts\n", timeouts);
    }

disconnect:
    printf("Disconnecting: %s\n", addr);
    int drc = xdaqs_ctrl_disconnect(handle);
    if (drc != 0) {
        printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
               xdaqs_strerror(drc));
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
