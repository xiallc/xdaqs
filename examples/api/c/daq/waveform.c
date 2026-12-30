/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file acq_adc_waveform.c
 * @brief Starts an ADC waveform run and collects waveforms at completion
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <xdaqs.h>

#define NUMOF(x) (sizeof(x) / sizeof((x)[0]))

int main(int argc, char *argv[]) {
    const char* addr = NULL;
    double period = 1.0;
    size_t count = 1;

    for (int arg = 1; arg < argc; ++arg) {
        char* endptr = NULL;
        if (argv[arg][0] == '-') {
            if (argv[arg][2] != '\0') {
                printf("error: invalid option: %s\n", argv[arg]);
                return EXIT_FAILURE;
            }
            switch (argv[arg][1]) {
                case 'h':
                    printf("%s [-p seconds] [-c count] ip-address\n", argv[0]);
                    printf("   -p seconds: period in second, eg 3.5 seconds\n");
                    printf("   -c count: number of waveforms per channel\n");
                    return EXIT_SUCCESS;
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
                case 'c':
                    ++arg;
                    if (arg == argc) {
                        printf("error: missing count\n");
                        return EXIT_FAILURE;
                    }
                    count = strtoul(argv[arg], &endptr, 0);
                    if (endptr != NULL) {
                        if (count == 0 || *endptr != '\0') {
                            printf("error: invalid count: %s\n", argv[arg]);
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
    int rc = xdaqs_log_start("info", "xdaqs_c_waveform.log");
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

    xdaqs_buffer_data* waveform = NULL;
    size_t max_wfm_length;

    rc = xdaqs_ctrl_wfm_max_length(handle, &max_wfm_length);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_wfm_max_length: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }

    waveform = malloc(max_wfm_length);
    if (waveform == NULL) {
         /* We are forcing the error code here in our example so the
          * disconnect path prints a suitable message. Your
          * application will have better ways to manage this type of
          * error. */
        rc = -902;
        printf("error: xdaqs_ctrl_wfm_max_length: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }

    xdaqs_channel channels[5] = {0, 1, 3, 6, 7};
    size_t num_channels = NUMOF(channels);
    char channel_str[50];

    channel_str[0] = '\0';
    for (size_t c = 0; c < num_channels; c++) {
        sprintf(&channel_str[strlen(channel_str)], " %zu%s",
                channels[c], (c == num_channels - 1) ? "" : ", ");
    }

    printf("ADC waveform run starting for channels:%s:\n", channel_str);
    printf("Collecting %zu waveforms per channel\n", count);
    rc = xdaqs_ctrl_wfm_run_start_chans(handle, channels, num_channels,
                                        count,
                                        period);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_wfm_run_start_chans: [%i] %s\n",
               rc, xdaqs_strerror(rc));
        goto disconnect;
    }

    printf("Reading ADC waveforms for channels%s:\n", channel_str);

    const size_t num_wfms = count * num_channels;

    size_t wfm = 0;
    while (wfm < num_wfms) {
        int bytes_read =
            xdaqs_ctrl_wfm_read(handle, waveform, max_wfm_length, timeout);
        if (bytes_read == 0) {
            bool active = xdaqs_ctrl_run_active(handle, xdaqs_run_wfm);
            if (active) {
                continue;
            }
            break;
        }
        if (bytes_read < 0) {
            printf("error: xdaqs_ctrl_wfm_read: [%i] %s\n", bytes_read,
                   xdaqs_strerror(bytes_read));
            goto disconnect;
        }
        int channel;
        int bits;    /* ADC resolution in bits */
        int msps;    /* ADC sampling speed in mega samples per second */
        int cps;     /* Clocks per sample */
        size_t data_length;
        const xdaqs_wfm_data* wfm_data;
        rc = xdaqs_wfm_get_channel(waveform, &channel);
        if (rc < 0) {
            printf("error: xdaqs_wfm_get_channel: [%i] %s\n", rc,
                   xdaqs_strerror(bytes_read));
            goto disconnect;
        }
        rc = xdaqs_wfm_get_bits(waveform, &bits);
        if (rc < 0) {
            printf("error: xdaqs_wfm_get_bits: [%i] %s\n", rc,
                   xdaqs_strerror(bytes_read));
            goto disconnect;
        }
        rc = xdaqs_wfm_get_msps(waveform, &msps);
        if (rc < 0) {
            printf("error: xdaqs_wfm_get_msps: [%i] %s\n", rc,
                   xdaqs_strerror(bytes_read));
            goto disconnect;
        }
        rc = xdaqs_wfm_get_cps(waveform, &cps);
        if (rc < 0) {
            printf("error: xdaqs_wfm_get_cps: [%i] %s\n", rc,
                   xdaqs_strerror(bytes_read));
            goto disconnect;
        }
        rc = xdaqs_wfm_get_data_length(waveform, &data_length);
        if (rc < 0) {
            printf("error: xdaqs_wfm_get_data_length: [%i] %s\n", rc,
                   xdaqs_strerror(bytes_read));
            goto disconnect;
        }
        rc = xdaqs_wfm_get_data(waveform, &wfm_data);
        if (rc < 0) {
            printf("error: xdaqs_wfm_get_data: [%i] %s\n", rc,
                   xdaqs_strerror(bytes_read));
            goto disconnect;
        }
        wfm++;
        printf("Waveform: %3zu: Channel: %2i, Bits: %2i, MSPS: %3i, CPS: %4i Data Length: %zu\n",
               wfm, channel, bits, msps, cps, data_length);
    }
    printf("Number of waveforms read: %zu of %zu\n", wfm, num_wfms);
    if (wfm != num_wfms) {
        printf(" Error: not all waveforms read\n");
    }

disconnect:
    free(waveform);
    printf("Disconnecting: %s\n", addr);
    int drc = xdaqs_ctrl_disconnect(handle);
    if (drc != 0) {
        printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
               xdaqs_strerror(drc));
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
