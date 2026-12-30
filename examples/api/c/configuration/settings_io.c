/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

/** @file par_import_export.c
 * @brief Exports and imports a parameter settings file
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
    int rc = xdaqs_log_start("info", "xdaqs_par_import_export.log");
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

    printf("Export parameters to file\n");
    rc = xdaqs_ctrl_par_export(handle, "xdaqs_par_import_export.json");
    if (rc != 0) {
        printf("error: xdaqs_par_export_ctrl: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }

    rc = xdaqs_ctrl_par_write_uint(handle, "UDP_PAUSE", 18, 0);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_par_write_uint: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }
    unsigned int value;
    rc = xdaqs_ctrl_par_read_uint(handle, "UDP_PAUSE", &value, 0);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_par_read_uint: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }
    printf("Set UDP_PAUSE to %i\n", value);

    rc = xdaqs_ctrl_par_import(handle, handle, "xdaqs_par_import_export.json");
    if (rc != 0) {
        printf("error: xdaqs_ctrl_par_import: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }
    rc = xdaqs_ctrl_par_read_uint(handle, "UDP_PAUSE", &value, 0);
    if (rc != 0) {
        printf("error: xdaqs_ctrl_par_read_uint: [%i] %s\n", rc,
               xdaqs_strerror(rc));
        goto disconnect;
    }
    printf("Import set UDP_PAUSE to %i\n", value);

disconnect:
    printf("Disconnecting: %s\n", argv[1]);
    int drc = xdaqs_ctrl_disconnect(handle);
    if (drc != 0) {
        printf("error: xdaqs_ctrl_disconnect: [%i] %s\n", drc,
               xdaqs_strerror(drc));
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
