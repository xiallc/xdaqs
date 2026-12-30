/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 XIA LLC, All rights reserved. */

#ifndef XDAQS_H
#define XDAQS_H

#include <float.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "os_compat.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef XIA_XDAQS_WINDOWS
#define DEPRECATED(x, y, z)                                                   \
    __pragma(message("warning: " y " will be deprecated on " z)) x
#else
#define DO_PRAGMA(m) _Pragma(#m)
#define DEPRECATED(x, y, z)                                                   \
    DO_PRAGMA(message("warning: " y " will be deprecated on " z)) x
#endif

typedef uint32_t xdaqs_handle;
typedef size_t xdaqs_channel;
typedef int xdaqs_result;

typedef uint8_t xdaqs_buffer_data;
typedef uint8_t xdaqs_list_mode_data;
typedef uint32_t xdaqs_mca_data;
typedef uint16_t xdaqs_wfm_data;

typedef double xdaqs_timeout;
#define XDAQS_TIMEOUT_FOREVER (0.0)
#define XDAQS_TIMEOUT_NO_WAIT (DBL_MAX)

typedef struct {
    int channel;
    double live_time;
    uint64_t in_events;
    uint64_t out_events;
    uint64_t pass_pileup;
    double ftdt;
    double icr;
    double ocr;
    double dead_time;
    double oor;
} xdaqs_channel_evt_stats;

typedef struct {
    xdaqs_handle handle;
    uint32_t run_id;
    #define XDAQS_CTRL_EVT_STATS_ACTIVE(_es) (((_es).run_flags & (1U << 0)) != 0)
    #define XDAQS_CTRL_EVT_STATS_START(_es) (((_es).run_flags & (1U << 1)) != 0)
    #define XDAQS_CTRL_EVT_STATS_END(_es) (((_es).run_flags & (1U << 2)) != 0)
    uint32_t run_flags;
    double run_time;
    size_t run_index;
    uint64_t in_events;
    uint64_t out_events;
} xdaqs_ctrl_evt_stats;

enum xdaqs_run_type {
    xdaqs_run_any,
    xdaqs_run_lm,
    xdaqs_run_mca,
    xdaqs_run_wfm
};

#define XDAQS_CTRL_WAVEFORM_ACTIVE(_flags) (((_flags) & (1U << 0)) != 0)
#define XDAQS_CTRL_WAVEFORM_START(_flags) (((_flags) & (1U << 1)) != 0)
#define XDAQS_CTRL_WAVEFORM_END(_flags) (((_flags) & (1U << 2)) != 0)

/* Miscellaneous */
XDAQS_EXPORT const char* XDAQS_API xdaqs_strerror(const int error_code);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_log_start(const char* log_level,
                                                    const char* log_file);

/* Handle */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_group(xdaqs_handle handle);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_number(xdaqs_handle handle);

/* Connection */
XDAQS_EXPORT void XDAQS_API xdaqs_ctrl_invalidate_handle(xdaqs_handle* handle);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_connect(const char* device,
                                                       const int lm_port,
                                                       xdaqs_handle* handle);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_disconnect(xdaqs_handle handle);

/* Information */
XDAQS_EXPORT int XDAQS_API xdaqs_ctrl_get_num_channels(xdaqs_handle handle,
                                                       size_t* num_channels);

/* Parameters */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_export(xdaqs_handle handle,
                                                          const char* file);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_import(xdaqs_handle handle,
                                                          xdaqs_handle source,
                                                          const char* file);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_sync(xdaqs_handle handle,
                                                        const char* mode);

XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_read(xdaqs_handle handle,
                                                        const char* label,
                                                        char* val,
                                                        size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_read_int(xdaqs_handle handle,
                                                            const char* label,
                                                            int* val,
                                                            size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_read_uint(xdaqs_handle handle,
                                                             const char* label,
                                                             unsigned int* val,
                                                             size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_read_real(xdaqs_handle handle,
                                                             const char* label,
                                                             double* val,
                                                             size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_read(xdaqs_handle handle,
                                                        xdaqs_channel channel,
                                                        const char* label,
                                                        char* val,
                                                        size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_read_int(xdaqs_handle handle,
                                                            xdaqs_channel channel,
                                                            const char* label,
                                                            int* val,
                                                            size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_read_uint(xdaqs_handle handle,
                                                             xdaqs_channel channel,
                                                             const char* label,
                                                             unsigned int* val,
                                                             size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_read_real(xdaqs_handle handle,
                                                    xdaqs_channel channel,
                                                    const char* label,
                                                    double* val,
                                                    size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_write(xdaqs_handle handle,
                                                         const char* label,
                                                         const char* val,
                                                         size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_write_int(xdaqs_handle handle,
                                                             const char* label, int val,
                                                             size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_write_uint(xdaqs_handle handle,
                                                              const char* label,
                                                              unsigned int val,
                                                              size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_par_write_real(xdaqs_handle handle,
                                                              const char* label,
                                                              double val,
                                                              size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_write(xdaqs_handle handle,
                                                         xdaqs_channel channel,
                                                         const char* label,
                                                         const char* val,
                                                         size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_write_int(xdaqs_handle handle,
                                                             xdaqs_channel channel,
                                                             const char* label, int val,
                                                             size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_write_uint(xdaqs_handle handle,
                                                              xdaqs_channel channel,
                                                              const char* label,
                                                              unsigned int val,
                                                              size_t offset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_chan_par_write_real(xdaqs_handle handle,
                                                              xdaqs_channel channel,
                                                              const char* label,
                                                              double val,
                                                              size_t offset);

/* Run control */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_runs_stop(xdaqs_handle handle);
/* Returns false on error the run active state */
XDAQS_EXPORT bool XDAQS_API xdaqs_ctrl_run_active(xdaqs_handle handle,
                                                  enum xdaqs_run_type type);

/* List Mode */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_lm_run_start(xdaqs_handle handle,
                                                            double duration,
                                                            const char* iface);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_lm_read(xdaqs_handle handle,
                                                       xdaqs_list_mode_data* events,
                                                       size_t num_event_data_bytes,
                                                       xdaqs_timeout timeout);

/* MCA data inspection */
XDAQS_EXPORT size_t XDAQS_API xdaqs_mca_header_size();
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_run_id(const void* waveform, int* run_id);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_run_flags(const void* waveform, uint32_t* run_flags);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_run_index(const void* waveform, int* run_index);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_channel(const void* histogram,
                                                          int* num_channels);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_time(const void* histogram,
                                                       uint64_t* time);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_count(const void* histogram,
                                                              uint64_t* count);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_overflow(const void* histogram,
                                                                 uint64_t* overflows);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_pileup(const void* histogram,
                                                               uint64_t* pileups);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_rate(const void* histogram,
                                                             size_t* rate);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_event_peak_rate(const void* histogram,
                                                                  size_t* peak_rate);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_data_length(const void* histogram,
                                                              size_t* data_length);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mca_get_data(const void* histogram,
                                                       const xdaqs_mca_data** data);

/* MCA */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_run_start(xdaqs_handle handle,
                                                             double duration,
                                                             double period,
                                                             bool reset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_run_start_chans(xdaqs_handle handle,
                                                                   xdaqs_channel* channels,
                                                                   size_t num_channels,
                                                                   double duration,
                                                                   double period,
                                                                   bool reset);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_max_length(xdaqs_handle handle,
                                                              size_t* length);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_mca_read(xdaqs_handle handle,
                                                        xdaqs_buffer_data* mca,
                                                        size_t histogram_length,
                                                        xdaqs_timeout timeout);

/* Waveform data inspection */
XDAQS_EXPORT size_t XDAQS_API xdaqs_wfm_header_size();
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_run_id(const void* waveform, int* run_id);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_run_flags(const void* waveform, uint32_t* run_flags);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_run_index(const void* waveform, int* run_index);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_channel(const void* waveform, int* channel);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_bits(const void* waveform, int* bits);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_msps(const void* waveform, int* msps);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_cps(const void* waveform, int* cps);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_data_length(const void* waveform, size_t* data_length);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_wfm_get_data(const void* waveform, const xdaqs_wfm_data** data);

/* Waveform */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_wfm_run_start(xdaqs_handle handle,
                                                             size_t count,
                                                             double period);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_wfm_run_start_chans(xdaqs_handle handle,
                                                                   xdaqs_channel* channels,
                                                                   size_t num_channels,
                                                                   size_t count,
                                                                   double period);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_wfm_max_length(xdaqs_handle handle,
                                                              size_t* length);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_wfm_read(xdaqs_handle handle,
                                                        xdaqs_buffer_data* wfm,
                                                        size_t wfm_length,
                                                        xdaqs_timeout timeout);

/* Event statistics */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_ctrl_evt_stats_read(xdaqs_handle handle,
                                                              xdaqs_ctrl_evt_stats* handle_stats,
                                                              xdaqs_channel_evt_stats* chan_stats,
                                                              xdaqs_timeout timeout);

/* MIB */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_get(const char* path, char* val,
                                                  size_t length);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_get_int(const char* path, int* val);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_get_real(const char* path, double* val);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_set(const char* path, const char* val);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_set_int(const char* path, int val);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_set_real(const char* path, double val);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_mib_query(const char* query, char* resp,
                                                    size_t length);

/* Configuration */
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_cfg_get(const char* path, char* val,
                                                  size_t length);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_cfg_get_int(const char* path, int* val);
XDAQS_EXPORT xdaqs_result XDAQS_API xdaqs_cfg_get_real(const char* path, double* val);

#ifdef __cplusplus
}
#endif

#endif /* XDAQS_H */
