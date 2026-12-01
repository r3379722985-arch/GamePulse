#ifndef GAMEPULSE_CORE_H
#define GAMEPULSE_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GP_VERSION          "0.5.7"
#define GP_MAX_NAME_LEN     64
#define GP_MAX_PATH_UTF8    1024
#define GP_MAX_LIST_ITEMS   128
#define GP_MAX_ACTIVE_GAMES 64
#define GP_MAX_THROTTLED    512
#define GP_MAX_GUID_STR     64
#define GP_MAX_CPU_SETS     256
#define GP_FT_HIST_BUCKETS  5000   /* 0.0 ms .. 499.9 ms at 0.1 ms resolution */
#define GP_MAX_SUSPECT_HOGS 8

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
    bool enable_cpu_sets;
    bool switch_power_plan;
    bool extreme_power_tweaks;
    bool enable_gpu_telemetry;
    bool enable_frametime_etw;
    bool enable_hog_detector;
    bool hot_reload_config;
    bool save_session_reports;
    gp_throttle_prio_t throttle_priority;
    uint32_t throttle_mem_priority;
    uint32_t stutter_threshold_ms;
    char power_plan_name[GP_MAX_NAME_LEN];
    uint32_t fallback_poll_ms;
    uint32_t telemetry_interval_ms;
} gp_config_t;

typedef struct {
    uint32_t pid;
    uint32_t orig_priority;
    uint32_t orig_mem_priority;
    bool ecoqos_applied;
    bool cpu_sets_pinned;
    char name[GP_MAX_NAME_LEN];
} gp_throttled_entry_t;

typedef struct {
    uint32_t pid;
    uint64_t last_present_qpc;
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
} gp_session_stats_t;

/* Config */
void gp_config_init_defaults(gp_config_t *cfg);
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
                               uint32_t orig_mem_priority, bool ecoqos_applied,
                               bool cpu_sets_pinned, const char *proc_name);
bool gp_state_remove_throttled(gp_state_t *st, uint32_t pid);
bool gp_state_is_throttled(const gp_state_t *st, uint32_t pid);
void gp_state_clear_throttled(gp_state_t *st);

/* Frametime Histogram & Stutter Attribution */
void gp_ft_reset(gp_frametime_stats_t *ft);
bool gp_ft_record_ms(gp_frametime_stats_t *ft, double dt_ms, uint32_t stutter_threshold_ms);
void gp_ft_attribute_stutter(gp_frametime_stats_t *ft, const gp_gpu_sample_t *last_gpu,
                             uint32_t free_ram_mb);
bool gp_ft_compute_summary(const gp_frametime_stats_t *ft, gp_frametime_summary_t *out);

/* Session Telemetry, Suspect Hog Tracking & JSON Report */
void gp_session_reset(gp_session_stats_t *ss, const char *game_name, uint64_t now_ms, uint32_t free_ram_mb);
void gp_session_record_sample(gp_session_stats_t *ss, const gp_gpu_sample_t *gpu,
                              uint32_t free_ram_mb, size_t throttled_count);
void gp_session_record_hog(gp_session_stats_t *ss, const char *proc_name,
                           double cpu_pct, bool during_stutter);
void gp_format_throttle_mask(uint64_t mask, char *out, size_t cap);
const char *gp_session_verdict(const gp_session_stats_t *ss);
size_t gp_session_format_json(const gp_session_stats_t *ss, const char *gpu_name, char *out, size_t cap);

bool gp_is_valid_guid_str(const char *s);

typedef struct {
    char prev_power_guid[GP_MAX_GUID_STR];
    gp_throttled_entry_t throttled[GP_MAX_THROTTLED];
    size_t throttled_count;
} gp_state_snapshot_t;

/* Crash-Safe State Snapshot (Power GUID + Throttled PIDs) */
size_t gp_snapshot_format(const gp_state_snapshot_t *snap, char *out, size_t cap);
bool gp_snapshot_parse(gp_state_snapshot_t *snap, const char *text);


#endif /* GAMEPULSE_CORE_H */
