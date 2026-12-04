#ifndef GAMEPULSE_WIN32_UI_H
#define GAMEPULSE_WIN32_UI_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "core.h"
#include <stdbool.h>

#define GP_UI_MAX_THROTTLED_NAMES 32

typedef struct {
    bool boost_active;
    bool paused;
    bool etw_active;
    bool is_admin;
    bool on_ac;
    char active_game[GP_MAX_NAME_LEN];
    size_t throttled_count;
    size_t watched_game_count;
    char throttled_names[GP_UI_MAX_THROTTLED_NAMES][GP_MAX_NAME_LEN];
    size_t throttled_name_count;
    uint32_t free_ram_mb;
    uint32_t total_ram_mb;
    char power_name[128];
    char cpu_topo[128];
    gp_topo_kind_t topo_kind;
    uint32_t topo_total;
    uint32_t topo_primary;
    size_t topo_bg;
    bool gpu_available;
    bool gpu_sample_valid;
    char gpu_name[96];
    uint32_t gpu_temp_c;
    uint32_t gpu_core_mhz;
    double gpu_power_w;
    double gpu_power_limit_w;
    char gpu_throttle_str[128];
    uint64_t gpu_throttle_mask;
    char cfg_path[GP_MAX_PATH_UTF8];
} gp_ui_live_status_t;

typedef struct {
    void (*get_bundle)(gp_config_bundle_t *out_bundle, void *user);
    bool (*save_and_apply_bundle)(const gp_config_bundle_t *new_bundle, void *user);
    void (*get_live_status)(gp_ui_live_status_t *out_st, bool sample_gpu, void *user);
    size_t (*get_logs)(gp_log_entry_t *out_logs, size_t max_items, void *user);
    void (*clear_logs)(void *user);
    void (*on_toggle_pause)(void *user);
    void (*on_open_config)(void *user);
    void (*on_open_latest_html)(void *user);
    void (*on_open_reports)(void *user);
    void (*on_exit)(void *user);
    void *user;
} gp_ui_callbacks_t;

/* Non-modal Desktop App window on caller's UI thread (Tray thread) */
void gp_ui_show_main(const gp_ui_callbacks_t *cbs, int initial_tab);
void gp_ui_close_main(void);
bool gp_ui_is_dialog_message(MSG *msg);

/* Standalone Desktop window (`gamepulse.exe --settings`) */
int gp_ui_run_standalone(const gp_ui_callbacks_t *cbs, int initial_tab);

#endif /* GAMEPULSE_WIN32_UI_H */
