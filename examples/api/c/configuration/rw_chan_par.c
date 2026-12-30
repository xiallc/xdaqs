/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file rw_chan_parameter.c
 * @brief Reads and writes a channel parameter
 */
#include <stdio.h>
#include <stdlib.h>

#include <xdaqs.h>

#define MAX_CHANNELS (16)

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("error: no controller IP address on command line\n");
        return EXIT_FAILURE;
    }

    xdaqs_handle handle;
    printf("Start log\n");
    int rc = xdaqs_log_start("info", "xdaqs_rw_chan_parameter.log");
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

    size_t num_channels;
    rc = xdaqs_ctrl_get_num_channels(handle, &num_channels);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_get_num_channels: [%i] %s\n",
               rc, xdaqs_strerror(rc));
        goto disconnect;
    }

    printf("Reading CHANNEL_CSRC values for all channels: %zu\n", num_channels);
    if (num_channels > MAX_CHANNELS) {
        printf("error: number of channels %zu exceeds maximum of %i\n",
               num_channels, MAX_CHANNELS);
        goto disconnect;
    }
    int values[MAX_CHANNELS];
    for (size_t channel = 0; channel < num_channels; channel++) {
        rc = xdaqs_chan_par_read_int(handle, channel, "CHANNEL_CSRC",
                                     &values[channel], 0);
        if (rc != 0) {
            printf("error: xdaqs_chan_par_read_int: [%i] %s\n",
                   rc, xdaqs_strerror(rc));
            goto disconnect;
        }
    }
    printf("Channel CHANNEL_CSRC\n");
    for (size_t c = 0; c < num_channels; c++) {
        printf("   %zu         %i\n", c, values[c]);
    }

    printf("Writing CHANNEL_CSRC value 1024 for all channels: %zu\n",
           num_channels);
    for (size_t channel = 0; channel < num_channels; channel++) {
        rc = xdaqs_chan_par_write_int(handle, channel, "CHANNEL_CSRC", 1024, 0);
        if (rc != 0) {
            printf("error: xdaqs_chan_par_write_int: [%i] %s\n",
                   rc, xdaqs_strerror(rc));
            goto disconnect;
        }
    }
    printf("Reading new CHANNEL_CSRC values for all channels: %zu\n",
           num_channels);
    for (size_t channel = 0; channel < num_channels; channel++) {
        rc = xdaqs_chan_par_read_int(handle, channel, "CHANNEL_CSRC",
                                     &values[channel], 0);
        if (rc != 0) {
            printf("error: xdaqs_chan_par_read_int: [%i] %s\n",
                   rc, xdaqs_strerror(rc));
            goto disconnect;
        }
    }
    printf("Channel CHANNEL_CSRC\n");
    for (size_t c = 0; c < num_channels; c++) {
        printf("   %zu         %i\n", c, values[c]);
    }

disconnect:
    printf("Disconnecting: %s\n", argv[1]);
    int drc = xdaqs_ctrl_disconnect(handle);
    if (drc != 0) {
        printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
               xdaqs_strerror(drc));
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}