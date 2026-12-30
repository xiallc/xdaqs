/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file acq_mca.c
 * @brief Starts an MCA run and collects MCA data at completion
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <xdaqs.h>

int main(int argc, char *argv[]) {
    const char* addr = NULL;
    double duration = 3.0;
    double period = 3.0;

    for (int arg = 1; arg < argc; ++arg) {
        char* endptr = NULL;
        if (argv[arg][0] == '-') {
            if (argv[arg][2] != '\0') {
                printf("error: invalid option: %s\n", argv[arg]);
                return EXIT_FAILURE;
            }
            switch (argv[arg][1]) {
                case 'h':
                    printf("%s [-d seconds] [-p seconds] ip-address\n", argv[0]);
                    printf("   -d seconds: duration in seconds, eg 3.5 seconds\n");
                    printf("   -p seconds: period in second, eg 0.5 seconds\n");
                    return EXIT_SUCCESS;
                case 'd':
                    ++arg;
                    if (arg == argc) {
                        printf("error: missing duration\n");
                        return EXIT_FAILURE;
                    }
                    duration = strtod(argv[arg], &endptr);
                    if (endptr != NULL) {
                        if (period == 0 || *endptr != '\0') {
                            printf("error: invalid duration: %s\n", argv[arg]);
                            return EXIT_FAILURE;
                        }
                    }
                    break;
                case 'p':
                    ++arg;
                    if (arg == argc) {
                        printf("error: missing period\n");
                        return EXIT_FAILURE;
                    }
                    period = strtod(argv[arg], &endptr);
                    if (endptr != NULL) {
                        if (period == 0 || *endptr != '\0') {
                            printf("error: invalid period: %s\n", argv[arg]);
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

    const xdaqs_timeout timeout = 0.250; /* or a 1/4 second */
    xdaqs_handle handle;

    printf("Start log\n");
    int rc = xdaqs_log_start("info", "xdaqs_c_mca.log");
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

    /* Allocate enough memory to read a full length MCA */

    xdaqs_buffer_data* histogram = NULL;
    size_t max_histogram_length;

    rc = xdaqs_ctrl_mca_max_length(handle, &max_histogram_length);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_mca_max_length: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }

    histogram = malloc(max_histogram_length);
    if (histogram == NULL) {
         /* We are forcing the error code here in our example so the
          * disconnect path prints a suitable message. Your
          * application will have better ways to manage this type of
          * error. */
        rc = -902;
        printf("error: xdaqs_ctrl_mca_max_length: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }

    /* An MCA histogram per channel */

    size_t num_channels;

    rc = xdaqs_ctrl_get_num_channels(handle, &num_channels);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_get_num_channels: [%i] %s\n",
               rc, xdaqs_strerror(rc));
        goto disconnect;
    }

    printf("MCA run start: Channels: %zu  Duration: %3.3fs  Period: %3.3f\n",
           num_channels, duration, period);
    fflush(stdout);

    /* Start collecting histograms */

    rc = xdaqs_ctrl_mca_run_start(handle, duration, period, false);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_mca_run_start: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }

    const size_t total_histograms = (duration / period) * num_channels;
    size_t num_histograms = 0;
    size_t timeouts = 0;
    bool print_header = true;

    /* A blocking read will return 0 when the run ends, check if the
     * run is still active. The timeout lets you have a keep alive in
     * a thread reading the MCA data. The timeout depends on the
     * network and resources your system has.
     *
     * In this example the histograms will be sent once the run
     * ends */

    while (num_histograms < total_histograms) {
        if (print_header) {
            printf("Reading MCA histogram: %2zu: ", num_histograms + 1);
            fflush(stdout);
            print_header = false;
        }

        int bytes_read = xdaqs_ctrl_mca_read(handle, histogram,
                                             max_histogram_length,
                                             timeout);
        if (bytes_read < 0) {
            printf("error: xdaqs_ctrl_mca_read: [%i] %s\n", rc,
                   xdaqs_strerror(bytes_read));
            goto disconnect;
        }
        /* 0 bytes means a timeout or the end of the run? A timeout is
         * fine, it depends on the frequency histograms are recieved.
         * We need to wait until the histograms we are after all
         * arrive */
        if (bytes_read == 0) {
            continue;
        }

        ++num_histograms;
        print_header = true;

        int channel;
        size_t data_length;
        const xdaqs_mca_data* mca_data;
        rc = xdaqs_mca_get_channel(histogram, &channel);
        if (rc != 0) {
            printf("error: xdaqs_mca_get_channel: [%i] %s\n", rc,
                   xdaqs_strerror(rc));
            goto disconnect;
        }
        rc = xdaqs_mca_get_data_length(histogram, &data_length);
        if (rc != 0) {
            printf("error: xdaqs_mca_get_data_length: [%i] %s\n", rc,
                   xdaqs_strerror(rc));
            goto disconnect;
        }
        rc = xdaqs_mca_get_data(histogram, &mca_data);
        if (rc != 0) {
            printf("error: xdaqs_mca_get_data: [%i] %s\n", rc,
                   xdaqs_strerror(rc));
            goto disconnect;
        }
        printf("Channel: %2i, Bytes Read: %i, Data Length: %zu\n",
               channel, bytes_read, data_length);
    }

    printf("Number of histograms read: %zu\n", num_histograms);
    if (timeouts > 0) {
        printf(" Warning: %zu timeouts\n", timeouts);
    }

disconnect:
    free(histogram);
    printf("Disconnecting: %s\n", addr);
    int drc = xdaqs_ctrl_disconnect(handle);
    if (drc != 0) {
        printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
               xdaqs_strerror(drc));
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
