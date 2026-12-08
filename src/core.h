#ifndef GAMEPULSE_CORE_H
#define GAMEPULSE_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GP_VERSION          "1.1.9"
#define GP_MAX_NAME_LEN     64
#define GP_MAX_PATH_UTF8    1024
#define GP_MAX_LIST_ITEMS   128
#define GP_MAX_ACTIVE_GAMES 64
#define GP_MAX_THROTTLED    512
#define GP_MAX_GUID_STR     64
#define GP_MAX_CPU_SETS     256
#define GP_FT_HIST_BUCKETS  5000   /* 0.0 ms .. 499.9 ms at 0.1 ms resolution */
#define GP_MAX_SUSPECT_HOGS 8
#define GP_MAX_TIMELINE_PTS 360
#define GP_MAX_PROFILES     32
#define GP_MAX_EXTRA_THROTTLE 32
#define GP_LOG_MAX_ENTRIES  200
#define GP_LOG_MSG_LEN      160

/* UI Theme modes */
#define GP_THEME_AUTO       0u
#define GP_THEME_LIGHT      1u
#define GP_THEME_DARK       2u

/* Action log severity levels */
#define GP_LOG_INFO         0u
#define GP_LOG_BOOST        1u
#define GP_LOG_WARN         2u

/* Official NVIDIA NVML clock throttle reason bitmask */
#define GP_THROTTLE_GPU_IDLE         0x0000000000000001ULL
#define GP_THROTTLE_APP_CLOCKS       0x0000000000000002ULL
#define GP_THROTTLE_SW_POWER_CAP     0x0000000000000004ULL
#define GP_THROTTLE_HW_SLOWDOWN      0x0000000000000008ULL
#define GP_THROTTLE_SYNC_BOOST       0x0000000000000010ULL
#define GP_THROTTLE_SW_THERMAL       0x0000000000000020ULL
#define GP_THROTTLE_HW_THERMAL       0x0000000000000040ULL
#define GP_THROTTLE_HW_POWER_BRAKE   0x0000000000000080ULL
#define GP_THROTTLE_DISPLAY_CLOCK    0x0000000000000100ULL

/* Win32 MEMORY_PRIORITY_* values */
#define GP_MEM_PRIO_KEEP         0u
#define GP_MEM_PRIO_VERY_LOW     1u
#define GP_MEM_PRIO_LOW          2u
#define GP_MEM_PRIO_BELOW_NORMAL 4u
#define GP_MEM_PRIO_NORMAL       5u

/* Win32 NT IO_PRIORITY_HINT values (ProcessIoPriority = 33) */
#define GP_IO_PRIO_VERY_LOW      0u
#define GP_IO_PRIO_LOW           1u
#define GP_IO_PRIO_NORMAL        2u
#define GP_IO_PRIO_KEEP          255u

typedef enum {
    GP_PRIO_KEEP = 0,
    GP_PRIO_BELOW_NORMAL = 1,
    GP_PRIO_IDLE = 2
} gp_throttle_prio_t;

typedef enum {
    GP_TOPO_UNKNOWN = 0,
    GP_TOPO_HOMOGENEOUS = 1,
    GP_TOPO_HYBRID_ECORE = 2,
    GP_TOPO_MULTI_CCD = 3
} gp_topo_kind_t;

typedef struct {
    uint32_t id;
    uint8_t efficiency_class;
    uint8_t llc_index;
    uint8_t core_index;
} gp_cpu_set_entry_t;

typedef struct {
    gp_topo_kind_t kind;
    uint32_t total_logical;
    uint32_t primary_count;
    uint32_t bg_ids[GP_MAX_CPU_SETS];
    size_t bg_count;
    char summary[128];
} gp_cpu_topology_t;

typedef struct {
    char games[GP_MAX_LIST_ITEMS][GP_MAX_NAME_LEN];
    size_t game_count;

    char throttle_apps[GP_MAX_LIST_ITEMS][GP_MAX_NAME_LEN];
    size_t throttle_count;

    char user_protect[GP_MAX_LIST_ITEMS][GP_MAX_NAME_LEN];
    size_t user_protect_count;

    bool enable_ecoqos;
    bool enable_mem_priority;
    bool enable_io_priority;
    bool enable_cpu_sets;
    bool enable_focus_aware;
    bool enable_high_res_timer;
    bool switch_power_plan;
    bool only_boost_power_on_ac;
    bool extreme_power_tweaks;
    bool enable_gpu_telemetry;
    bool enable_frametime_etw;
    bool enable_hog_detector;
    bool hot_reload_config;
    bool save_session_reports;
    bool save_html_reports;
    gp_throttle_prio_t throttle_priority;
    uint32_t throttle_mem_priority;
    uint32_t throttle_io_priority;
    uint32_t stutter_threshold_ms;
    char power_plan_name[GP_MAX_NAME_LEN];
    uint32_t afterburner_game_profile; /* 0 = disabled, 1..5 */
    uint32_t afterburner_idle_profile; /* 0 = disabled, 1..5 */
    char afterburner_path[GP_MAX_PATH_UTF8];
    uint32_t ui_theme;
    uint32_t fallback_poll_ms;
    uint32_t telemetry_interval_ms;
} gp_config_t;

typedef struct {
    char game_name[GP_MAX_NAME_LEN];
    bool has_stutter_threshold_ms;
    uint32_t stutter_threshold_ms;
    bool has_extreme_power_tweaks;
    bool extreme_power_tweaks;
    bool has_ab_game_profile;
    uint32_t afterburner_game_profile;
    bool has_ab_idle_profile;
    uint32_t afterburner_idle_profile;
    bool has_high_res_timer;
    bool enable_high_res_timer;
    char extra_throttle[GP_MAX_EXTRA_THROTTLE][GP_MAX_NAME_LEN];
    size_t extra_throttle_count;
} gp_game_profile_t;

typedef struct {
    gp_config_t base_cfg;
    gp_game_profile_t profiles[GP_MAX_PROFILES];
    size_t profile_count;
} gp_config_bundle_t;

typedef struct {
    uint32_t pid;
    uint32_t orig_priority;
    uint32_t orig_mem_priority;
    uint32_t orig_io_priority;
    bool ecoqos_applied;
    bool cpu_sets_pinned;
    bool io_prio_applied;
    bool focus_lifted;
    bool orig_captured;
    char name[GP_MAX_NAME_LEN];
} gp_throttled_entry_t;

typedef struct {
    uint32_t pid;
    uint64_t primary_swapchain;
    uint64_t last_present_qpc;
    uint32_t last_page_faults;
    uint32_t recent_pf_delta;
    char name[GP_MAX_NAME_LEN];
} gp_game_entry_t;

typedef struct {
    gp_game_entry_t active_games[GP_MAX_ACTIVE_GAMES];
    size_t active_game_count;

    gp_throttled_entry_t throttled[GP_MAX_THROTTLED];
    size_t throttled_count;

    bool boost_active;
} gp_state_t;

typedef enum {
    GP_ACT_NONE = 0,
    GP_ACT_ENTER_BOOST = 1,
    GP_ACT_EXIT_BOOST = 2,
    GP_ACT_THROTTLE_PID = 3
} gp_action_t;

typedef struct {
    bool valid;
    uint32_t temp_c;
    uint32_t core_mhz;
    uint32_t mem_mhz;
    uint32_t power_mw;
    uint32_t power_limit_mw;
    uint32_t gpu_util_pct;
    uint32_t mem_util_pct;
    uint64_t throttle_mask;
} gp_gpu_sample_t;

typedef struct {
    uint32_t hist[GP_FT_HIST_BUCKETS];
    uint64_t total_frames;
    double sum_ms;
    double max_ms;
    double ema_ms;
    uint32_t stutter_count;
    uint32_t stutter_gpu_thermal;
    uint32_t stutter_gpu_power;
    uint32_t stutter_ram_low;
    uint32_t stutter_cpu_hog;
    uint32_t stutter_page_faults;
} gp_frametime_stats_t;

typedef struct {
    bool valid;
    double avg_fps;
    double low_1_fps;
    double low_01_fps;
    double avg_ms;
    double p99_ms;
    double max_ms;
} gp_frametime_summary_t;

typedef struct {
    char name[GP_MAX_NAME_LEN];
    double peak_cpu_pct;
    uint32_t hits;
    bool during_stutter;
} gp_hog_entry_t;

typedef struct {
    uint32_t elapsed_sec;
    uint32_t fps_x10;
    uint32_t gpu_core_mhz;
    uint32_t gpu_temp_c;
    uint32_t gpu_power_w_x10;
    uint32_t stutters;
    uint8_t throttle_flags; /* bit0=PowerCap, bit1=Thermal/HW */
} gp_timeline_point_t;

typedef struct {
    char game_name[GP_MAX_NAME_LEN];
    uint64_t start_ms;
    uint64_t end_ms;
    uint32_t start_free_ram_mb;
    uint32_t min_free_ram_mb;
    size_t peak_throttled_count;

    uint32_t gpu_samples;
    uint32_t active_gpu_samples;
    uint64_t sum_temp_c;
    uint32_t max_temp_c;
    uint64_t sum_core_mhz;
    uint32_t min_core_mhz;
    uint32_t max_core_mhz;
    uint64_t sum_power_mw;
    uint32_t max_power_mw;
    uint32_t power_limit_mw;

    uint32_t power_cap_hits;
    uint32_t thermal_hits;
    uint32_t hw_slowdown_hits;

    gp_frametime_stats_t ft;
    gp_hog_entry_t hogs[GP_MAX_SUSPECT_HOGS];
    size_t hog_count;
    gp_timeline_point_t timeline[GP_MAX_TIMELINE_PTS];
    size_t timeline_count;
} gp_session_stats_t;

/* Config & Per-Game Profiles ([profile:game.exe]) */
void gp_config_init_defaults(gp_config_t *cfg);
void gp_config_bundle_init(gp_config_bundle_t *b);
bool gp_config_bundle_parse_text(gp_config_bundle_t *b, const char *text);
bool gp_config_bundle_load_file(gp_config_bundle_t *b, const char *path);
size_t gp_config_bundle_format_ini(const gp_config_bundle_t *b, char *out, size_t cap);
bool gp_config_bundle_save_file(const gp_config_bundle_t *b, const char *path);
const gp_game_profile_t *gp_config_find_profile(const gp_config_bundle_t *b, const char *game_name);
void gp_config_resolve_for_game(const gp_config_bundle_t *b, const char *game_name, gp_config_t *out_cfg);
bool gp_config_parse_text(gp_config_t *cfg, const char *text);
bool gp_config_load_file(gp_config_t *cfg, const char *path);
size_t gp_config_format_ini(const gp_config_t *cfg, char *out, size_t cap);
bool gp_config_save_file(const gp_config_t *cfg, const char *path);

/* Guardrails & Matching */
bool gp_str_ieq(const char *a, const char *b);
bool gp_wildcard_imatch(const char *pattern, const char *str);
const char *gp_basename(const char *path);
bool gp_is_hard_protected(const char *proc_name);
bool gp_is_protected(const gp_config_t *cfg, const char *proc_name);
bool gp_is_watched_game(const gp_config_t *cfg, const char *proc_name);
bool gp_is_throttle_target(const gp_config_t *cfg, const char *proc_name);

/* CPU Topology Analysis (Intel Hybrid E-Core / AMD Multi-CCD) */
void gp_topology_analyze(const gp_cpu_set_entry_t *entries, size_t count, gp_cpu_topology_t *out);

/* State Machine */
void gp_state_init(gp_state_t *st);
gp_action_t gp_state_on_proc_start(gp_state_t *st, const gp_config_t *cfg,
                                   uint32_t pid, uint32_t self_pid, const char *proc_name);
gp_action_t gp_state_on_proc_stop(gp_state_t *st, uint32_t pid);
bool gp_state_is_active_game_pid(const gp_state_t *st, uint32_t pid);
gp_game_entry_t *gp_state_find_game(gp_state_t *st, uint32_t pid);
gp_action_t gp_state_prune_unwatched_games(gp_state_t *st, const gp_config_t *cfg);
bool gp_state_record_throttled(gp_state_t *st, uint32_t pid, uint32_t orig_priority,
                               uint32_t orig_mem_priority, uint32_t orig_io_priority,
                               bool ecoqos_applied, bool cpu_sets_pinned,
                               bool io_prio_applied, const char *proc_name);
bool gp_state_remove_throttled(gp_state_t *st, uint32_t pid);
bool gp_state_is_throttled(const gp_state_t *st, uint32_t pid);
void gp_state_clear_throttled(gp_state_t *st);

/* Frametime Histogram & Stutter Attribution */
void gp_ft_reset(gp_frametime_stats_t *ft);
bool gp_game_accept_present(gp_game_entry_t *ge, uint64_t swapchain_ptr,
                            uint64_t qpc_ts, uint64_t qpc_freq, double *out_dt_ms);
bool gp_ft_record_ms(gp_frametime_stats_t *ft, double dt_ms, uint32_t stutter_threshold_ms);
void gp_ft_attribute_stutter(gp_frametime_stats_t *ft, const gp_gpu_sample_t *last_gpu,
                             uint32_t free_ram_mb);
void gp_ft_attribute_stutter_ex(gp_frametime_stats_t *ft, const gp_gpu_sample_t *last_gpu,
                                uint32_t free_ram_mb, uint32_t page_fault_delta);
bool gp_ft_compute_summary(const gp_frametime_stats_t *ft, gp_frametime_summary_t *out);

/* Session Telemetry, Suspect Hog Tracking & JSON Report */
void gp_session_reset(gp_session_stats_t *ss, const char *game_name, uint64_t now_ms, uint32_t free_ram_mb);
void gp_session_record_sample(gp_session_stats_t *ss, const gp_gpu_sample_t *gpu,
                              uint32_t free_ram_mb, size_t throttled_count);
void gp_session_record_timeline(gp_session_stats_t *ss, uint32_t elapsed_sec,
                                uint32_t fps_x10, const gp_gpu_sample_t *gpu,
                                uint32_t stutter_delta);
void gp_session_record_hog(gp_session_stats_t *ss, const char *proc_name,
                           double cpu_pct, bool during_stutter);
void gp_format_throttle_mask(uint64_t mask, char *out, size_t cap);
const char *gp_session_verdict(const gp_session_stats_t *ss);
size_t gp_session_format_json(const gp_session_stats_t *ss, const char *gpu_name, char *out, size_t cap);

bool gp_is_valid_guid_str(const char *s);

typedef struct {
    char prev_power_guid[GP_MAX_GUID_STR];
    uint32_t afterburner_idle_profile;
    char afterburner_path[GP_MAX_PATH_UTF8];
    gp_throttled_entry_t throttled[GP_MAX_THROTTLED];
    size_t throttled_count;
} gp_state_snapshot_t;

typedef struct {
    bool valid;
    char game[GP_MAX_NAME_LEN];
    char gpu_name[96];
    uint64_t duration_sec;
    uint32_t ram_min_free_mb;
    uint64_t total_frames;
    double avg_fps;
    double low_1_fps;
    double low_01_fps;
    double avg_ms;
    double p99_ms;
    uint32_t stutter_spikes;
    uint32_t gpu_samples;
    uint32_t avg_temp_c;
    uint32_t max_temp_c;
    uint32_t avg_core_mhz;
    uint32_t min_core_mhz;
    double avg_power_w;
    double power_cap_pct;
    double thermal_pct;
    char verdict[256];
} gp_report_summary_t;

/* Report JSON Parser & A/B Session Comparison (--compare) */
bool gp_report_parse_json(const char *json_text, gp_report_summary_t *out);
size_t gp_report_format_compare(const gp_report_summary_t *a, const char *label_a,
                                const gp_report_summary_t *b, const char *label_b,
                                char *out, size_t cap);

/* Windows Task Scheduler XML Generator (UAC-Free Admin Auto-Start) */
size_t gp_format_autostart_xml(const char *exe_path, const char *work_dir,
                               bool highest_privileges, char *out, size_t cap);

/* Crash-Safe State Snapshot (Power GUID + Throttled PIDs) */
void gp_state_build_snapshot(const gp_state_t *st, const char *saved_power_guid,
                             uint32_t ab_idle_profile, const char *ab_path,
                             gp_state_snapshot_t *out_snap);
size_t gp_snapshot_format(const gp_state_snapshot_t *snap, char *out, size_t cap);
bool gp_snapshot_parse(gp_state_snapshot_t *snap, const char *text);



/* In-Memory Action Log Ring Buffer (zero disk I/O) */
typedef struct {
    uint32_t seq;
    uint8_t level;
    char time_str[12];
    char text[GP_LOG_MSG_LEN];
} gp_log_entry_t;

typedef struct {
    gp_log_entry_t entries[GP_LOG_MAX_ENTRIES];
    size_t head;
    size_t count;
    uint32_t next_seq;
} gp_log_ring_t;

void gp_log_init(gp_log_ring_t *ring);
void gp_log_push(gp_log_ring_t *ring, uint8_t level, const char *time_str, const char *text);
size_t gp_log_copy_recent(const gp_log_ring_t *ring, gp_log_entry_t *out, size_t max_items);
void gp_log_clear(gp_log_ring_t *ring);

/* Per-Game Profile CRUD */
bool gp_config_bundle_upsert_profile(gp_config_bundle_t *b, const gp_game_profile_t *prof);
bool gp_config_bundle_remove_profile(gp_config_bundle_t *b, const char *game_name);

/* Pure-C Steam VDF / ACF Manifest Parsers */
size_t gp_parse_steam_library_paths(const char *vdf_text, char out_paths[][GP_MAX_PATH_UTF8], size_t max_paths);
bool gp_parse_steam_acf_meta(const char *acf_text, char *out_name, size_t name_cap,
                             char *out_installdir, size_t dir_cap, uint32_t *out_appid);
bool gp_is_non_game_helper_exe(const char *exe_name);
bool gp_is_steam_non_game_appid(uint32_t appid);
bool gp_win32_prio_should_lower(uint32_t cur_prio_class, gp_throttle_prio_t target);

#endif /* GAMEPULSE_CORE_H */
