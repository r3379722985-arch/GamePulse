#ifndef GAMEPULSE_WIN32_SYS_H
#define GAMEPULSE_WIN32_SYS_H

#include "core.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*gp_proc_enum_cb)(uint32_t pid, const char *proc_name, void *user);
typedef void (*gp_proc_enum_ex_cb)(uint32_t pid, const char *proc_name, const char *full_path, void *user);
typedef void (*gp_proc_cpu_cb)(uint32_t pid, const char *proc_name, uint64_t cpu_time_100ns, void *user);

typedef struct {
    void (*on_start)(uint32_t pid, const char *proc_name, void *user);
    void (*on_stop)(uint32_t pid, void *user);
    void (*on_present)(uint32_t pid, uint64_t swapchain_ptr, uint64_t qpc_ts, uint64_t qpc_freq, void *user);
    void (*on_monitor_ready)(bool etw_active, void *user);
    void (*on_foreground_pid)(uint32_t fg_pid, void *user);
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
void gp_win32_cleanup_sys_buffers(void);

/* CPU topology & heterogeneous core detection (GetSystemCpuSetInformation) */
bool gp_win32_detect_cpu_topology(gp_cpu_topology_t *out_topo);

bool gp_win32_enum_processes(gp_proc_enum_cb cb, void *user);
bool gp_win32_enum_processes_ex(gp_proc_enum_ex_cb cb, void *user);
bool gp_win32_query_proc_full_path(uint32_t pid, char *out_path, size_t out_cap);
bool gp_win32_scan_cpu_times(gp_proc_cpu_cb cb, void *user);
bool gp_win32_query_proc_name(uint32_t pid, char *out_name, size_t out_cap);

typedef enum {
    GP_RESTORE_OK = 0,
    GP_RESTORE_GONE = 1,
    GP_RESTORE_FAIL = 2
} gp_restore_res_t;

/* Native EcoQoS + CPU Priority + Memory Priority + Disk I/O Priority + CPU Sets */
bool gp_win32_throttle_pid(uint32_t pid, bool enable_ecoqos, gp_throttle_prio_t prio,
                           bool enable_mem_prio, uint32_t mem_prio,
                           bool enable_io_prio, uint32_t io_prio,
                           const uint32_t *cpu_set_ids, size_t cpu_set_count,
                           uint32_t *out_orig_prio, uint32_t *out_orig_mem_prio,
                           uint32_t *out_orig_io_prio, bool *out_ecoqos_applied,
                           bool *out_cpu_sets_pinned, bool *out_io_prio_applied);
gp_restore_res_t gp_win32_restore_pid(uint32_t pid, uint32_t orig_prio, uint32_t orig_mem_prio,
                                      uint32_t orig_io_prio, bool restore_ecoqos,
                                      bool restore_cpu_sets, bool restore_io_prio,
                                      const char *expected_name);

/* AC / Battery Power Status & Optional MSI Afterburner Profile CLI */
bool gp_win32_can_throttle_io_prio(void);
bool gp_win32_set_high_res_timer(bool enable, uint32_t *out_period_100ns);
uint32_t gp_win32_query_page_faults(uint32_t pid);
bool gp_win32_is_on_ac_power(void);
bool gp_win32_trigger_afterburner_profile(const char *ab_path, uint32_t profile_num);

/* UAC-Free Task Scheduler Auto-Start */
bool gp_win32_install_autostart(bool highest_privileges);
bool gp_win32_uninstall_autostart(void);
bool gp_win32_is_autostart_installed(void);
int  gp_win32_autostart_mode(void); /* 0=none, 1=TaskScheduler, 2=HKCU Run */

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
void gp_win32_set_tracked_game_pids(const uint32_t *pids, size_t count);
void *gp_win32_load_app_icon(int cx, int cy);
void *gp_win32_load_app_icon_id(uint32_t res_id, int cx, int cy);
bool gp_win32_is_system_dark_mode(void);
void gp_win32_format_local_time(char *out, size_t cap);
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
bool gp_win32_get_exe_path(char *out_path, size_t out_cap);

bool gp_win32_save_session_report(const char *game_name, const char *json_text,
                                  const char *html_text, char *out_json_path, size_t json_cap,
                                  char *out_html_path, size_t html_cap);
bool gp_win32_read_text_file(const char *utf8_path, char **out_buf);
bool gp_win32_find_latest_json_reports(char *out_older, size_t cap_a, char *out_newer, size_t cap_b);
bool gp_win32_open_latest_html_report(void);
void gp_win32_open_reports_folder(void);
void gp_win32_open_file_in_editor(const char *utf8_path);
void gp_win32_hide_console(void);


typedef struct {
    char json_path[GP_MAX_PATH_UTF8];
    char html_path[GP_MAX_PATH_UTF8];
    char date_str[24];
    bool has_html;
} gp_report_file_t;

typedef struct {
    char exe_name[GP_MAX_NAME_LEN];
    char display_name[96];
    char full_path[GP_MAX_PATH_UTF8];
} gp_steam_game_t;

size_t gp_win32_list_json_reports(gp_report_file_t *out_list, size_t max_items);
void gp_win32_open_path(const char *utf8_path);
bool gp_win32_copy_text_to_clipboard(void *hwnd_owner, const char *utf8_text);
size_t gp_win32_scan_steam_games(gp_steam_game_t *out_games, size_t max_games);

#endif /* GAMEPULSE_WIN32_SYS_H */
