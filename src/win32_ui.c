#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "win32_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#endif

#define IDC_CHK_ECOQOS      2001
#define IDC_CHK_MEMPRIO     2002
#define IDC_CHK_POWER       2003
#define IDC_CHK_EXTREME     2004
#define IDC_CHK_NVML        2005
#define IDC_CHK_REPORTS     2006
#define IDC_CHK_HOTRELOAD   2007
#define IDC_CHK_CPUSETS     2008
#define IDC_CHK_FRAMETIME   2009
#define IDC_CHK_HOGS        2012
#define IDC_CHK_IOPRIO      2013
#define IDC_CHK_AC_ONLY     2014
#define IDC_CHK_HTML        2015
#define IDC_CMB_CPUPRIO     2010
#define IDC_CMB_MEMPRIO     2011
#define IDC_CMB_IOPRIO      2016
#define IDC_EDT_GAMES       2020
#define IDC_EDT_THROTTLE    2021
#define IDC_EDT_PROTECT     2022
#define IDC_BTN_SAVE        2030
#define IDC_BTN_RESET       2031
#define IDC_BTN_CLOSE       2032

typedef struct {
    gp_ui_callbacks_t cbs;
    gp_config_t base_cfg;
    HFONT font;
    int dpi;
    bool standalone;
} ui_state_t;

static HWND g_settings_hwnd = NULL;
static bool g_class_registered = false;

static int get_system_dpi(void) {
    HDC hdc = GetDC(NULL);
    int dpi = 96;
    if (hdc) {
        int d = GetDeviceCaps(hdc, LOGPIXELSX);
        if (d > 0) dpi = d;
        ReleaseDC(NULL, hdc);
    }
    return dpi;
}

static int sx(int px, int dpi) {
    return MulDiv(px, dpi, 96);
}

static HFONT create_ui_font(int dpi) {
    NONCLIENTMETRICSW ncm;
    memset(&ncm, 0, sizeof(ncm));
    ncm.cbSize = (UINT)sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, ncm.cbSize, &ncm, 0)) {
        return CreateFontIndirectW(&ncm.lfMessageFont);
    }
    return CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

static void set_ctrl_font(HWND hwnd, HFONT font) {
    if (hwnd && font) SendMessageW(hwnd, WM_SETFONT, (WPARAM)font, TRUE);
}

static HWND make_ctrl(HWND parent, ui_state_t *st, const WCHAR *cls, const WCHAR *text,
                      DWORD style, DWORD ex_style, int x, int y, int w, int h, int id) {
    int d = st->dpi;
    HWND ctrl = CreateWindowExW(ex_style, cls, text, style | WS_CHILD | WS_VISIBLE,
                                sx(x, d), sx(y, d), sx(w, d), sx(h, d),
                                parent, (HMENU)(INT_PTR)id,
                                GetModuleHandleW(NULL), NULL);
    set_ctrl_font(ctrl, st->font);
    return ctrl;
}

static void populate_edit_from_list(HWND hwnd, int id,
                                    const char arr[][GP_MAX_NAME_LEN], size_t count) {
    size_t cap = count * (GP_MAX_NAME_LEN + 4) + 16;
    char *utf8 = (char *)calloc(1, cap);
    size_t pos = 0;
    size_t i;

    if (!utf8) return;
    for (i = 0; i < count; i++) {
        size_t len = strlen(arr[i]);
        if (pos + len + 3 >= cap) break;
        memcpy(utf8 + pos, arr[i], len);
        pos += len;
        if (i + 1 < count) {
            utf8[pos++] = '\r';
            utf8[pos++] = '\n';
        }
    }
    utf8[pos] = '\0';

    {
        int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
        if (wlen > 0) {
            WCHAR *wbuf = (WCHAR *)calloc((size_t)wlen, sizeof(WCHAR));
            if (wbuf) {
                MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wbuf, wlen);
                SetDlgItemTextW(hwnd, id, wbuf);
                free(wbuf);
            }
        }
    }
    free(utf8);
}

static void read_edit_into_section(HWND hwnd, int id, const char *section_hdr,
                                   char *out_buf, size_t out_cap, size_t *io_pos) {
    HWND h_edt = GetDlgItem(hwnd, id);
    int wlen;
    WCHAR *wbuf;
    int ulen;
    char *ubuf;
    size_t hlen = strlen(section_hdr);

    if (*io_pos + hlen + 2 < out_cap) {
        memcpy(out_buf + *io_pos, section_hdr, hlen);
        *io_pos += hlen;
        out_buf[(*io_pos)++] = '\n';
        out_buf[*io_pos] = '\0';
    }
    if (!h_edt) return;

    wlen = GetWindowTextLengthW(h_edt);
    if (wlen <= 0) return;

    wbuf = (WCHAR *)calloc((size_t)wlen + 1, sizeof(WCHAR));
    if (!wbuf) return;
    GetWindowTextW(h_edt, wbuf, wlen + 1);

    ulen = WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, NULL, 0, NULL, NULL);
    if (ulen > 1) {
        ubuf = (char *)calloc((size_t)ulen + 1, 1);
        if (ubuf) {
            size_t copy_len;
            WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, ubuf, ulen, NULL, NULL);
            copy_len = strlen(ubuf);
            if (*io_pos + copy_len + 2 >= out_cap) {
                copy_len = (out_cap > *io_pos + 2) ? (out_cap - *io_pos - 2) : 0;
            }
            if (copy_len > 0) {
                memcpy(out_buf + *io_pos, ubuf, copy_len);
                *io_pos += copy_len;
                out_buf[(*io_pos)++] = '\n';
                out_buf[*io_pos] = '\0';
            }
            free(ubuf);
        }
    }
    free(wbuf);
}

static void load_cfg_into_ui(HWND hwnd, const gp_config_t *cfg) {
    int cpu_idx = 1;
    int mem_idx = 0;

    CheckDlgButton(hwnd, IDC_CHK_ECOQOS,    cfg->enable_ecoqos ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_MEMPRIO,   (cfg->enable_mem_priority && cfg->throttle_mem_priority != GP_MEM_PRIO_KEEP) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_POWER,     cfg->switch_power_plan ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_EXTREME,   cfg->extreme_power_tweaks ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_NVML,      cfg->enable_gpu_telemetry ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_REPORTS,   cfg->save_session_reports ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_HOTRELOAD, cfg->hot_reload_config ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_CPUSETS,   cfg->enable_cpu_sets ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_FRAMETIME, cfg->enable_frametime_etw ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_HOGS,      cfg->enable_hog_detector ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_IOPRIO,    (cfg->enable_io_priority && cfg->throttle_io_priority <= GP_IO_PRIO_LOW) ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_AC_ONLY,   cfg->only_boost_power_on_ac ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CHK_HTML,      cfg->save_html_reports ? BST_CHECKED : BST_UNCHECKED);
    SendDlgItemMessageW(hwnd, IDC_CMB_IOPRIO, CB_SETCURSEL,
                        (WPARAM)((cfg->throttle_io_priority == GP_IO_PRIO_LOW) ? 1 : 0), 0);

    if (cfg->throttle_priority == GP_PRIO_KEEP) cpu_idx = 0;
    else if (cfg->throttle_priority == GP_PRIO_IDLE) cpu_idx = 2;
    SendDlgItemMessageW(hwnd, IDC_CMB_CPUPRIO, CB_SETCURSEL, (WPARAM)cpu_idx, 0);

    if (cfg->throttle_mem_priority == GP_MEM_PRIO_LOW) mem_idx = 1;
    else if (cfg->throttle_mem_priority == GP_MEM_PRIO_BELOW_NORMAL) mem_idx = 2;
    SendDlgItemMessageW(hwnd, IDC_CMB_MEMPRIO, CB_SETCURSEL, (WPARAM)mem_idx, 0);

    populate_edit_from_list(hwnd, IDC_EDT_GAMES,    cfg->games, cfg->game_count);
    populate_edit_from_list(hwnd, IDC_EDT_THROTTLE, cfg->throttle_apps, cfg->throttle_count);
    populate_edit_from_list(hwnd, IDC_EDT_PROTECT,  cfg->user_protect, cfg->user_protect_count);
}

static void collect_ui_into_cfg(HWND hwnd, const gp_config_t *base, gp_config_t *out) {
    LRESULT cpu_sel;
    LRESULT mem_sel;
    char *lists_ini;
    size_t pos = 0;

    *out = *base;
    out->enable_ecoqos        = (IsDlgButtonChecked(hwnd, IDC_CHK_ECOQOS) == BST_CHECKED);
    out->enable_mem_priority  = (IsDlgButtonChecked(hwnd, IDC_CHK_MEMPRIO) == BST_CHECKED);
    out->switch_power_plan    = (IsDlgButtonChecked(hwnd, IDC_CHK_POWER) == BST_CHECKED);
    out->extreme_power_tweaks = (IsDlgButtonChecked(hwnd, IDC_CHK_EXTREME) == BST_CHECKED);
    out->enable_gpu_telemetry = (IsDlgButtonChecked(hwnd, IDC_CHK_NVML) == BST_CHECKED);
    out->save_session_reports = (IsDlgButtonChecked(hwnd, IDC_CHK_REPORTS) == BST_CHECKED);
    out->hot_reload_config    = (IsDlgButtonChecked(hwnd, IDC_CHK_HOTRELOAD) == BST_CHECKED);
    out->enable_cpu_sets      = (IsDlgButtonChecked(hwnd, IDC_CHK_CPUSETS) == BST_CHECKED);
    out->enable_frametime_etw = (IsDlgButtonChecked(hwnd, IDC_CHK_FRAMETIME) == BST_CHECKED);
    out->enable_hog_detector    = (IsDlgButtonChecked(hwnd, IDC_CHK_HOGS) == BST_CHECKED);
    out->enable_io_priority     = (IsDlgButtonChecked(hwnd, IDC_CHK_IOPRIO) == BST_CHECKED);
    out->only_boost_power_on_ac = (IsDlgButtonChecked(hwnd, IDC_CHK_AC_ONLY) == BST_CHECKED);
    out->save_html_reports      = (IsDlgButtonChecked(hwnd, IDC_CHK_HTML) == BST_CHECKED);
    out->throttle_io_priority   = (SendDlgItemMessageW(hwnd, IDC_CMB_IOPRIO, CB_GETCURSEL, 0, 0) == 1)
                                      ? GP_IO_PRIO_LOW : GP_IO_PRIO_VERY_LOW;

    cpu_sel = SendDlgItemMessageW(hwnd, IDC_CMB_CPUPRIO, CB_GETCURSEL, 0, 0);
    if (cpu_sel == 0) out->throttle_priority = GP_PRIO_KEEP;
    else if (cpu_sel == 2) out->throttle_priority = GP_PRIO_IDLE;
    else out->throttle_priority = GP_PRIO_BELOW_NORMAL;

    mem_sel = SendDlgItemMessageW(hwnd, IDC_CMB_MEMPRIO, CB_GETCURSEL, 0, 0);
    if (mem_sel == 1) out->throttle_mem_priority = GP_MEM_PRIO_LOW;
    else if (mem_sel == 2) out->throttle_mem_priority = GP_MEM_PRIO_BELOW_NORMAL;
    else out->throttle_mem_priority = GP_MEM_PRIO_VERY_LOW;

    {
        size_t cap = (size_t)(GetWindowTextLengthW(GetDlgItem(hwnd, IDC_EDT_GAMES)) +
                              GetWindowTextLengthW(GetDlgItem(hwnd, IDC_EDT_THROTTLE)) +
                              GetWindowTextLengthW(GetDlgItem(hwnd, IDC_EDT_PROTECT)) + 64) * 4u;
        if (cap < 4096u) cap = 4096u;
        lists_ini = (char *)calloc(1, cap);
        if (lists_ini) {
            read_edit_into_section(hwnd, IDC_EDT_GAMES,    "[games]",    lists_ini, cap, &pos);
            read_edit_into_section(hwnd, IDC_EDT_THROTTLE, "[throttle]", lists_ini, cap, &pos);
            read_edit_into_section(hwnd, IDC_EDT_PROTECT,  "[protect]",  lists_ini, cap, &pos);
            gp_config_parse_text(out, lists_ini);
            free(lists_ini);
        }
    }
}

static LRESULT CALLBACK settings_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ui_state_t *st = (ui_state_t *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
        HWND cmb;

        st = (ui_state_t *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        make_ctrl(hwnd, st, L"BUTTON", L"Runtime Optimization, I/O Scheduling & Telemetry",
                  BS_GROUPBOX, 0, 12, 10, 560, 232, 0);

        make_ctrl(hwnd, st, L"BUTTON", L"Enable EcoQoS (Efficiency Mode)",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 26, 30, 250, 22, IDC_CHK_ECOQOS);
        make_ctrl(hwnd, st, L"BUTTON", L"Lower Background Memory Priority",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 26, 54, 250, 22, IDC_CHK_MEMPRIO);
        make_ctrl(hwnd, st, L"BUTTON", L"Lower Background Disk I/O Priority",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 26, 78, 250, 22, IDC_CHK_IOPRIO);
        make_ctrl(hwnd, st, L"BUTTON", L"Pin BG to E-Core / 2nd CCD (CPU Sets)",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 26, 102, 265, 22, IDC_CHK_CPUSETS);
        make_ctrl(hwnd, st, L"BUTTON", L"Auto Switch Power Plan",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 26, 126, 230, 22, IDC_CHK_POWER);
        make_ctrl(hwnd, st, L"BUTTON", L"AC-Only Power Switch (Battery Guard)",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 26, 150, 265, 22, IDC_CHK_AC_ONLY);
        make_ctrl(hwnd, st, L"BUTTON", L"Extreme AC Tweaks (No Core Park / ASPM)",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 26, 174, 272, 22, IDC_CHK_EXTREME);

        make_ctrl(hwnd, st, L"BUTTON", L"Read-Only NVML GPU Telemetry",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 310, 30, 250, 22, IDC_CHK_NVML);
        make_ctrl(hwnd, st, L"BUTTON", L"ETW DXGI Frametime & 1% Low",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 310, 54, 250, 22, IDC_CHK_FRAMETIME);
        make_ctrl(hwnd, st, L"BUTTON", L"Detect Unthrottled CPU Hogs",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 310, 78, 250, 22, IDC_CHK_HOGS);
        make_ctrl(hwnd, st, L"BUTTON", L"Save Post-Match JSON Reports",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 310, 102, 250, 22, IDC_CHK_REPORTS);
        make_ctrl(hwnd, st, L"BUTTON", L"Save Offline HTML + SVG Charts",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 310, 126, 250, 22, IDC_CHK_HTML);
        make_ctrl(hwnd, st, L"BUTTON", L"Auto Hot-Reload gamepulse.ini",
                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, 310, 150, 250, 22, IDC_CHK_HOTRELOAD);

        make_ctrl(hwnd, st, L"STATIC", L"I/O Priority:", 0, 0, 310, 178, 86, 20, 0);
        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 398, 174, 158, 90, IDC_CMB_IOPRIO);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"Very Low (0 - Best)");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"Low (1)");

        make_ctrl(hwnd, st, L"STATIC", L"CPU Priority:", 0, 0, 26, 206, 82, 20, 0);
        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 110, 202, 145, 120, IDC_CMB_CPUPRIO);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"Keep Unchanged");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"Below Normal (Safe)");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"Idle (Aggressive)");

        make_ctrl(hwnd, st, L"STATIC", L"Mem Priority:", 0, 0, 310, 206, 86, 20, 0);
        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"",
                        CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 398, 202, 158, 120, IDC_CMB_MEMPRIO);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"Very Low (1 - Best)");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"Low (2)");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"Below Normal (4)");

        make_ctrl(hwnd, st, L"STATIC", L"Watched Games (1 .exe / line):", 0, 0, 14, 252, 180, 18, 0);
        make_ctrl(hwnd, st, L"EDIT", L"",
                  ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_TABSTOP,
                  WS_EX_CLIENTEDGE, 14, 272, 180, 188, IDC_EDT_GAMES);

        make_ctrl(hwnd, st, L"STATIC", L"Throttle Targets (Eco/Mem/IO/Core):", 0, 0, 202, 252, 185, 18, 0);
        make_ctrl(hwnd, st, L"EDIT", L"",
                  ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_TABSTOP,
                  WS_EX_CLIENTEDGE, 202, 272, 180, 188, IDC_EDT_THROTTLE);

        make_ctrl(hwnd, st, L"STATIC", L"User Whitelist (Never Touched):", 0, 0, 390, 252, 182, 18, 0);
        make_ctrl(hwnd, st, L"EDIT", L"",
                  ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_TABSTOP,
                  WS_EX_CLIENTEDGE, 390, 272, 182, 188, IDC_EDT_PROTECT);

        make_ctrl(hwnd, st, L"STATIC",
                  L"Hard-Protected Always: NVIDIA Drivers, MSI Afterburner / RTSS, Steam, Anti-Cheat, Network/DNS.",
                  0, 0, 14, 468, 558, 18, 0);

        make_ctrl(hwnd, st, L"BUTTON", L"Reset Defaults", BS_PUSHBUTTON | WS_TABSTOP,
                  0, 14, 494, 118, 28, IDC_BTN_RESET);
        make_ctrl(hwnd, st, L"BUTTON", L"Save && Apply", BS_DEFPUSHBUTTON | WS_TABSTOP,
                  0, 360, 494, 112, 28, IDC_BTN_SAVE);
        make_ctrl(hwnd, st, L"BUTTON", L"Close", BS_PUSHBUTTON | WS_TABSTOP,
                  0, 482, 494, 90, 28, IDC_BTN_CLOSE);

        load_cfg_into_ui(hwnd, &st->base_cfg);
        return 0;
    }

    case WM_COMMAND:
        if (!st) break;
        switch (LOWORD(wp)) {
        case IDC_BTN_RESET: {
            gp_config_t def;
            gp_config_init_defaults(&def);
            load_cfg_into_ui(hwnd, &def);
            break;
        }
        case IDC_BTN_SAVE: {
            gp_config_t updated;
            collect_ui_into_cfg(hwnd, &st->base_cfg, &updated);
            if (updated.game_count == 0) {
                MessageBoxW(hwnd, L"Please keep at least one game executable in Watched Games.",
                            L"GamePulse Settings", MB_ICONWARNING | MB_OK);
                break;
            }
            if (st->cbs.save_and_apply && st->cbs.save_and_apply(&updated, st->cbs.user)) {
                st->base_cfg = updated;
                load_cfg_into_ui(hwnd, &updated);
                MessageBoxW(hwnd, L"Saved to gamepulse.ini and applied.",
                            L"GamePulse Settings", MB_ICONINFORMATION | MB_OK);
            } else {
                MessageBoxW(hwnd, L"Failed to save gamepulse.ini (check folder write permissions).",
                            L"GamePulse Settings", MB_ICONERROR | MB_OK);
            }
            break;
        }
        case IDC_BTN_CLOSE:
        case IDCANCEL:
            DestroyWindow(hwnd);
            break;
        default:
            break;
        }
        return 0;

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        if (st) {
            bool is_standalone = st->standalone;
            if (st->font && st->font != (HFONT)GetStockObject(DEFAULT_GUI_FONT)) {
                DeleteObject(st->font);
            }
            free(st);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            g_settings_hwnd = NULL;
            if (is_standalone) PostQuitMessage(0);
        }
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static bool ensure_settings_class(void) {
    WNDCLASSW wc;
    if (g_class_registered) return true;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc   = settings_wnd_proc;
    wc.hInstance     = GetModuleHandleW(NULL);
    wc.hCursor       = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"GamePulseSettingsWnd";
    if (!RegisterClassW(&wc)) return false;
    g_class_registered = true;
    return true;
}

static HWND create_settings_window(const gp_ui_callbacks_t *cbs, bool standalone) {
    ui_state_t *st;
    RECT rc;
    int pos_x, pos_y, w, h;
    char title_utf8[96];
    WCHAR title_w[96];

    if (!cbs || !ensure_settings_class()) return NULL;

    st = (ui_state_t *)calloc(1, sizeof(ui_state_t));
    if (!st) return NULL;
    st->cbs = *cbs;
    st->standalone = standalone;
    st->dpi = get_system_dpi();
    st->font = create_ui_font(st->dpi);
    gp_config_init_defaults(&st->base_cfg);
    if (cbs->get_config) cbs->get_config(&st->base_cfg, cbs->user);

    rc.left = 0; rc.top = 0;
    rc.right = sx(586, st->dpi);
    rc.bottom = sx(536, st->dpi);
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    pos_x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    pos_y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    snprintf(title_utf8, sizeof(title_utf8), "GamePulse v%s - Settings", GP_VERSION);
    MultiByteToWideChar(CP_UTF8, 0, title_utf8, -1, title_w, 96);

    g_settings_hwnd = CreateWindowExW(
        0, L"GamePulseSettingsWnd", title_w,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        pos_x, pos_y, w, h, NULL, NULL, GetModuleHandleW(NULL), st);
    if (!g_settings_hwnd) {
        if (st->font && st->font != (HFONT)GetStockObject(DEFAULT_GUI_FONT)) DeleteObject(st->font);
        free(st);
        return NULL;
    }

    ShowWindow(g_settings_hwnd, SW_SHOWNORMAL);
    UpdateWindow(g_settings_hwnd);
    SetForegroundWindow(g_settings_hwnd);
    return g_settings_hwnd;
}

void gp_ui_show_settings(const gp_ui_callbacks_t *cbs) {
    if (g_settings_hwnd && IsWindow(g_settings_hwnd)) {
        ShowWindow(g_settings_hwnd, SW_RESTORE);
        SetForegroundWindow(g_settings_hwnd);
        return;
    }
    create_settings_window(cbs, false);
}

void gp_ui_close_settings(void) {
    if (g_settings_hwnd && IsWindow(g_settings_hwnd)) {
        DestroyWindow(g_settings_hwnd);
    }
}

bool gp_ui_is_dialog_message(MSG *msg) {
    if (g_settings_hwnd && IsWindow(g_settings_hwnd) && msg) {
        return IsDialogMessageW(g_settings_hwnd, msg) != FALSE;
    }
    return false;
}

int gp_ui_run_standalone(const gp_ui_callbacks_t *cbs) {
    MSG msg;
    HWND hwnd = create_settings_window(cbs, true);
    if (!hwnd) return 1;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return 0;
}
