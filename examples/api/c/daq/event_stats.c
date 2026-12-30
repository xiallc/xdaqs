/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file acq_event_stats.c
 * @brief Starts an MCA run and collects run statistics at completion
 */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include <xdaqs.h>

#define MAX_CHANNELS (16)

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

    const xdaqs_timeout timeout = 0.500; /* or 1/2 second */
    xdaqs_handle handle;

    printf("Start log\n");
    int rc = xdaqs_log_start("info", "xdaqs_c_event_stats.log");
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

    size_t num_channels;
    rc = xdaqs_ctrl_get_num_channels(handle, &num_channels);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_get_num_channels: [%i] %s\n",
               rc, xdaqs_strerror(rc));
        goto disconnect;
    }

    printf("MCA run start: Channels: %zu  Duration: %5.3f Period: %5.3f\n",
           num_channels, duration, duration);

    rc = xdaqs_ctrl_mca_run_start(handle, duration, duration, false);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_mca_run_start: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }

    printf("Reading run stats captured during the MCA run:\n");

    size_t total_stats = 0;
    xdaqs_ctrl_evt_stats ctrl_evt_stats;
    xdaqs_channel_evt_stats channel_evt_stats[MAX_CHANNELS];

    printf("Run time: %6.3f  Event Count: %8" PRIu64 "  Channel 0 ICR: %6.3f ",
           0., (uint64_t) 0UL, 0.);
    fflush(stdout);

    while (xdaqs_ctrl_run_active(handle, xdaqs_run_mca)) {
        rc = xdaqs_ctrl_evt_stats_read(handle, &ctrl_evt_stats,
                                       channel_evt_stats,
                                       timeout);
        if (rc == 0) {
            /* Timeout or end of run? */
            continue;
        }
        if (rc < 0) {
            printf("error: xdaqs_ctrl_evt_stats_read: [%i] %s\n", rc,
                   xdaqs_strerror(rc));
            goto disconnect;
        }
        printf("\rRun time: %6.3f  Event Count: %8" PRIu64 "  Channel 0 ICR: %6.3f ",
               ctrl_evt_stats.run_time, ctrl_evt_stats.in_events,
               channel_evt_stats[0].icr);
        fflush(stdout);
        total_stats++;
    }

    printf("\nNumber of run statistic entries read: %zu\n", total_stats);

disconnect:
    printf("Disconnecting: %s\n", addr);
    int drc = xdaqs_ctrl_disconnect(handle);
    if (drc != 0) {
        printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
               xdaqs_strerror(drc));
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
