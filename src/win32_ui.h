#ifndef GAMEPULSE_WIN32_UI_H
#define GAMEPULSE_WIN32_UI_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "core.h"
#include <stdbool.h>

typedef struct {
    void (*get_config)(gp_config_t *out_cfg, void *user);
    bool (*save_and_apply)(const gp_config_t *new_cfg, void *user);
    void *user;
} gp_ui_callbacks_t;

/* Non-modal Settings window on caller's UI thread (Tray thread) */
void gp_ui_show_settings(const gp_ui_callbacks_t *cbs);
void gp_ui_close_settings(void);
bool gp_ui_is_dialog_message(MSG *msg);

/* Standalone Settings window (`gamepulse.exe --settings`) */
int gp_ui_run_standalone(const gp_ui_callbacks_t *cbs);

#endif /* GAMEPULSE_WIN32_UI_H */
