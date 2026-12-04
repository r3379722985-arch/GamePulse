#ifndef GAMEPULSE_WIN32_TRAY_H
#define GAMEPULSE_WIN32_TRAY_H

#include "win32_ui.h"
#include <stdbool.h>

#define GP_TRAY_STATE_IDLE   0
#define GP_TRAY_STATE_BOOST  1
#define GP_TRAY_STATE_PAUSED 2

typedef struct {
    void (*on_toggle_pause)(void *user);
    void (*on_open_config)(void *user);
    void (*on_open_latest_html)(void *user);
    void (*on_open_reports)(void *user);
    void (*on_exit)(void *user);
    void (*get_status_text)(char *out_buf, int cap, bool *out_paused, void *user);
    gp_ui_callbacks_t ui_cbs;
    bool start_visible;
    void *user;
} gp_tray_callbacks_t;

bool gp_tray_start(const gp_tray_callbacks_t *cbs);
void gp_tray_update_status(const char *utf8_tip, int tray_state);
void gp_tray_stop(void);
bool gp_tray_activate_existing(void);

#endif /* GAMEPULSE_WIN32_TRAY_H */
