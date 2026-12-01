#ifndef GAMEPULSE_WIN32_SYS_H
#define GAMEPULSE_WIN32_SYS_H

#include "core.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*gp_proc_enum_cb)(uint32_t pid, const char *proc_name, void *user);
typedef void (*gp_proc_cpu_cb)(uint32_t pid, const char *proc_name, uint64_t cpu_time_100ns, void *user);

typedef struct {
    void (*on_start)(uint32_t pid, const char *proc_name, void *user);
    void (*on_stop)(uint32_t pid, void *user);
    void (*on_present)(uint32_t pid, uint64_t qpc_ts, uint64_t qpc_freq, void *user);
    void (*on_monitor_ready)(bool etw_active, void *user);
    void *user;
} gp_monitor_callbacks_t;

void gp_win32_init_console(void);
bool gp_win32_is_admin(void);
uint32_t gp_win32_self_pid(void);
uint64_t gp_win32_now_ms(void);
uint64_t gp_win32_system_time_100ns(void);
uint32_t gp_win32_logical_cpu_count(void);
uint32_t gp_win32_get_free_ram_mb(uint32_t *out_total_mb);

bool gp_win32_acquire_single_instance(void);
void gp_win32_release_single_instance(void);

/* CPU topology & heterogeneous core detection (GetSystemCpuSetInformation) */
bool gp_win32_detect_cpu_topology(gp_cpu_topology_t *out_topo);

bool gp_win32_enum_processes(gp_proc_enum_cb cb, void *user);
bool gp_win32_scan_cpu_times(gp_proc_cpu_cb cb, void *user);
bool gp_win32_query_proc_name(uint32_t pid, char *out_name, size_t out_cap);

typedef enum {
    GP_RESTORE_OK = 0,
    GP_RESTORE_GONE = 1,
    GP_RESTORE_FAIL = 2
} gp_restore_res_t;

/* Native EcoQoS + Priority + Memory Priority + CPU Sets Pinning */
bool gp_win32_throttle_pid(uint32_t pid, bool enable_ecoqos, gp_throttle_prio_t prio,
                           bool enable_mem_prio, uint32_t mem_prio,
                           const uint32_t *cpu_set_ids, size_t cpu_set_count,
                           uint32_t *out_orig_prio, uint32_t *out_orig_mem_prio,
                           bool *out_ecoqos_applied, bool *out_cpu_sets_pinned);
gp_restore_res_t gp_win32_restore_pid(uint32_t pid, uint32_t orig_prio, uint32_t orig_mem_prio,
                                      bool restore_ecoqos, bool restore_cpu_sets,
                                      const char *expected_name);

/* Native Power Scheme management via powrprof.lib */
bool gp_win32_get_active_power_guid(char *out_guid, size_t out_cap);
bool gp_win32_get_active_power_name(char *out_name, size_t out_cap);
bool gp_win32_activate_game_power(const gp_config_t *cfg, char *out_prev_guid, size_t prev_cap);
bool gp_win32_set_power_guid(const char *guid_str);

typedef enum {
    GP_SNAP_NONE = 0,
    GP_SNAP_OK = 1,
    GP_SNAP_CORRUPT = 2
} gp_snap_load_res_t;

bool gp_win32_state_file_save(const gp_state_snapshot_t *snap);
gp_snap_load_res_t gp_win32_state_file_load(gp_state_snapshot_t *out_snap);
void gp_win32_state_file_clear(void);

/* ETW Kernel-Process + on-demand DXGI Present monitor */
int gp_win32_run_monitor(const gp_config_t *cfg, const gp_monitor_callbacks_t *cbs);
bool gp_win32_set_dxgi_trace(bool enable);
bool gp_win32_is_etw_active(void);
void gp_win32_request_stop(void);
bool gp_win32_is_stop_requested(void);
void gp_win32_signal_cleanup_done(void);
void gp_win32_wait_cleanup_done(uint32_t timeout_ms);

void *gp_win32_dir_watch_open(const char *file_path);
void gp_win32_dir_watch_next(void *watch_handle);
void gp_win32_dir_watch_close(void *watch_handle);

bool gp_win32_get_file_mtime(const char *path, uint64_t *out_mtime);
bool gp_win32_get_exe_dir(char *out_dir, size_t out_cap);

bool gp_win32_save_session_report(const char *game_name, const char *json_text, char *out_path, size_t out_cap);
void gp_win32_open_reports_folder(void);
void gp_win32_open_file_in_editor(const char *utf8_path);
void gp_win32_hide_console(void);

#endif /* GAMEPULSE_WIN32_SYS_H */
