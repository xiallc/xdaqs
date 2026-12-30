/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

#include <acutest/acutest.h>

#include <stdlib.h>
#include <string.h>

#include <xdaqs.h>

#define MSGLEN (256)
static char errmsg[MSGLEN];

static char* tst_msg(char* msg, const unsigned int len, const int code_a, const int code_b)
{
    memset(msg, 0, len);
    snprintf(msg, len, "Error %i != Expected %i", code_a, code_b);
    return msg;
}

void test_xdaqs_ctrl_get_num_channels(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        size_t num_chans = 0;
        int rc = xdaqs_ctrl_get_num_channels(handle, &num_chans);
        TEST_CHECK(num_chans == 0);
    }
}

void test_xdaqs_ctrl_connect(void)
{
    TEST_CASE("Null Address");
    {
        xdaqs_handle handle;
        int rc = xdaqs_ctrl_connect(NULL, 0, &handle);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_disconnect(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_disconnect(handle);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_runs_stop(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_runs_stop(handle);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_run_active(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        bool active = xdaqs_ctrl_run_active(handle, xdaqs_run_any);
        TEST_CHECK(active == false);
    }
}

void test_xdaqs_ctrl_lm_run_start(void)
{
    TEST_CASE("Null Interface");
    {
        xdaqs_handle handle = 0;
        int rc = xdaqs_ctrl_lm_run_start(handle, 1.0, NULL);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_lm_read(void)
{
    TEST_CASE("Null Pointers");
    {
        xdaqs_handle handle = 0;
        int rc = xdaqs_ctrl_lm_read(handle, NULL, 0, 0.);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_mca_max_length(void) {
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        size_t length;
        int rc = xdaqs_ctrl_mca_max_length(handle, &length);
        TEST_CHECK(rc != 0);
    }
    TEST_CASE("Null Pointer");
    {
        xdaqs_handle handle = 0;
        int rc = xdaqs_ctrl_mca_max_length(handle, NULL);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_mca_run_start(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_mca_run_start(handle, 1.0, 1, false);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_mca_read(void)
{
    TEST_CASE("Null Pointers");
    {
        xdaqs_handle handle = 0;
        int rc = xdaqs_ctrl_mca_read(
            handle, NULL, 1, XDAQS_TIMEOUT_FOREVER);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_wfm_max_length(void) {
    TEST_CASE("Invalid Controller");
    {
        xdaqs_handle handle = -1;
        size_t length;
        int rc = xdaqs_ctrl_wfm_max_length(handle, &length);
        TEST_CHECK(rc != 0);
    }
    TEST_CASE("Null Pointer");
    {
        xdaqs_handle handle = 0;
        int rc = xdaqs_ctrl_wfm_max_length(handle, NULL);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_wfm_run_start(void)
{
    TEST_CASE("Invalid Controller");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_wfm_run_start(handle, 1.0, 1);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_wfm_read(void)
{
    TEST_CASE("Null Pointers");
    {
        xdaqs_handle handle = 0;
        int rc = xdaqs_ctrl_wfm_read(handle, NULL, 1, 0
                                     );
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_evt_stats_read(void)
{
    TEST_CASE("Null Pointers");
    {
        xdaqs_handle handle = 0;
        int rc = xdaqs_ctrl_evt_stats_read(
            handle, NULL, NULL, XDAQS_TIMEOUT_FOREVER);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_par_read(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_par_read(handle, "TEST", NULL, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_par_read_int(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int val;
        int rc = xdaqs_ctrl_par_read_int(handle, "TEST", &val, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_par_read_uint(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        unsigned int val;
        int rc = xdaqs_ctrl_par_read_uint(handle, "TEST", &val, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_par_read_real(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = 0;
        double val;
        int rc = xdaqs_ctrl_par_read_real(handle, "TEST", &val, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_chan_par_read(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_chan_par_read(handle, 0, "TEST", NULL, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_chan_par_read_int(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_chan_par_read_int(handle, 0, "TEST", NULL, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_chan_par_read_uint(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_chan_par_read_uint(handle, 0, "TEST", NULL, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_chan_par_read_real(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_chan_par_read_real(handle, 0, "TEST", NULL, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_par_write(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_par_write(handle, "TEST", "val", 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_par_write_int(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_par_write_int(handle, "TEST", 1, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_par_write_uint(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_par_write_uint(handle, "TEST", 1, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_ctrl_par_write_real(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_ctrl_par_write_real(handle, "TEST", 1.0, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_chan_par_write(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_chan_par_write(handle, 0, "TEST", "val", 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_chan_par_write_int(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_chan_par_write_int(handle, 0, "TEST", 1, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_chan_par_write_uint(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_chan_par_write_uint(handle, 0, "TEST", 1, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_chan_par_write_real(void)
{
    TEST_CASE("Invalid Controller ID");
    {
        xdaqs_handle handle = -1;
        int rc = xdaqs_chan_par_write_real(handle, 0, "TEST", 1.0, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_mib_get(void)
{
    TEST_CASE("Null Path");
    {
        int rc = xdaqs_mib_get(NULL, NULL, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_mib_get_int(void)
{
    TEST_CASE("Null Path");
    {
        int val;
        int rc = xdaqs_mib_get_int(NULL, &val);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_mib_get_real(void)
{
    TEST_CASE("Null Path");
    {
        double val;
        int rc = xdaqs_mib_get_real(NULL, &val);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_mib_set(void)
{
    TEST_CASE("Null Path");
    {
        int rc = xdaqs_mib_set(NULL, "test_val");
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_mib_set_int(void)
{
    TEST_CASE("Null Path");
    {
        int rc = xdaqs_mib_set_int(NULL, 1);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_mib_set_real(void)
{
    TEST_CASE("Null Path");
    {
        int rc = xdaqs_mib_set_real(NULL, 1.0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_mib_query(void)
{
    TEST_CASE("Null Pointers");
    {
        int rc = xdaqs_mib_query(NULL, NULL, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_cfg_get(void)
{
    TEST_CASE("Null Path");
    {
        int rc = xdaqs_cfg_get(NULL, NULL, 0);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_cfg_get_int(void)
{
    TEST_CASE("Null Path");
    {
        int val;
        int rc = xdaqs_cfg_get_int(NULL, &val);
        TEST_CHECK(rc != 0);
    }
}

void test_xdaqs_cfg_get_real(void)
{
    TEST_CASE("Null Path");
    {
        double val;
        int rc = xdaqs_cfg_get_real(NULL, &val);
        TEST_CHECK(rc != 0);
    }
}

TEST_LIST = {
    {"xdaqs_ctrl_get_num_channels", test_xdaqs_ctrl_get_num_channels},
    {"xdaqs_ctrl_runs_stop", test_xdaqs_ctrl_runs_stop},
    {"xdaqs_ctrl_run_active", test_xdaqs_ctrl_run_active},
    {"xdaqs_ctrl_lm_run_start", test_xdaqs_ctrl_lm_run_start},
    {"xdaqs_ctrl_lm_read", test_xdaqs_ctrl_lm_read},
    {"xdaqs_ctrl_mca_run_start", test_xdaqs_ctrl_mca_run_start},
    {"xdaqs_ctrl_mca_read", test_xdaqs_ctrl_mca_read},
    {"xdaqs_ctrl_wfm_run_start", test_xdaqs_ctrl_wfm_run_start},
    {"xdaqs_ctrl_wfm_read", test_xdaqs_ctrl_wfm_read},
    {"xdaqs_ctrl_evt_stats_read", test_xdaqs_ctrl_evt_stats_read},
    {"xdaqs_ctrl_par_read", test_xdaqs_ctrl_par_read},
    {"xdaqs_ctrl_par_read_int", test_xdaqs_ctrl_par_read_int},
    {"xdaqs_ctrl_par_read_uint", test_xdaqs_ctrl_par_read_uint},
    {"xdaqs_ctrl_par_read_real", test_xdaqs_ctrl_par_read_real},
    {"xdaqs_chan_par_read", test_xdaqs_chan_par_read},
    {"xdaqs_chan_par_read_int", test_xdaqs_chan_par_read_int},
    {"xdaqs_chan_par_read_uint", test_xdaqs_chan_par_read_uint},
    {"xdaqs_chan_par_read_real", test_xdaqs_chan_par_read_real},
    {"xdaqs_ctrl_par_write", test_xdaqs_ctrl_par_write},
    {"xdaqs_ctrl_par_write_int", test_xdaqs_ctrl_par_write_int},
    {"xdaqs_ctrl_par_write_uint", test_xdaqs_ctrl_par_write_uint},
    {"xdaqs_ctrl_par_write_real", test_xdaqs_ctrl_par_write_real},
    {"xdaqs_chan_par_write", test_xdaqs_chan_par_write},
    {"xdaqs_chan_par_write_int", test_xdaqs_chan_par_write_int},
    {"xdaqs_chan_par_write_uint", test_xdaqs_chan_par_write_uint},
    {"xdaqs_chan_par_write_real", test_xdaqs_chan_par_write_real},
    {"xdaqs_mib_get", test_xdaqs_mib_get},
    {"xdaqs_mib_get_int", test_xdaqs_mib_get_int},
    {"xdaqs_mib_get_real", test_xdaqs_mib_get_real},
    {"xdaqs_mib_set", test_xdaqs_mib_set},
    {"xdaqs_mib_set_int", test_xdaqs_mib_set_int},
    {"xdaqs_mib_set_real", test_xdaqs_mib_set_real},
    {"xdaqs_mib_query", test_xdaqs_mib_query},
    {"xdaqs_cfg_get", test_xdaqs_cfg_get},
    {"xdaqs_cfg_get_int", test_xdaqs_cfg_get_int},
    {"xdaqs_cfg_get_real", test_xdaqs_cfg_get_real},
    {NULL, NULL}
};
