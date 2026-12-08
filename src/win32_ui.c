#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef _WIN32_IE
#define _WIN32_IE 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include "win32_ui.h"
#include "win32_sys.h"
#include "win32_gdiplus.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#endif

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif
#ifndef LOAD_LIBRARY_SEARCH_SYSTEM32
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800u
#endif
#ifndef ODS_NOFOCUSRECT
#define ODS_NOFOCUSRECT 0x0200
#endif

#define IDT_REFRESH           9001
#define IDT_TOAST             9002

/* Sidebar Navigation & Global Actions (2000..2099) */
#define IDC_NAV_OVERVIEW      2001
#define IDC_NAV_RULES         2002
#define IDC_NAV_REPORTS       2003
#define IDC_NAV_SETTINGS      2004
#define IDC_NAV_LOGS          2005
#define IDC_NAV_HIDE          2006
#define IDC_NAV_EXIT          2007

/* Page 0: Overview Action Controls (2100..2199) */
#define IDC_BTN_PAUSE         2101
#define IDC_BTN_OPEN_HTML     2102
#define IDC_BTN_OPEN_REPORTS  2103
#define IDC_BTN_OPEN_INI      2104
#define IDC_BTN_AUTOSTART     2105

/* Page 1: Process Rules + Steam + Per-Game Profile (2200..2299) */
#define IDC_EDT_SEARCH        2201
#define IDC_LST_RUNNING       2202
#define IDC_BTN_REFRESH_PROC  2203
#define IDC_BTN_BROWSE_EXE    2204
#define IDC_BTN_SCAN_STEAM    2205
#define IDC_SEG_GAMES         2210
#define IDC_SEG_THROTTLE      2211
#define IDC_SEG_PROTECT       2212
#define IDC_LST_RULE          2215
#define IDC_EDT_MANUAL        2216
#define IDC_BTN_ADD_RULE      2217
#define IDC_BTN_DEL_RULE      2218
#define IDC_BTN_SAVE_RULES    2220
#define IDC_CMB_PROF_STUT     2230
#define IDC_CMB_PROF_AB       2231
#define IDC_CMB_PROF_TIMER    2232
#define IDC_CMB_PROF_EXT      2233
#define IDC_BTN_PROF_APPLY    2234
#define IDC_BTN_PROF_CLEAR    2235

/* Page 2: In-App Session Reports & A/B Compare (2300..2399) */
#define IDC_BTN_REP_REFRESH   2301
#define IDC_BTN_REP_COMPARE2  2302
#define IDC_BTN_REP_OPEN_HTML 2303
#define IDC_LST_REPORTS       2305
#define IDC_BTN_REP_SET_A     2306
#define IDC_BTN_REP_SET_B     2307
#define IDC_BTN_REP_CLEAR_AB  2308
#define IDC_BTN_REP_FOLDER    2309

/* Page 3: Modern Toggle Settings (2400..2499) */
#define IDC_BTN_RESET         2401
#define IDC_BTN_SAVE_CFG      2402
#define IDC_SET_TAB_SCHED     2405
#define IDC_SET_TAB_DIAG      2406
/* Sub-tab 0: Scheduling & Power (2410..2449) */
#define IDC_TOG_ECOQOS        2410
#define IDC_TOG_MEMPRIO       2411
#define IDC_TOG_IOPRIO        2412
#define IDC_TOG_CPUSETS       2413
#define IDC_TOG_FOCUS         2414
#define IDC_CMB_CPUPRIO       2415
#define IDC_CMB_MEMPRIO       2416
#define IDC_CMB_IOPRIO        2417
#define IDC_TOG_POWER         2420
#define IDC_TOG_AC_ONLY       2421
#define IDC_TOG_EXTREME       2422
#define IDC_TOG_TIMER         2423
#define IDC_CMB_AB_GAME       2424
#define IDC_CMB_AB_IDLE       2425
#define IDC_BTN_BROWSE_AB     2426
#define IDC_EDT_AB_PATH       2427
/* Sub-tab 1: Telemetry & Theme (2450..2499) */
#define IDC_TOG_NVML          2450
#define IDC_TOG_FRAMETIME     2451
#define IDC_TOG_HOGS          2452
#define IDC_TOG_REPORTS       2453
#define IDC_TOG_HTML          2454
#define IDC_TOG_HOTRELOAD     2455
#define IDC_CMB_STUTTER       2456
#define IDC_CMB_THEME         2460

/* Page 4: Live Action Logs (2500..2599) */
#define IDC_BTN_LOG_COPY      2501
#define IDC_BTN_LOG_CLEAR     2502
#define IDC_LST_LOGS          2505

#define GP_MAX_RUNNING_UI     256
#define GP_MAX_ICON_CACHE     256
#define GP_MAX_REPORTS_UI     48
#define GP_SPARK_LEN          60

#define UI_WIN_W              860
#define UI_WIN_H              580
#define UI_SIDEBAR_W          176

typedef struct {
    bool dark;
    COLORREF sidebar_bg;
    COLORREF canvas_bg;
    COLORREF card_bg;
    COLORREF input_bg;
    COLORREF border;
    COLORREF btn_border;
    COLORREF btn_hover_bg;
    COLORREF btn_hover_bd;
    COLORREF btn_press_bg;
    COLORREF divider;
    COLORREF text_primary;
    COLORREF text_secondary;
    COLORREF text_muted;
    COLORREF accent;
    COLORREF accent_hover;
    COLORREF accent_pressed;
    COLORREF accent_soft;
    COLORREF hover_soft;
    COLORREF sel_bg;
    COLORREF green;
    COLORREF green_text;
    COLORREF green_soft;
    COLORREF amber;
    COLORREF amber_text;
    COLORREF amber_soft;
    COLORREF danger_text;
    COLORREF danger_soft;
    COLORREF bar_track;
} ui_palette_t;

typedef struct {
    char name[GP_MAX_NAME_LEN];
    char full_path[GP_MAX_PATH_UTF8];
} running_item_t;

typedef struct {
    running_item_t items[GP_MAX_RUNNING_UI];
    size_t count;
} running_list_t;

typedef struct {
    char exe_name[GP_MAX_NAME_LEN];
    HICON hicon;
} icon_slot_t;

typedef struct {
    gp_report_file_t file;
    gp_report_summary_t sum;
} ui_report_item_t;

typedef struct {
    gp_ui_callbacks_t cbs;
    gp_config_bundle_t base_bundle;
    gp_config_bundle_t working_bundle;
    gp_ui_live_status_t live;
    running_list_t *running;

    /* Real .exe icon cache */
    icon_slot_t icons[GP_MAX_ICON_CACHE];
    size_t icon_count;

    /* 60s sparkline history (Overview page only -> 0% tray overhead) */
    float gpu_hist[GP_SPARK_LEN];
    float ram_hist[GP_SPARK_LEN];
    size_t gpu_hist_count;
    size_t ram_hist_count;

    /* Per-Game Profile editor state on Page 1 */
    char prof_game[GP_MAX_NAME_LEN];
    bool prof_has_override;
    bool prof_dirty;

    /* In-app Reports & A/B Compare state on Page 2 */
    ui_report_item_t *reports;
    size_t report_count;
    int rep_sel;
    int rep_idx_a;
    int rep_idx_b;

    /* Live Action Logs snapshot on Page 4 */
    gp_log_entry_t *logs;
    size_t log_count;
    uint32_t last_log_seq;

    /* Theme & GDI resources */
    ui_palette_t pal;
    HFONT f_regular;
    HFONT f_semibold;
    HFONT f_title;
    HFONT f_hero;
    HFONT f_small;

    HBRUSH br_sidebar;
    HBRUSH br_canvas;
    HBRUSH br_card;
    HBRUSH br_input;

    int dpi;
    int active_tab;       /* 0=Overview, 1=Rules, 2=Reports, 3=Settings, 4=Logs */
    int active_rule_cat;  /* 0=Games, 1=Throttle, 2=Protect */
    int active_set_tab;   /* 0=Sched&Power, 1=Diag&Theme */
    int hover_id;
    int cached_autostart_mode;
    bool standalone;
    bool timer_running;
    bool dirty;
    bool suppress_dirty;
    bool toast_active;
    int modal_depth;
    bool close_pending;
    uint32_t idle_gpu_ticks;
    WCHAR toast_text[64];
} ui_state_t;

typedef struct {
    ui_state_t *st;
    bool adopted;
} ui_create_wrap_t;

static HWND g_main_hwnd = NULL;
static bool g_class_registered = false;
static bool g_commctrl_ready = false;

static const uint32_t k_stutter_opts[] = { 12u, 16u, 20u, 25u, 33u, 50u };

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

static void init_palette(ui_palette_t *p, bool dark) {
    memset(p, 0, sizeof(*p));
    p->dark = dark;
    if (dark) {
        p->sidebar_bg     = RGB(24,  24,  28);
        p->canvas_bg      = RGB(17,  18,  22);
        p->card_bg        = RGB(28,  30,  36);
        p->input_bg       = RGB(22,  24,  30);
        p->border         = RGB(45,  48,  58);
        p->btn_border     = RGB(63,  68,  82);
        p->btn_hover_bg   = RGB(40,  43,  52);
        p->btn_hover_bd   = RGB(92,  100, 118);
        p->btn_press_bg   = RGB(52,  56,  68);
        p->divider        = RGB(38,  41,  50);
        p->text_primary   = RGB(241, 245, 249);
        p->text_secondary = RGB(156, 163, 175);
        p->text_muted     = RGB(107, 114, 128);
        p->accent         = RGB(56,  189, 248);
        p->accent_hover   = RGB(14,  165, 233);
        p->accent_pressed = RGB(2,   132, 199);
        p->accent_soft    = RGB(22,  46,  66);
        p->hover_soft     = RGB(36,  39,  48);
        p->sel_bg         = RGB(30,  58,  84);
        p->green          = RGB(52,  211, 153);
        p->green_text     = RGB(52,  211, 153);
        p->green_soft     = RGB(18,  54,  42);
        p->amber          = RGB(251, 191, 36);
        p->amber_text     = RGB(251, 191, 36);
        p->amber_soft     = RGB(62,  46,  18);
        p->danger_text    = RGB(248, 113, 113);
        p->danger_soft    = RGB(64,  24,  28);
        p->bar_track      = RGB(45,  48,  58);
    } else {
        p->sidebar_bg     = RGB(243, 244, 246);
        p->canvas_bg      = RGB(249, 250, 251);
        p->card_bg        = RGB(255, 255, 255);
        p->input_bg       = RGB(255, 255, 255);
        p->border         = RGB(226, 232, 240);
        p->btn_border     = RGB(203, 213, 225);
        p->btn_hover_bg   = RGB(241, 245, 249);
        p->btn_hover_bd   = RGB(148, 163, 184);
        p->btn_press_bg   = RGB(226, 232, 240);
        p->divider        = RGB(229, 231, 235);
        p->text_primary   = RGB(17,  24,  39);
        p->text_secondary = RGB(100, 116, 139);
        p->text_muted     = RGB(148, 163, 184);
        p->accent         = RGB(0,   103, 192);
        p->accent_hover   = RGB(0,   88,  166);
        p->accent_pressed = RGB(0,   72,  138);
        p->accent_soft    = RGB(230, 240, 250);
        p->hover_soft     = RGB(232, 235, 240);
        p->sel_bg         = RGB(224, 238, 252);
        p->green          = RGB(16,  185, 129);
        p->green_text     = RGB(5,   150, 105);
        p->green_soft     = RGB(209, 250, 229);
        p->amber          = RGB(245, 158, 11);
        p->amber_text     = RGB(180, 83,  9);
        p->amber_soft     = RGB(254, 243, 199);
        p->danger_text    = RGB(185, 28,  28);
        p->danger_soft    = RGB(254, 226, 226);
        p->bar_track      = RGB(226, 232, 240);
    }
}

static bool resolve_dark_mode(uint32_t ui_theme) {
    if (ui_theme == GP_THEME_DARK) return true;
    if (ui_theme == GP_THEME_LIGHT) return false;
    return gp_win32_is_system_dark_mode();
}

static void apply_dwm_and_uxtheme(HWND hwnd, const ui_palette_t *pal) {
    typedef HRESULT (WINAPI *pfn_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
    typedef HRESULT (WINAPI *pfn_SetWindowTheme)(HWND, LPCWSTR, LPCWSTR);
    HMODULE h_dwm = LoadLibraryExW(L"dwmapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (h_dwm) {
        FARPROC sym = GetProcAddress(h_dwm, "DwmSetWindowAttribute");
        if (sym) {
            pfn_DwmSetWindowAttribute fn = NULL;
            BOOL dark_val = pal->dark ? TRUE : FALSE;
            COLORREF cap_col = pal->sidebar_bg;
            COLORREF txt_col = pal->text_primary;
            memcpy(&fn, &sym, sizeof(fn));
            /* DWMWA_USE_IMMERSIVE_DARK_MODE (20, fallback 19), CAPTION_COLOR (35), TEXT_COLOR (36) */
            if (FAILED(fn(hwnd, 20u, &dark_val, (DWORD)sizeof(dark_val)))) {
                (void)fn(hwnd, 19u, &dark_val, (DWORD)sizeof(dark_val));
            }
            (void)fn(hwnd, 35u, &cap_col, (DWORD)sizeof(cap_col));
            (void)fn(hwnd, 36u, &txt_col, (DWORD)sizeof(txt_col));
        }
        FreeLibrary(h_dwm);
    }

    {
        HMODULE h_ux = LoadLibraryExW(L"uxtheme.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (h_ux) {
            FARPROC sym = GetProcAddress(h_ux, "SetWindowTheme");
            if (sym) {
                pfn_SetWindowTheme fn = NULL;
                const WCHAR *exp_theme = pal->dark ? L"DarkMode_Explorer" : L"Explorer";
                const WCHAR *cmb_theme = pal->dark ? L"DarkMode_CFD" : NULL;
                const int exp_ids[] = {
                    IDC_EDT_SEARCH, IDC_LST_RUNNING, IDC_LST_RULE, IDC_EDT_MANUAL,
                    IDC_LST_REPORTS, IDC_EDT_AB_PATH, IDC_LST_LOGS
                };
                const int cmb_ids[] = {
                    IDC_CMB_PROF_STUT, IDC_CMB_PROF_AB, IDC_CMB_PROF_TIMER, IDC_CMB_PROF_EXT,
                    IDC_CMB_CPUPRIO, IDC_CMB_MEMPRIO, IDC_CMB_IOPRIO,
                    IDC_CMB_AB_GAME, IDC_CMB_AB_IDLE, IDC_CMB_STUTTER, IDC_CMB_THEME
                };
                size_t i;
                memcpy(&fn, &sym, sizeof(fn));
                for (i = 0; i < sizeof(exp_ids) / sizeof(exp_ids[0]); i++) {
                    HWND c = GetDlgItem(hwnd, exp_ids[i]);
                    if (c) (void)fn(c, exp_theme, NULL);
                }
                for (i = 0; i < sizeof(cmb_ids) / sizeof(cmb_ids[0]); i++) {
                    HWND c = GetDlgItem(hwnd, cmb_ids[i]);
                    if (c) {
                        COMBOBOXINFO cbi;
                        (void)fn(c, cmb_theme, NULL);
                        memset(&cbi, 0, sizeof(cbi));
                        cbi.cbSize = (DWORD)sizeof(cbi);
                        if (GetComboBoxInfo(c, &cbi) && cbi.hwndList) {
                            (void)fn(cbi.hwndList, exp_theme, NULL);
                        }
                    }
                }
            }
            FreeLibrary(h_ux);
        }
    }
}

static void rebuild_theme_brushes(ui_state_t *st) {
    if (st->br_sidebar) DeleteObject(st->br_sidebar);
    if (st->br_canvas)  DeleteObject(st->br_canvas);
    if (st->br_card)    DeleteObject(st->br_card);
    if (st->br_input)   DeleteObject(st->br_input);
    st->br_sidebar = CreateSolidBrush(st->pal.sidebar_bg);
    st->br_canvas  = CreateSolidBrush(st->pal.canvas_bg);
    st->br_card    = CreateSolidBrush(st->pal.card_bg);
    st->br_input   = CreateSolidBrush(st->pal.input_bg);
}

static void apply_theme_live(HWND hwnd, ui_state_t *st, uint32_t ui_theme) {
    init_palette(&st->pal, resolve_dark_mode(ui_theme));
    rebuild_theme_brushes(st);
    apply_dwm_and_uxtheme(hwnd, &st->pal);
    RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static HFONT make_font_pt(int pt, int weight, int dpi) {
    return CreateFontW(-MulDiv(pt, dpi, 72), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
}

static void create_ui_resources(ui_state_t *st) {
    st->f_regular  = make_font_pt(9,  FW_NORMAL,   st->dpi);
    st->f_semibold = make_font_pt(9,  FW_SEMIBOLD, st->dpi);
    st->f_title    = make_font_pt(12, FW_SEMIBOLD, st->dpi);
    st->f_hero     = make_font_pt(13, FW_BOLD,     st->dpi);
    st->f_small    = make_font_pt(8,  FW_NORMAL,   st->dpi);
    init_palette(&st->pal, resolve_dark_mode(st->working_bundle.base_cfg.ui_theme));
    rebuild_theme_brushes(st);
}

static void clear_icon_cache(ui_state_t *st) {
    size_t i;
    if (!st) return;
    for (i = 0; i < st->icon_count; i++) {
        if (st->icons[i].hicon) {
            DestroyIcon(st->icons[i].hicon);
            st->icons[i].hicon = NULL;
        }
    }
    st->icon_count = 0;
}

static void destroy_ui_resources(ui_state_t *st) {
    clear_icon_cache(st);
    if (st->f_regular)  DeleteObject(st->f_regular);
    if (st->f_semibold) DeleteObject(st->f_semibold);
    if (st->f_title)    DeleteObject(st->f_title);
    if (st->f_hero)     DeleteObject(st->f_hero);
    if (st->f_small)    DeleteObject(st->f_small);
    if (st->br_sidebar) DeleteObject(st->br_sidebar);
    if (st->br_canvas)  DeleteObject(st->br_canvas);
    if (st->br_card)    DeleteObject(st->br_card);
    if (st->br_input)   DeleteObject(st->br_input);
}

static void utf8_to_wide(const char *utf8, WCHAR *out, int cap) {
    if (!out || cap <= 0) return;
    if (!utf8 || utf8[0] == '\0') { out[0] = L'\0'; return; }
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out, cap);
    out[cap - 1] = L'\0';
}

static HICON get_cached_exe_icon(ui_state_t *st, const char *exe_name, const char *full_path) {
    size_t i;
    if (!st || !exe_name || exe_name[0] == '\0') return NULL;
    for (i = 0; i < st->icon_count; i++) {
        if (gp_str_ieq(st->icons[i].exe_name, exe_name)) {
            if (st->icons[i].hicon) return st->icons[i].hicon;
            break;
        }
    }
    if (!full_path || full_path[0] == '\0') return NULL;
    {
        WCHAR wpath[1024];
        SHFILEINFOW sfi;
        memset(&sfi, 0, sizeof(sfi));
        if (MultiByteToWideChar(CP_UTF8, 0, full_path, -1, wpath, 1024) > 0 &&
            SHGetFileInfoW(wpath, 0, &sfi, (UINT)sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON) != 0 &&
            sfi.hIcon != NULL) {
            if (i < st->icon_count) {
                st->icons[i].hicon = sfi.hIcon;
                return sfi.hIcon;
            }
            if (st->icon_count < GP_MAX_ICON_CACHE) {
                snprintf(st->icons[st->icon_count].exe_name, GP_MAX_NAME_LEN, "%s", exe_name);
                st->icons[st->icon_count].hicon = sfi.hIcon;
                st->icon_count++;
                return sfi.hIcon;
            }
            DestroyIcon(sfi.hIcon);
        }
    }
    return NULL;
}

static void format_gpu_throttle_zh(uint64_t mask, WCHAR *out, size_t cap) {
    if (!out || cap == 0) return;
    if (mask == 0ULL) {
        wcsncpy(out, L"运行正常", cap - 1);
    } else if ((mask & (GP_THROTTLE_HW_THERMAL | GP_THROTTLE_SW_THERMAL)) != 0ULL) {
        wcsncpy(out, L"温度限频", cap - 1);
    } else if ((mask & (GP_THROTTLE_HW_SLOWDOWN | GP_THROTTLE_HW_POWER_BRAKE)) != 0ULL) {
        wcsncpy(out, L"硬件保护降频", cap - 1);
    } else if ((mask & GP_THROTTLE_SW_POWER_CAP) != 0ULL) {
        wcsncpy(out, L"功耗墙限频", cap - 1);
    } else if ((mask & GP_THROTTLE_GPU_IDLE) != 0ULL) {
        wcsncpy(out, L"空闲节能", cap - 1);
    } else {
        wcsncpy(out, L"受限状态", cap - 1);
    }
    out[cap - 1] = L'\0';
}

static bool contains_icase(const char *hay, const char *needle) {
    size_t nlen;
    if (!needle || needle[0] == '\0') return true;
    if (!hay || hay[0] == '\0') return false;
    nlen = strlen(needle);
    for (; *hay; hay++) {
        size_t i = 0;
        while (i < nlen && hay[i] &&
               tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) return true;
    }
    return false;
}

static int cmp_running_item(const void *pa, const void *pb) {
    const running_item_t *a = (const running_item_t *)pa;
    const running_item_t *b = (const running_item_t *)pb;
    const char *sa = a->name;
    const char *sb = b->name;
    while (*sa && *sb) {
        int ca = tolower((unsigned char)*sa);
        int cb = tolower((unsigned char)*sb);
        if (ca != cb) return ca - cb;
        sa++; sb++;
    }
    return tolower((unsigned char)*sa) - tolower((unsigned char)*sb);
}

static void mark_dirty(HWND hwnd, ui_state_t *st) {
    if (!st || st->suppress_dirty) return;
    st->dirty = true;
    if (st->toast_active) {
        KillTimer(hwnd, IDT_TOAST);
        st->toast_active = false;
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static void show_inline_toast(HWND hwnd, ui_state_t *st, const WCHAR *msg) {
    if (!st || !msg) return;
    wcsncpy(st->toast_text, msg, (sizeof(st->toast_text) / sizeof(st->toast_text[0])) - 1);
    st->toast_text[(sizeof(st->toast_text) / sizeof(st->toast_text[0])) - 1] = L'\0';
    st->toast_active = true;
    SetTimer(hwnd, IDT_TOAST, 3000, NULL);
    InvalidateRect(hwnd, NULL, FALSE);
}


static int ui_show_msgbox(HWND hwnd, ui_state_t *st, const WCHAR *text, UINT flags) {
    int rc;
    if (!st) return MessageBoxW(hwnd, text, L"GamePulse", flags);
    st->modal_depth++;
    rc = MessageBoxW(hwnd, text, L"GamePulse", flags);
    if (!IsWindow(hwnd)) return 0;
    st = (ui_state_t *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (st) {
        if (st->modal_depth > 0) st->modal_depth--;
        if (st->close_pending && st->modal_depth == 0) {
            DestroyWindow(hwnd);
            return 0;
        }
    }
    return rc;
}

static bool ui_alive_after_modal(HWND hwnd) {
    ui_state_t *st;
    if (!IsWindow(hwnd)) return false;
    st = (ui_state_t *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    return (st != NULL) && !st->close_pending;
}

static LRESULT CALLBACK owner_btn_hover_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                             UINT_PTR uid, DWORD_PTR ref_data) {
    ui_state_t *st = (ui_state_t *)ref_data;
    int cid = (int)uid;
    if (msg == WM_MOUSEMOVE && st && st->hover_id != cid) {
        TRACKMOUSEEVENT tme;
        st->hover_id = cid;
        memset(&tme, 0, sizeof(tme));
        tme.cbSize = (DWORD)sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd;
        TrackMouseEvent(&tme);
        InvalidateRect(hwnd, NULL, FALSE);
    } else if (msg == WM_MOUSELEAVE && st && st->hover_id == cid) {
        st->hover_id = 0;
        InvalidateRect(hwnd, NULL, FALSE);
    } else if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, owner_btn_hover_proc, uid);
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK manual_edit_subproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                            UINT_PTR uid, DWORD_PTR ref_data) {
    HWND parent = GetParent(hwnd);
    (void)ref_data;
    if (msg == WM_GETDLGCODE && lp) {
        const MSG *m = (const MSG *)lp;
        if (m->message == WM_KEYDOWN && m->wParam == VK_RETURN) {
            return DefSubclassProc(hwnd, msg, wp, lp) | DLGC_WANTMESSAGE;
        }
    } else if (msg == WM_KEYDOWN && wp == VK_RETURN && parent) {
        PostMessageW(parent, WM_COMMAND, MAKEWPARAM(IDC_BTN_ADD_RULE, BN_CLICKED), 0);
        return 0;
    } else if (msg == WM_CHAR && wp == (WPARAM)L'\r') {
        return 0;
    } else if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, manual_edit_subproc, uid);
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK rule_list_subproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                          UINT_PTR uid, DWORD_PTR ref_data) {
    HWND parent = GetParent(hwnd);
    (void)ref_data;
    if (msg == WM_KEYDOWN && wp == VK_DELETE && parent) {
        PostMessageW(parent, WM_COMMAND, MAKEWPARAM(IDC_BTN_DEL_RULE, BN_CLICKED), 0);
        return 0;
    } else if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, rule_list_subproc, uid);
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

static HWND make_ctrl(HWND parent, ui_state_t *st, const WCHAR *cls, const WCHAR *text,
                      DWORD style, DWORD ex_style, int x, int y, int w, int h, int id) {
    int d = st->dpi;
    HWND ctrl = CreateWindowExW(ex_style, cls, text, style | WS_CHILD | WS_VISIBLE,
                                sx(x, d), sx(y, d), sx(w, d), sx(h, d),
                                parent, (HMENU)(INT_PTR)id,
                                GetModuleHandleW(NULL), NULL);
    if (ctrl && st->f_regular) {
        SendMessageW(ctrl, WM_SETFONT, (WPARAM)st->f_regular, TRUE);
    }
    if (ctrl && (style & BS_OWNERDRAW) == BS_OWNERDRAW) {
        SetWindowSubclass(ctrl, owner_btn_hover_proc, (UINT_PTR)id, (DWORD_PTR)st);
    }
    return ctrl;
}

static void lb_add_utf8(HWND lb, const char *utf8) {
    WCHAR wbuf[GP_MAX_NAME_LEN * 2];
    if (!lb || !utf8 || utf8[0] == '\0') return;
    utf8_to_wide(utf8, wbuf, (int)(sizeof(wbuf) / sizeof(wbuf[0])));
    SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)wbuf);
}

static bool lb_get_item_utf8(HWND lb, int idx, char *out, size_t cap) {
    LRESULT wlen;
    WCHAR *wbuf;
    if (!lb || idx < 0 || !out || cap == 0) return false;
    out[0] = '\0';
    wlen = SendMessageW(lb, LB_GETTEXTLEN, (WPARAM)idx, 0);
    if (wlen <= 0 || wlen > 512) return false;
    wbuf = (WCHAR *)calloc((size_t)wlen + 1u, sizeof(WCHAR));
    if (!wbuf) return false;
    if (SendMessageW(lb, LB_GETTEXT, (WPARAM)idx, (LPARAM)wbuf) != LB_ERR) {
        WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, out, (int)cap, NULL, NULL);
    }
    free(wbuf);
    return out[0] != '\0';
}

static void collect_running_ex_cb(uint32_t pid, const char *name, const char *full_path, void *user) {
    running_list_t *rl = (running_list_t *)user;
    size_t i;
    (void)pid;
    if (!rl || !name || name[0] == '\0' || rl->count >= GP_MAX_RUNNING_UI) return;
    if (gp_is_hard_protected(name)) return;
    for (i = 0; i < rl->count; i++) {
        if (gp_str_ieq(rl->items[i].name, name)) {
            if (rl->items[i].full_path[0] == '\0' && full_path && full_path[0] != '\0') {
                snprintf(rl->items[i].full_path, GP_MAX_PATH_UTF8, "%s", full_path);
            }
            return;
        }
    }
    snprintf(rl->items[rl->count].name, GP_MAX_NAME_LEN, "%s", name);
    snprintf(rl->items[rl->count].full_path, GP_MAX_PATH_UTF8, "%s", full_path ? full_path : "");
    rl->count++;
}

static const char *find_running_path(const ui_state_t *st, const char *exe_name) {
    size_t i;
    if (!st || !st->running || !exe_name) return "";
    for (i = 0; i < st->running->count; i++) {
        if (gp_str_ieq(st->running->items[i].name, exe_name)) {
            return st->running->items[i].full_path;
        }
    }
    return "";
}

static void filter_running_listbox(HWND hwnd, ui_state_t *st) {
    HWND lb = GetDlgItem(hwnd, IDC_LST_RUNNING);
    HWND edt = GetDlgItem(hwnd, IDC_EDT_SEARCH);
    WCHAR wq[128] = L"";
    char query[128] = "";
    size_t i;

    if (!lb || !st || !st->running) return;
    if (edt && GetWindowTextW(edt, wq, 128) > 0) {
        WideCharToMultiByte(CP_UTF8, 0, wq, -1, query, (int)sizeof(query), NULL, NULL);
    }
    SendMessageW(lb, WM_SETREDRAW, FALSE, 0);
    SendMessageW(lb, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < st->running->count; i++) {
        if (contains_icase(st->running->items[i].name, query)) {
            lb_add_utf8(lb, st->running->items[i].name);
        }
    }
    SendMessageW(lb, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(lb, NULL, TRUE);
}

static void refresh_running_processes(HWND hwnd, ui_state_t *st) {
    size_t i;
    if (!st || !st->running) return;
    if (st->icon_count >= GP_MAX_ICON_CACHE) clear_icon_cache(st);
    st->running->count = 0;
    gp_win32_enum_processes_ex(collect_running_ex_cb, st->running);
    if (st->running->count > 1u) {
        qsort(st->running->items, st->running->count, sizeof(st->running->items[0]), cmp_running_item);
    }
    for (i = 0; i < st->running->count; i++) {
        if (st->running->items[i].full_path[0] != '\0') {
            (void)get_cached_exe_icon(st, st->running->items[i].name, st->running->items[i].full_path);
        }
    }
    filter_running_listbox(hwnd, st);
}

static void arr_remove_ieq(char arr[][GP_MAX_NAME_LEN], size_t *cnt, const char *target) {
    size_t i = 0;
    while (i < *cnt) {
        if (gp_str_ieq(arr[i], target)) {
            size_t j;
            for (j = i + 1u; j < *cnt; j++) {
                memcpy(arr[j - 1u], arr[j], GP_MAX_NAME_LEN);
            }
            (*cnt)--;
        } else {
            i++;
        }
    }
}

static bool arr_contains_ieq(const char arr[][GP_MAX_NAME_LEN], size_t cnt, const char *target) {
    size_t i;
    for (i = 0; i < cnt; i++) {
        if (gp_str_ieq(arr[i], target)) return true;
    }
    return false;
}

static void sync_profile_editor_for_selection(HWND hwnd, ui_state_t *st) {
    HWND lb = GetDlgItem(hwnd, IDC_LST_RULE);
    LRESULT sel;
    char exe[GP_MAX_NAME_LEN] = "";
    bool enable_prof = false;
    const gp_game_profile_t *prof = NULL;

    if (!st) return;
    st->prof_game[0] = '\0';
    st->prof_has_override = false;
    st->prof_dirty = false;

    if (st->active_rule_cat == 0 && lb) {
        sel = SendMessageW(lb, LB_GETCURSEL, 0, 0);
        if (sel != LB_ERR && sel >= 0 && lb_get_item_utf8(lb, (int)sel, exe, sizeof(exe))) {
            snprintf(st->prof_game, sizeof(st->prof_game), "%s", exe);
            enable_prof = true;
            prof = gp_config_find_profile(&st->working_bundle, exe);
        }
    }

    EnableWindow(GetDlgItem(hwnd, IDC_CMB_PROF_STUT),  enable_prof);
    EnableWindow(GetDlgItem(hwnd, IDC_CMB_PROF_AB),    enable_prof);
    EnableWindow(GetDlgItem(hwnd, IDC_CMB_PROF_TIMER), enable_prof);
    EnableWindow(GetDlgItem(hwnd, IDC_CMB_PROF_EXT),   enable_prof);
    EnableWindow(GetDlgItem(hwnd, IDC_BTN_PROF_APPLY), enable_prof);
    EnableWindow(GetDlgItem(hwnd, IDC_BTN_PROF_CLEAR), enable_prof && (prof != NULL));

    st->suppress_dirty = true;
    if (prof) {
        int stut_idx = 0, ab_idx = 0, tmr_idx = 0, ext_idx = 0;
        size_t i;
        st->prof_has_override = true;
        if (prof->has_stutter_threshold_ms) {
            for (i = 0; i < sizeof(k_stutter_opts) / sizeof(k_stutter_opts[0]); i++) {
                if (k_stutter_opts[i] == prof->stutter_threshold_ms) {
                    stut_idx = (int)i + 1;
                    break;
                }
            }
        }
        if (prof->has_ab_game_profile && prof->afterburner_game_profile <= 5u) {
            ab_idx = (int)prof->afterburner_game_profile + 1;
        }
        if (prof->has_high_res_timer) tmr_idx = prof->enable_high_res_timer ? 1 : 2;
        if (prof->has_extreme_power_tweaks) ext_idx = prof->extreme_power_tweaks ? 1 : 2;
        SendDlgItemMessageW(hwnd, IDC_CMB_PROF_STUT,  CB_SETCURSEL, (WPARAM)stut_idx, 0);
        SendDlgItemMessageW(hwnd, IDC_CMB_PROF_AB,    CB_SETCURSEL, (WPARAM)ab_idx, 0);
        SendDlgItemMessageW(hwnd, IDC_CMB_PROF_TIMER, CB_SETCURSEL, (WPARAM)tmr_idx, 0);
        SendDlgItemMessageW(hwnd, IDC_CMB_PROF_EXT,   CB_SETCURSEL, (WPARAM)ext_idx, 0);
    } else {
        SendDlgItemMessageW(hwnd, IDC_CMB_PROF_STUT,  CB_SETCURSEL, 0, 0);
        SendDlgItemMessageW(hwnd, IDC_CMB_PROF_AB,    CB_SETCURSEL, 0, 0);
        SendDlgItemMessageW(hwnd, IDC_CMB_PROF_TIMER, CB_SETCURSEL, 0, 0);
        SendDlgItemMessageW(hwnd, IDC_CMB_PROF_EXT,   CB_SETCURSEL, 0, 0);
    }
    st->suppress_dirty = false;
    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_PROF_APPLY), NULL, FALSE);
    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_PROF_CLEAR), NULL, FALSE);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void refresh_rule_listbox(HWND hwnd, ui_state_t *st) {
    HWND lb = GetDlgItem(hwnd, IDC_LST_RULE);
    const char (*arr)[GP_MAX_NAME_LEN] = NULL;
    size_t cnt = 0, i;
    WCHAR lbl[64];

    if (!st) return;
    _snwprintf(lbl, 64, L"监控游戏 (%lu)", (unsigned long)st->working_bundle.base_cfg.game_count);
    lbl[63] = L'\0';
    SetDlgItemTextW(hwnd, IDC_SEG_GAMES, lbl);
    _snwprintf(lbl, 64, L"后台压制 (%lu)", (unsigned long)st->working_bundle.base_cfg.throttle_count);
    lbl[63] = L'\0';
    SetDlgItemTextW(hwnd, IDC_SEG_THROTTLE, lbl);
    _snwprintf(lbl, 64, L"白名单 (%lu)", (unsigned long)st->working_bundle.base_cfg.user_protect_count);
    lbl[63] = L'\0';
    SetDlgItemTextW(hwnd, IDC_SEG_PROTECT, lbl);

    InvalidateRect(GetDlgItem(hwnd, IDC_SEG_GAMES), NULL, FALSE);
    InvalidateRect(GetDlgItem(hwnd, IDC_SEG_THROTTLE), NULL, FALSE);
    InvalidateRect(GetDlgItem(hwnd, IDC_SEG_PROTECT), NULL, FALSE);

    if (!lb) return;
    if (st->active_rule_cat == 0) {
        arr = st->working_bundle.base_cfg.games;
        cnt = st->working_bundle.base_cfg.game_count;
    } else if (st->active_rule_cat == 1) {
        arr = st->working_bundle.base_cfg.throttle_apps;
        cnt = st->working_bundle.base_cfg.throttle_count;
    } else {
        arr = st->working_bundle.base_cfg.user_protect;
        cnt = st->working_bundle.base_cfg.user_protect_count;
    }

    SendMessageW(lb, WM_SETREDRAW, FALSE, 0);
    SendMessageW(lb, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < cnt; i++) lb_add_utf8(lb, arr[i]);
    if (cnt > 0 && st->active_rule_cat == 0) {
        SendMessageW(lb, LB_SETCURSEL, 0, 0);
    }
    SendMessageW(lb, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(lb, NULL, TRUE);
    sync_profile_editor_for_selection(hwnd, st);
}

static void load_settings_into_ui(HWND hwnd, ui_state_t *st) {
    const gp_config_t *cfg = &st->working_bundle.base_cfg;
    int cpu_idx = 1, mem_idx = 0, stut_idx = 3;
    WCHAR wab[GP_MAX_PATH_UTF8];
    size_t i;

    if (cfg->throttle_priority == GP_PRIO_KEEP) cpu_idx = 0;
    else if (cfg->throttle_priority == GP_PRIO_IDLE) cpu_idx = 2;
    SendDlgItemMessageW(hwnd, IDC_CMB_CPUPRIO, CB_SETCURSEL, (WPARAM)cpu_idx, 0);

    if (cfg->throttle_mem_priority == GP_MEM_PRIO_LOW) mem_idx = 1;
    else if (cfg->throttle_mem_priority == GP_MEM_PRIO_BELOW_NORMAL) mem_idx = 2;
    SendDlgItemMessageW(hwnd, IDC_CMB_MEMPRIO, CB_SETCURSEL, (WPARAM)mem_idx, 0);

    SendDlgItemMessageW(hwnd, IDC_CMB_IOPRIO, CB_SETCURSEL,
                        (WPARAM)((cfg->throttle_io_priority == GP_IO_PRIO_LOW) ? 1 : 0), 0);

    SendDlgItemMessageW(hwnd, IDC_CMB_AB_GAME, CB_SETCURSEL,
                        (WPARAM)((cfg->afterburner_game_profile <= 5u) ? cfg->afterburner_game_profile : 0u), 0);
    SendDlgItemMessageW(hwnd, IDC_CMB_AB_IDLE, CB_SETCURSEL,
                        (WPARAM)((cfg->afterburner_idle_profile <= 5u) ? cfg->afterburner_idle_profile : 0u), 0);
    st->suppress_dirty = true;
    utf8_to_wide(cfg->afterburner_path, wab, GP_MAX_PATH_UTF8);
    SetDlgItemTextW(hwnd, IDC_EDT_AB_PATH, wab);
    st->suppress_dirty = false;

    for (i = 0; i < sizeof(k_stutter_opts) / sizeof(k_stutter_opts[0]); i++) {
        if (k_stutter_opts[i] == cfg->stutter_threshold_ms) { stut_idx = (int)i; break; }
    }
    SendDlgItemMessageW(hwnd, IDC_CMB_STUTTER, CB_SETCURSEL, (WPARAM)stut_idx, 0);
    SendDlgItemMessageW(hwnd, IDC_CMB_THEME, CB_SETCURSEL,
                        (WPARAM)((cfg->ui_theme <= GP_THEME_DARK) ? cfg->ui_theme : 0u), 0);

    {
        const int tog_ids[] = {
            IDC_TOG_ECOQOS, IDC_TOG_MEMPRIO, IDC_TOG_IOPRIO, IDC_TOG_CPUSETS, IDC_TOG_FOCUS,
            IDC_TOG_POWER, IDC_TOG_AC_ONLY, IDC_TOG_EXTREME, IDC_TOG_TIMER,
            IDC_TOG_NVML, IDC_TOG_FRAMETIME, IDC_TOG_HOGS, IDC_TOG_REPORTS, IDC_TOG_HTML, IDC_TOG_HOTRELOAD
        };
        for (i = 0; i < sizeof(tog_ids) / sizeof(tog_ids[0]); i++) {
            InvalidateRect(GetDlgItem(hwnd, tog_ids[i]), NULL, FALSE);
        }
    }
}

static void collect_combos_into_cfg(HWND hwnd, gp_config_t *cfg) {
    LRESULT sel;
    WCHAR wab[GP_MAX_PATH_UTF8];

    sel = SendDlgItemMessageW(hwnd, IDC_CMB_CPUPRIO, CB_GETCURSEL, 0, 0);
    if (sel == 0) cfg->throttle_priority = GP_PRIO_KEEP;
    else if (sel == 2) cfg->throttle_priority = GP_PRIO_IDLE;
    else cfg->throttle_priority = GP_PRIO_BELOW_NORMAL;

    sel = SendDlgItemMessageW(hwnd, IDC_CMB_MEMPRIO, CB_GETCURSEL, 0, 0);
    if (sel == 1) cfg->throttle_mem_priority = GP_MEM_PRIO_LOW;
    else if (sel == 2) cfg->throttle_mem_priority = GP_MEM_PRIO_BELOW_NORMAL;
    else cfg->throttle_mem_priority = GP_MEM_PRIO_VERY_LOW;

    cfg->throttle_io_priority = (SendDlgItemMessageW(hwnd, IDC_CMB_IOPRIO, CB_GETCURSEL, 0, 0) == 1)
                                    ? GP_IO_PRIO_LOW : GP_IO_PRIO_VERY_LOW;

    sel = SendDlgItemMessageW(hwnd, IDC_CMB_AB_GAME, CB_GETCURSEL, 0, 0);
    cfg->afterburner_game_profile = (sel >= 0 && sel <= 5) ? (uint32_t)sel : 0u;
    sel = SendDlgItemMessageW(hwnd, IDC_CMB_AB_IDLE, CB_GETCURSEL, 0, 0);
    cfg->afterburner_idle_profile = (sel >= 0 && sel <= 5) ? (uint32_t)sel : 0u;

    wab[0] = L'\0';
    if (GetDlgItemTextW(hwnd, IDC_EDT_AB_PATH, wab, GP_MAX_PATH_UTF8) > 0) {
        char raw_ab[GP_MAX_PATH_UTF8] = "";
        char *s = raw_ab;
        size_t len;
        WideCharToMultiByte(CP_UTF8, 0, wab, -1, raw_ab, (int)sizeof(raw_ab), NULL, NULL);
        while (*s && isspace((unsigned char)*s)) s++;
        if (s != raw_ab) memmove(raw_ab, s, strlen(s) + 1u);
        len = strlen(raw_ab);
        while (len > 0u && isspace((unsigned char)raw_ab[len - 1u])) raw_ab[--len] = '\0';
        snprintf(cfg->afterburner_path, sizeof(cfg->afterburner_path), "%s", raw_ab);
    } else {
        cfg->afterburner_path[0] = '\0';
    }

    sel = SendDlgItemMessageW(hwnd, IDC_CMB_STUTTER, CB_GETCURSEL, 0, 0);
    if (sel >= 0 && (size_t)sel < sizeof(k_stutter_opts) / sizeof(k_stutter_opts[0])) {
        cfg->stutter_threshold_ms = k_stutter_opts[sel];
    }

    sel = SendDlgItemMessageW(hwnd, IDC_CMB_THEME, CB_GETCURSEL, 0, 0);
    cfg->ui_theme = (sel >= 0 && sel <= 2) ? (uint32_t)sel : GP_THEME_AUTO;
}

static void push_spark_val(float *buf, size_t *cnt, float val) {
    if (*cnt < GP_SPARK_LEN) {
        buf[(*cnt)++] = val;
    } else {
        memmove(buf, buf + 1, (GP_SPARK_LEN - 1u) * sizeof(float));
        buf[GP_SPARK_LEN - 1u] = val;
    }
}

static void sync_report_buttons(HWND hwnd, const ui_state_t *st) {
    bool has_rep = st && (st->report_count > 0u);
    bool has_sel = has_rep && (st->rep_sel >= 0) && ((size_t)st->rep_sel < st->report_count);
    bool has_2   = st && (st->report_count >= 2u);
    bool in_ab   = st && (st->rep_idx_a >= 0 || st->rep_idx_b >= 0);

    EnableWindow(GetDlgItem(hwnd, IDC_BTN_REP_SET_A),     has_sel);
    EnableWindow(GetDlgItem(hwnd, IDC_BTN_REP_SET_B),     has_sel);
    EnableWindow(GetDlgItem(hwnd, IDC_BTN_REP_COMPARE2),  has_2);
    EnableWindow(GetDlgItem(hwnd, IDC_BTN_REP_CLEAR_AB),  in_ab);
    EnableWindow(GetDlgItem(hwnd, IDC_BTN_REP_OPEN_HTML), has_rep);

    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_REP_SET_A),     NULL, FALSE);
    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_REP_SET_B),     NULL, FALSE);
    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_REP_COMPARE2),  NULL, FALSE);
    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_REP_CLEAR_AB),  NULL, FALSE);
    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_REP_OPEN_HTML), NULL, FALSE);
}

static void refresh_reports_list(HWND hwnd, ui_state_t *st) {
    HWND lb = GetDlgItem(hwnd, IDC_LST_REPORTS);
    gp_report_file_t *rf;
    size_t raw_cnt, i;

    if (!st || !st->reports) return;
    st->report_count = 0;
    st->rep_sel = -1;
    st->rep_idx_a = -1;
    st->rep_idx_b = -1;

    rf = (gp_report_file_t *)calloc(GP_MAX_REPORTS_UI, sizeof(gp_report_file_t));
    if (!rf) return;
    raw_cnt = gp_win32_list_json_reports(rf, GP_MAX_REPORTS_UI);

    for (i = 0; i < raw_cnt && st->report_count < GP_MAX_REPORTS_UI; i++) {
        char *txt = NULL;
        if (gp_win32_read_text_file(rf[i].json_path, &txt) && txt) {
            gp_report_summary_t s;
            if (gp_report_parse_json(txt, &s)) {
                st->reports[st->report_count].file = rf[i];
                st->reports[st->report_count].sum = s;
                st->report_count++;
            }
            free(txt);
        }
    }
    free(rf);

    if (lb) {
        SendMessageW(lb, WM_SETREDRAW, FALSE, 0);
        SendMessageW(lb, LB_RESETCONTENT, 0, 0);
        for (i = 0; i < st->report_count; i++) {
            lb_add_utf8(lb, st->reports[i].sum.game);
        }
        if (st->report_count > 0) {
            SendMessageW(lb, LB_SETCURSEL, 0, 0);
            st->rep_sel = 0;
        }
        SendMessageW(lb, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(lb, NULL, TRUE);
    }
    sync_report_buttons(hwnd, st);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void refresh_logs_list(HWND hwnd, ui_state_t *st, bool force) {
    HWND lb = GetDlgItem(hwnd, IDC_LST_LOGS);
    size_t n, i;
    if (!st || !st->logs || !st->cbs.get_logs) return;
    n = st->cbs.get_logs(st->logs, GP_LOG_MAX_ENTRIES, st->cbs.user);
    if (!force && n == st->log_count &&
        ((n == 0 && st->last_log_seq == 0u) || (n > 0 && st->logs[0].seq == st->last_log_seq))) {
        return;
    }
    st->log_count = n;
    st->last_log_seq = (n > 0) ? st->logs[0].seq : 0u;
    if (lb) {
        SendMessageW(lb, WM_SETREDRAW, FALSE, 0);
        SendMessageW(lb, LB_RESETCONTENT, 0, 0);
        for (i = 0; i < n; i++) {
            lb_add_utf8(lb, st->logs[i].text);
        }
        SendMessageW(lb, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(lb, NULL, TRUE);
    }
}

static void refresh_live_state(HWND hwnd, ui_state_t *st, bool sample_sparkline, bool force_gpu) {
    bool do_gpu = force_gpu;
    if (!st) return;
    if (!do_gpu) {
        if (st->live.boost_active) {
            do_gpu = true;
            st->idle_gpu_ticks = 0u;
        } else {
            /* Idle on Overview: poll NVML every 4s instead of 1s so Optimus laptops can sleep dGPU */
            st->idle_gpu_ticks++;
            if ((st->idle_gpu_ticks % 4u) == 0u) do_gpu = true;
        }
    } else {
        st->idle_gpu_ticks = 0u;
    }
    if (st->cbs.get_live_status) {
        st->cbs.get_live_status(&st->live, do_gpu, st->cbs.user);
    }
    if (sample_sparkline) {
        if (st->live.gpu_available && st->live.gpu_sample_valid && st->live.gpu_core_mhz > 0u) {
            push_spark_val(st->gpu_hist, &st->gpu_hist_count, (float)st->live.gpu_core_mhz);
        }
        if (st->live.total_ram_mb > 0u) {
            uint32_t used = (st->live.total_ram_mb > st->live.free_ram_mb)
                                ? (st->live.total_ram_mb - st->live.free_ram_mb) : 0u;
            float pct = (100.0f * (float)used) / (float)st->live.total_ram_mb;
            push_spark_val(st->ram_hist, &st->ram_hist_count, pct);
        }
    }
    SetDlgItemTextW(hwnd, IDC_BTN_PAUSE, st->live.paused ? L"恢复监控" : L"暂停监控");
    SetDlgItemTextW(hwnd, IDC_BTN_AUTOSTART,
                    (st->cached_autostart_mode != 0) ? L"关闭开机自启" : L"开启开机自启");
    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_PAUSE), NULL, FALSE);
    InvalidateRect(GetDlgItem(hwnd, IDC_BTN_AUTOSTART), NULL, FALSE);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void sync_refresh_timer(HWND hwnd, ui_state_t *st) {
    bool want_timer = st && !st->standalone && IsWindowVisible(hwnd) && !IsIconic(hwnd) &&
                      (st->active_tab == 0 || st->active_tab == 4);
    if (want_timer && !st->timer_running) {
        SetTimer(hwnd, IDT_REFRESH, 1000, NULL);
        st->timer_running = true;
    } else if (!want_timer && st->timer_running) {
        KillTimer(hwnd, IDT_REFRESH);
        st->timer_running = false;
    }
}

static void sync_settings_subtab_visibility(HWND hwnd, ui_state_t *st) {
    int id;
    bool on_settings = (st->active_tab == 3);
    for (id = 2401; id <= 2409; id++) {
        HWND c = GetDlgItem(hwnd, id);
        if (c) ShowWindow(c, on_settings ? SW_SHOW : SW_HIDE);
    }
    for (id = 2410; id <= 2449; id++) {
        HWND c = GetDlgItem(hwnd, id);
        if (c) ShowWindow(c, (on_settings && st->active_set_tab == 0) ? SW_SHOW : SW_HIDE);
    }
    for (id = 2450; id <= 2499; id++) {
        HWND c = GetDlgItem(hwnd, id);
        if (c) ShowWindow(c, (on_settings && st->active_set_tab == 1) ? SW_SHOW : SW_HIDE);
    }
    if (on_settings) {
        InvalidateRect(GetDlgItem(hwnd, IDC_SET_TAB_SCHED), NULL, FALSE);
        InvalidateRect(GetDlgItem(hwnd, IDC_SET_TAB_DIAG),  NULL, FALSE);
    }
}

static void switch_tab(HWND hwnd, ui_state_t *st, int tab) {
    int id;
    if (!st) return;
    if (tab < 0 || tab > 4) tab = 0;
    if (st->standalone && (tab == 0 || tab == 4)) tab = 3;
    st->active_tab = tab;

    for (id = 2100; id <= 2199; id++) {
        HWND c = GetDlgItem(hwnd, id);
        if (c) ShowWindow(c, (tab == 0) ? SW_SHOW : SW_HIDE);
    }
    for (id = 2200; id <= 2299; id++) {
        HWND c = GetDlgItem(hwnd, id);
        if (c) ShowWindow(c, (tab == 1) ? SW_SHOW : SW_HIDE);
    }
    for (id = 2300; id <= 2399; id++) {
        HWND c = GetDlgItem(hwnd, id);
        if (c) ShowWindow(c, (tab == 2) ? SW_SHOW : SW_HIDE);
    }
    sync_settings_subtab_visibility(hwnd, st);
    for (id = 2500; id <= 2599; id++) {
        HWND c = GetDlgItem(hwnd, id);
        if (c) ShowWindow(c, (tab == 4) ? SW_SHOW : SW_HIDE);
    }

    for (id = IDC_NAV_OVERVIEW; id <= IDC_NAV_LOGS; id++) {
        InvalidateRect(GetDlgItem(hwnd, id), NULL, FALSE);
    }

    if (tab == 0) refresh_live_state(hwnd, st, true, true);
    if (tab == 1) {
        if (st->cbs.get_live_status) st->cbs.get_live_status(&st->live, false, st->cbs.user);
        refresh_running_processes(hwnd, st);
        refresh_rule_listbox(hwnd, st);
    }
    if (tab == 2) refresh_reports_list(hwnd, st);
    if (tab == 4) refresh_logs_list(hwnd, st, true);
    sync_refresh_timer(hwnd, st);
    InvalidateRect(hwnd, NULL, FALSE);
}

static bool get_candidate_exe(HWND hwnd, ui_state_t *st, char *out_exe, size_t cap) {
    WCHAR wbuf[256];
    char raw[256] = "";
    HWND h_edt = GetDlgItem(hwnd, IDC_EDT_MANUAL);
    HWND h_lb  = GetDlgItem(hwnd, IDC_LST_RUNNING);
    const char *base;
    size_t len;

    if (!out_exe || cap == 0) return false;
    out_exe[0] = '\0';

    if (h_edt && GetWindowTextW(h_edt, wbuf, 256) > 0) {
        WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, raw, (int)sizeof(raw), NULL, NULL);
    }
    {
        char *s = raw;
        while (*s && isspace((unsigned char)*s)) s++;
        if (s != raw) memmove(raw, s, strlen(s) + 1);
        len = strlen(raw);
        while (len > 0 && isspace((unsigned char)raw[len - 1])) raw[--len] = '\0';
    }
    if (raw[0] == '\0' && h_lb) {
        LRESULT sel = SendMessageW(h_lb, LB_GETCURSEL, 0, 0);
        if (sel != LB_ERR && sel >= 0) {
            lb_get_item_utf8(h_lb, (int)sel, raw, sizeof(raw));
        }
    }
    if (raw[0] == '\0') return false;
    base = gp_basename(raw);
    if (strchr(base, '*') || strchr(base, '?')) {
        ui_show_msgbox(hwnd, st, L"不支持通配符 * 或 ?，请填写准确的 .exe 进程名。", MB_ICONWARNING | MB_OK);
        return false;
    }
    len = strlen(base);
    if (len == 0 || len + 5 >= cap) return false;
    if (len < 4 || !gp_str_ieq(base + len - 4, ".exe")) {
        snprintf(out_exe, cap, "%s.exe", base);
    } else {
        snprintf(out_exe, cap, "%s", base);
    }
    return true;
}

static void add_to_active_rule(HWND hwnd, ui_state_t *st) {
    char exe[GP_MAX_NAME_LEN];
    char (*arr)[GP_MAX_NAME_LEN];
    size_t *cnt;
    gp_config_t *cfg = &st->working_bundle.base_cfg;

    if (!st) return;
    if (!get_candidate_exe(hwnd, st, exe, sizeof(exe))) {
        if (!ui_alive_after_modal(hwnd)) return;
        show_inline_toast(hwnd, st, L"请先选择进程或输入名称");
        return;
    }
    if (st->active_rule_cat == 1 && gp_is_hard_protected(exe)) {
        ui_show_msgbox(hwnd, st, L"该进程属于系统核心 / 显卡驱动 / Afterburner / Steam / 反作弊内置保护项，无法加入压制名单。", MB_ICONWARNING | MB_OK);
        return;
    }
    if (st->active_rule_cat == 0) {
        arr = cfg->games;
        cnt = &cfg->game_count;
    } else if (st->active_rule_cat == 1) {
        arr = cfg->throttle_apps;
        cnt = &cfg->throttle_count;
    } else {
        arr = cfg->user_protect;
        cnt = &cfg->user_protect_count;
    }
    if (arr_contains_ieq(arr, *cnt, exe)) return;
    if (*cnt >= GP_MAX_LIST_ITEMS) {
        ui_show_msgbox(hwnd, st, L"当前分类已达到最大条目上限。", MB_ICONWARNING | MB_OK);
        return;
    }
    if (st->active_rule_cat == 0 || st->active_rule_cat == 2) {
        arr_remove_ieq(cfg->throttle_apps, &cfg->throttle_count, exe);
    } else if (arr_contains_ieq(cfg->games, cfg->game_count, exe) ||
               arr_contains_ieq(cfg->user_protect, cfg->user_protect_count, exe)) {
        ui_show_msgbox(hwnd, st, L"该进程已在“监控游戏”或“白名单”中，请先从原列表移除。", MB_ICONWARNING | MB_OK);
        return;
    }
    snprintf(arr[*cnt], GP_MAX_NAME_LEN, "%s", exe);
    (*cnt)++;
    SetDlgItemTextW(hwnd, IDC_EDT_MANUAL, L"");
    refresh_rule_listbox(hwnd, st);
    {
        HWND lb = GetDlgItem(hwnd, IDC_LST_RULE);
        if (lb && *cnt > 0u) {
            SendMessageW(lb, LB_SETCURSEL, (WPARAM)(*cnt - 1u), 0);
            if (st->active_rule_cat == 0) {
                sync_profile_editor_for_selection(hwnd, st);
            }
        }
    }
    InvalidateRect(GetDlgItem(hwnd, IDC_LST_RUNNING), NULL, FALSE);
    mark_dirty(hwnd, st);
}

static void remove_from_active_rule(HWND hwnd, ui_state_t *st) {
    HWND lb = GetDlgItem(hwnd, IDC_LST_RULE);
    LRESULT sel;
    char exe[GP_MAX_NAME_LEN];
    gp_config_t *cfg = &st->working_bundle.base_cfg;
    if (!lb || !st) return;
    sel = SendMessageW(lb, LB_GETCURSEL, 0, 0);
    if (sel == LB_ERR || sel < 0) return;
    if (!lb_get_item_utf8(lb, (int)sel, exe, sizeof(exe))) return;

    if (st->active_rule_cat == 0) {
        arr_remove_ieq(cfg->games, &cfg->game_count, exe);
        (void)gp_config_bundle_remove_profile(&st->working_bundle, exe);
    } else if (st->active_rule_cat == 1) {
        arr_remove_ieq(cfg->throttle_apps, &cfg->throttle_count, exe);
    } else {
        arr_remove_ieq(cfg->user_protect, &cfg->user_protect_count, exe);
    }
    refresh_rule_listbox(hwnd, st);
    {
        LRESULT rem_cnt = SendMessageW(lb, LB_GETCOUNT, 0, 0);
        if (rem_cnt > 0) {
            LRESULT next_sel = (sel < rem_cnt) ? sel : (rem_cnt - 1);
            SendMessageW(lb, LB_SETCURSEL, (WPARAM)next_sel, 0);
            if (st->active_rule_cat == 0) {
                sync_profile_editor_for_selection(hwnd, st);
            }
        }
    }
    InvalidateRect(GetDlgItem(hwnd, IDC_LST_RUNNING), NULL, FALSE);
    mark_dirty(hwnd, st);
}

static void handle_scan_steam_games(HWND hwnd, ui_state_t *st) {
    gp_steam_game_t *found;
    size_t cnt, added = 0u, i;
    gp_config_t *cfg = &st->working_bundle.base_cfg;
    WCHAR msg[64];

    found = (gp_steam_game_t *)calloc(64u, sizeof(gp_steam_game_t));
    if (!found) return;
    cnt = gp_win32_scan_steam_games(found, 64u);

    for (i = 0; i < cnt && cfg->game_count < GP_MAX_LIST_ITEMS; i++) {
        if (gp_is_hard_protected(found[i].exe_name)) continue;
        /* Never hijack background utilities already listed in [throttle] or [protect] */
        if (arr_contains_ieq(cfg->throttle_apps, cfg->throttle_count, found[i].exe_name)) continue;
        if (arr_contains_ieq(cfg->user_protect, cfg->user_protect_count, found[i].exe_name)) continue;
        if (!arr_contains_ieq(cfg->games, cfg->game_count, found[i].exe_name)) {
            snprintf(cfg->games[cfg->game_count++], GP_MAX_NAME_LEN, "%s", found[i].exe_name);
            if (found[i].full_path[0] != '\0') {
                (void)get_cached_exe_icon(st, found[i].exe_name, found[i].full_path);
            }
            added++;
        }
    }
    free(found);

    if (added > 0u) {
        st->active_rule_cat = 0;
        refresh_rule_listbox(hwnd, st);
        mark_dirty(hwnd, st);
        _snwprintf(msg, 64, L"✓ 新增 %lu 款 Steam 游戏 (记得保存)", (unsigned long)added);
        msg[63] = L'\0';
        show_inline_toast(hwnd, st, msg);
    } else if (cnt > 0u) {
        show_inline_toast(hwnd, st, L"Steam 已装游戏均已在列表");
    } else {
        show_inline_toast(hwnd, st, L"未检测到本地 Steam 游戏库");
    }
}

static void handle_apply_game_profile(HWND hwnd, ui_state_t *st) {
    gp_game_profile_t prof;
    const gp_game_profile_t *existing;
    LRESULT s_stut, s_ab, s_tmr, s_ext;
    bool has_any;

    if (!st || st->prof_game[0] == '\0') return;
    memset(&prof, 0, sizeof(prof));
    existing = gp_config_find_profile(&st->working_bundle, st->prof_game);
    if (existing) prof = *existing;
    snprintf(prof.game_name, sizeof(prof.game_name), "%s", st->prof_game);

    s_stut = SendDlgItemMessageW(hwnd, IDC_CMB_PROF_STUT, CB_GETCURSEL, 0, 0);
    if (s_stut > 0 && (size_t)(s_stut - 1) < sizeof(k_stutter_opts) / sizeof(k_stutter_opts[0])) {
        prof.has_stutter_threshold_ms = true;
        prof.stutter_threshold_ms = k_stutter_opts[s_stut - 1];
    } else {
        prof.has_stutter_threshold_ms = false;
    }

    s_ab = SendDlgItemMessageW(hwnd, IDC_CMB_PROF_AB, CB_GETCURSEL, 0, 0);
    if (s_ab > 0 && s_ab <= 6) {
        prof.has_ab_game_profile = true;
        prof.afterburner_game_profile = (uint32_t)(s_ab - 1);
    } else {
        prof.has_ab_game_profile = false;
    }

    s_tmr = SendDlgItemMessageW(hwnd, IDC_CMB_PROF_TIMER, CB_GETCURSEL, 0, 0);
    if (s_tmr == 1 || s_tmr == 2) {
        prof.has_high_res_timer = true;
        prof.enable_high_res_timer = (s_tmr == 1);
    } else {
        prof.has_high_res_timer = false;
    }

    s_ext = SendDlgItemMessageW(hwnd, IDC_CMB_PROF_EXT, CB_GETCURSEL, 0, 0);
    if (s_ext == 1 || s_ext == 2) {
        prof.has_extreme_power_tweaks = true;
        prof.extreme_power_tweaks = (s_ext == 1);
    } else {
        prof.has_extreme_power_tweaks = false;
    }

    has_any = prof.has_stutter_threshold_ms || prof.has_ab_game_profile ||
              prof.has_ab_idle_profile || prof.has_high_res_timer ||
              prof.has_extreme_power_tweaks || (prof.extra_throttle_count > 0u);

    if (!has_any) {
        if (gp_config_bundle_remove_profile(&st->working_bundle, st->prof_game)) {
            sync_profile_editor_for_selection(hwnd, st);
            InvalidateRect(GetDlgItem(hwnd, IDC_LST_RULE), NULL, FALSE);
            mark_dirty(hwnd, st);
        }
        st->prof_dirty = false;
        show_inline_toast(hwnd, st, L"已恢复该游戏跟随全局");
        return;
    }

    if (gp_config_bundle_upsert_profile(&st->working_bundle, &prof)) {
        sync_profile_editor_for_selection(hwnd, st);
        InvalidateRect(GetDlgItem(hwnd, IDC_LST_RULE), NULL, FALSE);
        mark_dirty(hwnd, st);
        st->prof_dirty = false;
        show_inline_toast(hwnd, st, L"✓ 已更新游戏独立档 (记得保存)");
    }
}

static void handle_clear_game_profile(HWND hwnd, ui_state_t *st) {
    if (!st || st->prof_game[0] == '\0') return;
    if (gp_config_bundle_remove_profile(&st->working_bundle, st->prof_game)) {
        sync_profile_editor_for_selection(hwnd, st);
        InvalidateRect(GetDlgItem(hwnd, IDC_LST_RULE), NULL, FALSE);
        mark_dirty(hwnd, st);
        st->prof_dirty = false;
        show_inline_toast(hwnd, st, L"已恢复该游戏跟随全局");
    }
}

static bool browse_exe_into_edit(HWND hwnd, ui_state_t *st, int edit_id, bool base_only, const WCHAR *title) {
    OPENFILENAMEW ofn;
    WCHAR file_buf[MAX_PATH];
    memset(&ofn, 0, sizeof(ofn));
    memset(file_buf, 0, sizeof(file_buf));
    ofn.lStructSize = (DWORD)sizeof(ofn);
    ofn.hwndOwner   = hwnd;
    ofn.lpstrFilter = L"可执行文件 (*.exe)\0*.exe\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile   = file_buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrTitle  = title;
    ofn.Flags       = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    {
        BOOL ok;
        if (st) st->modal_depth++;
        ok = GetOpenFileNameW(&ofn);
        if (!IsWindow(hwnd)) return false;
        st = (ui_state_t *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
        if (st) {
            if (st->modal_depth > 0) st->modal_depth--;
            if (st->close_pending && st->modal_depth == 0) {
                DestroyWindow(hwnd);
                return false;
            }
        }
        if (ok) {
            if (base_only) {
                const WCHAR *slash = wcsrchr(file_buf, L'\\');
                const WCHAR *base = slash ? (slash + 1) : file_buf;
                SetDlgItemTextW(hwnd, edit_id, base);
                SendDlgItemMessageW(hwnd, IDC_LST_RUNNING, LB_SETCURSEL, (WPARAM)-1, 0);
            } else {
                SetDlgItemTextW(hwnd, edit_id, file_buf);
            }
            return true;
        }
    }
    return false;
}

static void handle_save_config(HWND hwnd, ui_state_t *st) {
    gp_config_bundle_t *updated;
    if (st && st->prof_dirty && st->prof_game[0] != '\0') {
        handle_apply_game_profile(hwnd, st);
    }
    updated = (gp_config_bundle_t *)calloc(1, sizeof(gp_config_bundle_t));
    if (!updated) return;

    *updated = st->working_bundle;
    if (st->cbs.get_bundle) {
        gp_config_bundle_t *live_b = (gp_config_bundle_t *)calloc(1, sizeof(gp_config_bundle_t));
        if (live_b) {
            st->cbs.get_bundle(live_b, st->cbs.user);
            snprintf(updated->base_cfg.power_plan_name, sizeof(updated->base_cfg.power_plan_name),
                     "%s", live_b->base_cfg.power_plan_name);
            updated->base_cfg.fallback_poll_ms = live_b->base_cfg.fallback_poll_ms;
            updated->base_cfg.telemetry_interval_ms = live_b->base_cfg.telemetry_interval_ms;
            free(live_b);
        }
    }
    collect_combos_into_cfg(hwnd, &updated->base_cfg);
    if (updated->base_cfg.game_count == 0) {
        free(updated);
        ui_show_msgbox(hwnd, st, L"监控游戏列表不能为空，请至少保留一个游戏进程。", MB_ICONWARNING | MB_OK);
        return;
    }
    if (st->cbs.save_and_apply_bundle && st->cbs.save_and_apply_bundle(updated, st->cbs.user)) {
        st->base_bundle = *updated;
        st->working_bundle = *updated;
        st->dirty = false;
        load_settings_into_ui(hwnd, st);
        refresh_rule_listbox(hwnd, st);
        refresh_live_state(hwnd, st, false, false);
        show_inline_toast(hwnd, st, L"✓ 已保存并生效");
    } else {
        ui_show_msgbox(hwnd, st, L"写入 gamepulse.ini 失败，请检查程序所在目录的写入权限。", MB_ICONERROR | MB_OK);
    }
    free(updated);
}

static void handle_copy_all_logs(HWND hwnd, ui_state_t *st) {
    char *buf;
    size_t cap = 65536u, pos = 0u, i;
    if (!st || !st->logs || st->log_count == 0u) {
        show_inline_toast(hwnd, st, L"暂无日志可复制");
        return;
    }
    buf = (char *)calloc(1, cap);
    if (!buf) return;
    for (i = 0; i < st->log_count && pos + 8u < cap; i++) {
        int n = snprintf(buf + pos, cap - pos, "[%s] %s\r\n",
                         st->logs[i].time_str, st->logs[i].text);
        if (n > 0) pos += ((size_t)n >= cap - pos) ? (cap - 1u - pos) : (size_t)n;
    }
    if (gp_win32_copy_text_to_clipboard(hwnd, buf)) {
        show_inline_toast(hwnd, st, L"✓ 已复制全部日志到剪贴板");
    }
    free(buf);
}

/* ==================== GDI+ CANVAS PAINTING ==================== */
static void draw_card(HDC hdc, int x, int y, int w, int h, const ui_palette_t *pal, int dpi) {
    gp_gfx_round_rect(hdc, sx(x, dpi), sx(y, dpi), sx(w, dpi), sx(h, dpi),
                      sx(8, dpi), pal->card_bg, 255u, pal->border, 255u, 1.0f);
}

static void draw_text_rc(HDC hdc, HFONT font, COLORREF color, const WCHAR *text,
                         int x, int y, int w, int h, UINT fmt, int dpi) {
    RECT rc;
    HGDIOBJ old_f = SelectObject(hdc, font);
    rc.left   = sx(x, dpi);
    rc.top    = sx(y, dpi);
    rc.right  = sx(x + w, dpi);
    rc.bottom = sx(y + h, dpi);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);
    DrawTextW(hdc, text, -1, &rc, fmt | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(hdc, old_f);
}

static void draw_header_badge(HDC hdc, ui_state_t *st, int right_x, int dpi) {
    if (st->toast_active && st->toast_text[0] != L'\0') {
        draw_text_rc(hdc, st->f_semibold, st->pal.green_text, st->toast_text,
                     right_x - 210, 18, 202, 24, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, dpi);
    } else if (st->dirty) {
        draw_text_rc(hdc, st->f_small, st->pal.amber_text, L"● 有未保存修改",
                     right_x - 160, 18, 152, 24, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, dpi);
    }
}

static void draw_ab_row(HDC hdc, const ui_state_t *st, int y, const WCHAR *lbl,
                        double va, bool valid_a, double vb, bool valid_b,
                        const WCHAR *unit, int dir, int dpi) {
    /* dir: 1 = higher better, -1 = lower better, 0 = neutral */
    WCHAR wa[48], wb[48], wd[48];
    COLORREF dcol = st->pal.text_secondary;

    if (valid_a) _snwprintf(wa, 48, L"%.1f%ls", va, unit);
    else         _snwprintf(wa, 48, L"--");
    wa[47] = L'\0';

    if (valid_b) _snwprintf(wb, 48, L"%.1f%ls", vb, unit);
    else         _snwprintf(wb, 48, L"--");
    wb[47] = L'\0';

    if (!valid_a || !valid_b) {
        _snwprintf(wd, 48, L"--");
        dcol = st->pal.text_muted;
    } else {
        double diff = vb - va;
        if (diff > 0.05 || diff < -0.05) {
            bool better = (dir < 0) ? (diff < 0.0) : (diff > 0.0);
            if (dir != 0) dcol = better ? st->pal.green_text : st->pal.danger_text;
            _snwprintf(wd, 48, L"%ls%+.1f", (diff > 0.0) ? L"↑ " : L"↓ ", diff);
        } else {
            _snwprintf(wd, 48, L"持平");
        }
    }
    wd[47] = L'\0';

    draw_text_rc(hdc, st->f_regular, st->pal.text_secondary, lbl, 512, y, 92, 22, DT_LEFT | DT_VCENTER | DT_SINGLELINE, dpi);
    draw_text_rc(hdc, st->f_regular, st->pal.text_primary,   wa,  606, y, 72, 22, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, dpi);
    draw_text_rc(hdc, st->f_semibold,st->pal.text_primary,   wb,  682, y, 72, 22, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, dpi);
    draw_text_rc(hdc, st->f_semibold,dcol,                   wd,  758, y, 66, 22, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, dpi);
}

static void paint_reports_right_panel(HDC hdc, ui_state_t *st, int dpi) {
    const ui_palette_t *pal = &st->pal;
    WCHAR w1[192], w2[256];
    char buf[256];

    draw_card(hdc, 496, 54, 342, 506, pal, dpi);

    if (st->report_count == 0u) {
        draw_text_rc(hdc, st->f_title, pal->text_secondary, L"暂无对局战报", 514, 210, 306, 28, DT_CENTER | DT_SINGLELINE, dpi);
        draw_text_rc(hdc, st->f_small, pal->text_muted, L"结束一局受监控游戏后，战报将自动出现在此（管理员模式含 ETW 帧时间数据）。",
                     514, 246, 306, 40, DT_CENTER | DT_WORDBREAK, dpi);
        return;
    }

    if (st->rep_idx_a >= 0 && st->rep_idx_b >= 0 &&
        (size_t)st->rep_idx_a < st->report_count && (size_t)st->rep_idx_b < st->report_count) {
        /* CapFrameX-style visual A/B comparison view */
        const ui_report_item_t *ra = &st->reports[st->rep_idx_a];
        const ui_report_item_t *rb = &st->reports[st->rep_idx_b];
        int y = 148;
        HPEN dp = CreatePen(PS_SOLID, 1, pal->divider);
        HGDIOBJ op;

        draw_text_rc(hdc, st->f_semibold, pal->text_primary, L"A / B 对局性能对比", 512, 66, 310, 22, DT_LEFT | DT_SINGLELINE, dpi);
        snprintf(buf, sizeof(buf), "基线 A: %s (%s)", ra->sum.game, ra->file.date_str);
        utf8_to_wide(buf, w1, 192);
        draw_text_rc(hdc, st->f_small, pal->accent, w1, 512, 90, 310, 16, DT_LEFT | DT_SINGLELINE, dpi);
        snprintf(buf, sizeof(buf), "目标 B: %s (%s)", rb->sum.game, rb->file.date_str);
        utf8_to_wide(buf, w2, 256);
        draw_text_rc(hdc, st->f_small, pal->green_text, w2, 512, 108, 310, 16, DT_LEFT | DT_SINGLELINE, dpi);

        draw_text_rc(hdc, st->f_small, pal->text_muted, L"指标",  512, 128, 92, 16, DT_LEFT | DT_SINGLELINE, dpi);
        draw_text_rc(hdc, st->f_small, pal->text_muted, L"基线 A", 606, 128, 72, 16, DT_RIGHT | DT_SINGLELINE, dpi);
        draw_text_rc(hdc, st->f_small, pal->text_muted, L"目标 B", 682, 128, 72, 16, DT_RIGHT | DT_SINGLELINE, dpi);
        draw_text_rc(hdc, st->f_small, pal->text_muted, L"变化",  758, 128, 66, 16, DT_RIGHT | DT_SINGLELINE, dpi);

        op = SelectObject(hdc, dp);
        MoveToEx(hdc, sx(512, dpi), sx(146, dpi), NULL);
        LineTo(hdc, sx(824, dpi), sx(146, dpi));
        SelectObject(hdc, op);
        DeleteObject(dp);

        {
            bool fta = (ra->sum.total_frames > 0ULL);
            bool ftb = (rb->sum.total_frames > 0ULL);
            bool gpa = (ra->sum.gpu_samples > 0u);
            bool gpb = (rb->sum.gpu_samples > 0u);
            draw_ab_row(hdc, st, y, L"平均帧率",   ra->sum.avg_fps,    fta, rb->sum.avg_fps,    ftb, L"",    1, dpi); y += 34;
            draw_ab_row(hdc, st, y, L"1% Low 帧",  ra->sum.low_1_fps,  fta, rb->sum.low_1_fps,  ftb, L"",    1, dpi); y += 34;
            draw_ab_row(hdc, st, y, L"0.1% Low 帧",ra->sum.low_01_fps, fta, rb->sum.low_01_fps, ftb, L"",    1, dpi); y += 34;
            draw_ab_row(hdc, st, y, L"P99 帧时间", ra->sum.p99_ms,     fta, rb->sum.p99_ms,     ftb, L"ms", -1, dpi); y += 34;
            draw_ab_row(hdc, st, y, L"卡顿尖峰",   (double)ra->sum.stutter_spikes, fta, (double)rb->sum.stutter_spikes, ftb, L"", -1, dpi); y += 34;
            draw_ab_row(hdc, st, y, L"显卡均频",   (double)ra->sum.avg_core_mhz,   gpa && (ra->sum.avg_core_mhz > 0u), (double)rb->sum.avg_core_mhz, gpb && (rb->sum.avg_core_mhz > 0u), L"", 1, dpi); y += 34;
            draw_ab_row(hdc, st, y, L"显卡峰温",   (double)ra->sum.max_temp_c,     gpa, (double)rb->sum.max_temp_c,     gpb, L"°C",-1, dpi); y += 34;
            draw_ab_row(hdc, st, y, L"功耗墙占比", ra->sum.power_cap_pct,          gpa, rb->sum.power_cap_pct,          gpb, L"%", -1, dpi); y += 34;
            draw_ab_row(hdc, st, y, L"最低可用内存",(double)ra->sum.ram_min_free_mb, true, (double)rb->sum.ram_min_free_mb, true, L"", 1, dpi);
        }
        return;
    }

    if (st->rep_sel >= 0 && (size_t)st->rep_sel < st->report_count) {
        const ui_report_item_t *it = &st->reports[st->rep_sel];
        const gp_report_summary_t *s = &it->sum;
        unsigned long mins = (unsigned long)(s->duration_sec / 60ULL);
        unsigned long secs = (unsigned long)(s->duration_sec % 60ULL);

        utf8_to_wide(s->game, w1, 192);
        draw_text_rc(hdc, st->f_hero, pal->text_primary, w1, 512, 66, 220, 26, DT_LEFT | DT_SINGLELINE, dpi);
        utf8_to_wide(it->file.date_str, w2, 256);
        draw_text_rc(hdc, st->f_small, pal->text_muted, w2, 720, 70, 104, 18, DT_RIGHT | DT_SINGLELINE, dpi);

        snprintf(buf, sizeof(buf), "时长 %lu 分 %02lu 秒  ·  %s", mins, secs,
                 s->gpu_name[0] ? s->gpu_name : "未记录显卡");
        utf8_to_wide(buf, w2, 256);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, w2, 512, 94, 312, 18, DT_LEFT | DT_SINGLELINE, dpi);

        /* 2x3 KPI mini-cards */
        {
            static const struct { int x; int y; const WCHAR *lbl; } kpis[6] = {
                { 512, 124, L"平均 FPS" },
                { 674, 124, L"1% Low FPS" },
                { 512, 196, L"P99 帧时间" },
                { 674, 196, L"卡顿尖峰" },
                { 512, 268, L"显卡均频" },
                { 674, 268, L"峰温 / 功耗墙" }
            };
            char vals[6][48];
            int k;
            if (s->total_frames > 0ULL) {
                snprintf(vals[0], 48, "%.1f", s->avg_fps);
                snprintf(vals[1], 48, "%.1f", s->low_1_fps);
                snprintf(vals[2], 48, "%.1f ms", s->p99_ms);
                snprintf(vals[3], 48, "%u 次", s->stutter_spikes);
            } else {
                snprintf(vals[0], 48, "--");
                snprintf(vals[1], 48, "--");
                snprintf(vals[2], 48, "--");
                snprintf(vals[3], 48, "--");
            }
            if (s->gpu_samples > 0u) {
                if (s->avg_core_mhz > 0u) snprintf(vals[4], 48, "%u MHz", s->avg_core_mhz);
                else snprintf(vals[4], 48, "待机");
                snprintf(vals[5], 48, "%u°C / %.0f%%", s->max_temp_c, s->power_cap_pct);
            } else {
                snprintf(vals[4], 48, "--");
                snprintf(vals[5], 48, "--");
            }
            for (k = 0; k < 6; k++) {
                gp_gfx_round_rect(hdc, sx(kpis[k].x, dpi), sx(kpis[k].y, dpi), sx(150, dpi), sx(62, dpi),
                                  sx(6, dpi), pal->canvas_bg, 255u, pal->border, 255u, 1.0f);
                draw_text_rc(hdc, st->f_small, pal->text_secondary, kpis[k].lbl,
                             kpis[k].x + 10, kpis[k].y + 8, 130, 16, DT_LEFT | DT_SINGLELINE, dpi);
                utf8_to_wide(vals[k], w1, 192);
                draw_text_rc(hdc, st->f_title, pal->text_primary, w1,
                             kpis[k].x + 10, kpis[k].y + 28, 130, 24, DT_LEFT | DT_SINGLELINE, dpi);
            }
        }

        /* Memory & Verdict box */
        gp_gfx_round_rect(hdc, sx(512, dpi), sx(344, dpi), sx(312, dpi), sx(152, dpi),
                          sx(6, dpi), pal->canvas_bg, 255u, pal->border, 255u, 1.0f);
        snprintf(buf, sizeof(buf), "最低可用内存：%u MB  ·  总采样帧数：%llu",
                 s->ram_min_free_mb, (unsigned long long)s->total_frames);
        utf8_to_wide(buf, w2, 256);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, w2, 524, 356, 288, 18, DT_LEFT | DT_SINGLELINE, dpi);

        draw_text_rc(hdc, st->f_semibold, pal->text_primary, L"诊断结论", 524, 384, 288, 18, DT_LEFT | DT_SINGLELINE, dpi);
        utf8_to_wide(s->verdict[0] ? s->verdict : "运行平稳，无明显异常。", w2, 256);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, w2, 524, 408, 288, 76, DT_LEFT | DT_WORDBREAK, dpi);
    }
}

static void paint_window_canvas(HWND hwnd, ui_state_t *st, HDC hdc_out) {
    RECT cli;
    int cw, ch, d;
    HDC hdc;
    HBITMAP hbm, old_bm;
    RECT r_side, r_main;
    HPEN div_pen;
    HGDIOBJ old_pen;
    const ui_palette_t *pal;

    GetClientRect(hwnd, &cli);
    cw = cli.right - cli.left;
    ch = cli.bottom - cli.top;
    if (cw <= 0 || ch <= 0 || !st) return;
    d = st->dpi;
    pal = &st->pal;

    hdc = CreateCompatibleDC(hdc_out);
    hbm = CreateCompatibleBitmap(hdc_out, cw, ch);
    old_bm = (HBITMAP)SelectObject(hdc, hbm);

    r_side.left = 0; r_side.top = 0; r_side.right = sx(UI_SIDEBAR_W, d); r_side.bottom = ch;
    r_main.left = r_side.right; r_main.top = 0; r_main.right = cw; r_main.bottom = ch;
    FillRect(hdc, &r_side, st->br_sidebar);
    FillRect(hdc, &r_main, st->br_canvas);

    div_pen = CreatePen(PS_SOLID, 1, pal->divider);
    old_pen = SelectObject(hdc, div_pen);
    MoveToEx(hdc, r_side.right, 0, NULL);
    LineTo(hdc, r_side.right, ch);
    SelectObject(hdc, old_pen);
    DeleteObject(div_pen);

    /* ---- Sidebar Brand Header ---- */
    gp_gfx_pulse_logo(hdc, sx(18, d), sx(20, d), sx(30, d), d, pal->dark);
    draw_text_rc(hdc, st->f_title, pal->text_primary, L"GamePulse", 56, 17, 110, 22, DT_LEFT | DT_SINGLELINE, d);
    {
        WCHAR wver[32];
        char ver_s[32];
        snprintf(ver_s, sizeof(ver_s), "v%s", GP_VERSION);
        utf8_to_wide(ver_s, wver, 32);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, wver, 57, 37, 100, 16, DT_LEFT | DT_SINGLELINE, d);
    }

    if (!st->standalone) {
        COLORREF dot_col = st->live.paused ? pal->amber : (st->live.boost_active ? pal->green : pal->accent);
        const WCHAR *st_txt = st->live.paused ? L"已暂停" : (st->live.boost_active ? L"加速中" : L"待机守护");
        gp_gfx_round_rect(hdc, sx(16, d), sx(66, d), sx(144, d), sx(28, d),
                          sx(6, d), pal->card_bg, 255u, pal->border, 255u, 1.0f);
        gp_gfx_circle(hdc, sx(31, d), sx(80, d), sx(4, d), dot_col, 255u);
        draw_text_rc(hdc, st->f_semibold, pal->text_primary, st_txt, 42, 70, 108, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary,
                     st->live.etw_active ? L"引擎 · 管理员 ETW" : L"引擎 · 标准轮询",
                     18, 474, 140, 18, DT_LEFT | DT_SINGLELINE, d);
    } else {
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"独立配置模式", 18, 70, 140, 18, DT_LEFT | DT_SINGLELINE, d);
    }

    /* ---- Main Canvas Page Content ---- */
    if (st->active_tab == 0) {
        COLORREF strip_col = st->live.paused ? pal->amber : (st->live.boost_active ? pal->green : pal->accent);
        WCHAR wline1[192], wline2[256];
        char buf[256];

        draw_text_rc(hdc, st->f_title, pal->text_primary, L"运行概览", 198, 18, 200, 26, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary,
                     st->live.on_ac ? L"供电 · 交流电 (AC)" : L"供电 · 电池模式",
                     638, 20, 200, 22, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, d);

        /* Hero Status Card */
        draw_card(hdc, 198, 54, 640, 82, pal, d);
        gp_gfx_round_rect(hdc, sx(200, d), sx(66, d), sx(4, d), sx(58, d), sx(2, d), strip_col, 255u, strip_col, 0u, 0.0f);
        if (st->live.paused) {
            utf8_to_wide("已暂停监控", wline1, 192);
            utf8_to_wide("自动调度已停止，点击右侧按钮恢复保护", wline2, 256);
        } else if (st->live.boost_active) {
            snprintf(buf, sizeof(buf), "加速中 · %s", st->live.active_game[0] ? st->live.active_game : "游戏中");
            utf8_to_wide(buf, wline1, 192);
            snprintf(buf, sizeof(buf), "已无损压制 %zu 个后台进程，退出游戏自动恢复", st->live.throttled_count);
            utf8_to_wide(buf, wline2, 256);
        } else {
            utf8_to_wide("待机守护中", wline1, 192);
            snprintf(buf, sizeof(buf), "正在监控 %zu 款游戏，启动后自动进入加速状态", st->live.watched_game_count);
            utf8_to_wide(buf, wline2, 256);
        }
        draw_text_rc(hdc, st->f_hero, pal->text_primary, wline1, 216, 66, 490, 28, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_regular, pal->text_secondary, wline2, 216, 98, 490, 22, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);

        /* Card 1: GPU + 60s Sparkline */
        draw_card(hdc, 198, 150, 312, 148, pal, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"显卡 (只读监测 · 60s 频率曲线)", 214, 160, 280, 16, DT_LEFT | DT_SINGLELINE, d);
        if (st->live.gpu_available && st->live.gpu_sample_valid) {
            WCHAR wthr[64];
            format_gpu_throttle_zh(st->live.gpu_throttle_mask, wthr, 64);
            if (st->live.gpu_core_mhz > 0u) {
                snprintf(buf, sizeof(buf), "%u°C  ·  %u MHz", st->live.gpu_temp_c, st->live.gpu_core_mhz);
            } else {
                snprintf(buf, sizeof(buf), "%u°C  ·  待机", st->live.gpu_temp_c);
            }
            utf8_to_wide(buf, wline1, 192);
            draw_text_rc(hdc, st->f_hero, pal->text_primary, wline1, 214, 180, 280, 26, DT_LEFT | DT_SINGLELINE, d);
            if (st->live.gpu_power_w > 0.01 || st->live.gpu_power_limit_w > 0.01) {
                _snwprintf(wline2, 256, L"%.1f / %.1f W  ·  %ls",
                           st->live.gpu_power_w, st->live.gpu_power_limit_w, wthr);
            } else {
                _snwprintf(wline2, 256, L"状态 · %ls", wthr);
            }
            wline2[255] = L'\0';
            draw_text_rc(hdc, st->f_small, pal->text_secondary, wline2, 214, 208, 280, 16, DT_LEFT | DT_SINGLELINE, d);
            utf8_to_wide(st->live.gpu_name, wline2, 256);
            draw_text_rc(hdc, st->f_small, pal->text_muted, wline2, 214, 226, 280, 15, DT_LEFT | DT_SINGLELINE, d);
        } else if (st->live.gpu_available) {
            draw_text_rc(hdc, st->f_title, pal->text_primary, L"独显休眠中", 214, 184, 280, 26, DT_LEFT | DT_SINGLELINE, d);
            utf8_to_wide(st->live.gpu_name, wline2, 256);
            draw_text_rc(hdc, st->f_small, pal->text_secondary, wline2, 214, 214, 280, 18, DT_LEFT | DT_SINGLELINE, d);
        } else {
            draw_text_rc(hdc, st->f_title, pal->text_secondary, L"未检测到 NVML", 214, 184, 280, 26, DT_LEFT | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_small, pal->text_muted, L"非 NVIDIA 显卡或驱动未就绪", 214, 214, 280, 18, DT_LEFT | DT_SINGLELINE, d);
        }
        gp_gfx_round_rect(hdc, sx(214, d), sx(248, d), sx(280, d), sx(38, d),
                          sx(5, d), pal->canvas_bg, 255u, pal->divider, 255u, 1.0f);
        if (st->gpu_hist_count >= 2u) {
            float mn = st->gpu_hist[0], mx = st->gpu_hist[0];
            size_t k;
            for (k = 1; k < st->gpu_hist_count; k++) {
                if (st->gpu_hist[k] < mn) mn = st->gpu_hist[k];
                if (st->gpu_hist[k] > mx) mx = st->gpu_hist[k];
            }
            if (mx - mn < 200.0f) { mn = (mn > 150.0f) ? (mn - 150.0f) : 0.0f; mx += 150.0f; }
            gp_gfx_sparkline(hdc, sx(218, d), sx(252, d), sx(272, d), sx(30, d),
                             st->gpu_hist, st->gpu_hist_count, mn, mx, pal->green, pal->green, 42u);
        } else {
            draw_text_rc(hdc, st->f_small, pal->text_muted, L"采样曲线就绪后自动绘制",
                         218, 258, 272, 18, DT_CENTER | DT_SINGLELINE, d);
        }

        /* Card 2: Memory + Usage Bar + 60s Sparkline */
        draw_card(hdc, 526, 150, 312, 148, pal, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"系统内存 (60s 占用曲线)", 542, 160, 280, 16, DT_LEFT | DT_SINGLELINE, d);
        snprintf(buf, sizeof(buf), "%u MB 可用", st->live.free_ram_mb);
        utf8_to_wide(buf, wline1, 192);
        draw_text_rc(hdc, st->f_hero, pal->text_primary, wline1, 542, 180, 280, 26, DT_LEFT | DT_SINGLELINE, d);
        {
            uint32_t total = st->live.total_ram_mb ? st->live.total_ram_mb : 1u;
            uint32_t used = (total > st->live.free_ram_mb) ? (total - st->live.free_ram_mb) : 0u;
            uint32_t pct = (used * 100u) / total;
            int bar_w = 280;
            int fill_w = (int)((bar_w * (int)pct) / 100);
            COLORREF bcol = (pct >= 85u) ? pal->amber : pal->accent;
            gp_gfx_round_rect(hdc, sx(542, d), sx(212, d), sx(bar_w, d), sx(6, d), sx(3, d), pal->bar_track, 255u, pal->bar_track, 0u, 0.0f);
            if (fill_w > 2) {
                gp_gfx_round_rect(hdc, sx(542, d), sx(212, d), sx(fill_w, d), sx(6, d), sx(3, d), bcol, 255u, bcol, 0u, 0.0f);
            }
            snprintf(buf, sizeof(buf), "总计 %u MB  ·  已用 %u%%", st->live.total_ram_mb, pct);
            utf8_to_wide(buf, wline2, 256);
            draw_text_rc(hdc, st->f_small, pal->text_secondary, wline2, 542, 224, 280, 16, DT_LEFT | DT_SINGLELINE, d);
        }
        gp_gfx_round_rect(hdc, sx(542, d), sx(248, d), sx(280, d), sx(38, d),
                          sx(5, d), pal->canvas_bg, 255u, pal->divider, 255u, 1.0f);
        if (st->ram_hist_count >= 2u) {
            gp_gfx_sparkline(hdc, sx(546, d), sx(252, d), sx(272, d), sx(30, d),
                             st->ram_hist, st->ram_hist_count, 0.0f, 100.0f, pal->accent, pal->accent, 42u);
        }

        /* Card 3: CPU Topology */
        draw_card(hdc, 198, 312, 312, 112, pal, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"处理器调度拓扑", 214, 324, 280, 16, DT_LEFT | DT_SINGLELINE, d);
        if (st->live.topo_kind == GP_TOPO_HYBRID_ECORE) {
            snprintf(buf, sizeof(buf), "异构大小核 (%u P / %zu E)", st->live.topo_primary, st->live.topo_bg);
            utf8_to_wide(buf, wline1, 192);
            snprintf(buf, sizeof(buf), "后台绑定小核 · 已压制 %zu 个进程", st->live.throttled_count);
            utf8_to_wide(buf, wline2, 256);
        } else if (st->live.topo_kind == GP_TOPO_MULTI_CCD) {
            snprintf(buf, sizeof(buf), "多 CCD 架构 (%u 主 / %zu 副)", st->live.topo_primary, st->live.topo_bg);
            utf8_to_wide(buf, wline1, 192);
            snprintf(buf, sizeof(buf), "后台绑定副 CCD · 已压制 %zu 个进程", st->live.throttled_count);
            utf8_to_wide(buf, wline2, 256);
        } else if (st->live.topo_kind == GP_TOPO_HOMOGENEOUS) {
            snprintf(buf, sizeof(buf), "对称多核 (%u 逻辑线程)", st->live.topo_total);
            utf8_to_wide(buf, wline1, 192);
            snprintf(buf, sizeof(buf), "EcoQoS 调度 · 已压制 %zu 个进程", st->live.throttled_count);
            utf8_to_wide(buf, wline2, 256);
        } else {
            utf8_to_wide("标准多核处理器", wline1, 192);
            snprintf(buf, sizeof(buf), "EcoQoS 调度 · 已压制 %zu 个进程", st->live.throttled_count);
            utf8_to_wide(buf, wline2, 256);
        }
        draw_text_rc(hdc, st->f_title, pal->text_primary, wline1, 214, 348, 280, 26, DT_LEFT | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, wline2, 214, 384, 280, 18, DT_LEFT | DT_SINGLELINE, d);

        /* Card 4: Power & AutoStart */
        draw_card(hdc, 526, 312, 312, 112, pal, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"电源方案与自启", 542, 324, 280, 16, DT_LEFT | DT_SINGLELINE, d);
        utf8_to_wide(st->live.power_name[0] ? st->live.power_name : "默认方案", wline1, 192);
        draw_text_rc(hdc, st->f_title, pal->text_primary, wline1, 542, 348, 280, 26, DT_LEFT | DT_SINGLELINE, d);
        {
            const char *as_s = (st->cached_autostart_mode == 1) ? "计划任务 (免 UAC)"
                             : ((st->cached_autostart_mode == 2) ? "登录自启" : "未开启");
            snprintf(buf, sizeof(buf), "开机自启：%s", as_s);
            utf8_to_wide(buf, wline2, 256);
            draw_text_rc(hdc, st->f_small, pal->text_secondary, wline2, 542, 384, 280, 18, DT_LEFT | DT_SINGLELINE, d);
        }

        /* Quick Action Bar Card */
        draw_card(hdc, 198, 438, 640, 82, pal, d);
        draw_text_rc(hdc, st->f_small, pal->text_muted,
                     L"已内置保护：NVIDIA 驱动、MSI Afterburner / RTSS、Steam、反作弊与系统核心",
                     198, 534, 640, 18, DT_LEFT | DT_SINGLELINE, d);

    } else if (st->active_tab == 1) {
        WCHAR wprof[128];
        draw_text_rc(hdc, st->f_title, pal->text_primary, L"进程规则", 198, 18, 200, 26, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_header_badge(hdc, st, 724, d);

        /* Left Card */
        draw_card(hdc, 198, 54, 294, 506, pal, d);
        draw_text_rc(hdc, st->f_semibold, pal->text_primary, L"运行中的进程", 212, 66, 260, 18, DT_LEFT | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_small, pal->text_muted, L"真实程序图标 · 双击条目快速加入右侧", 212, 85, 260, 15, DT_LEFT | DT_SINGLELINE, d);

        /* Right Top Card */
        draw_card(hdc, 506, 54, 332, 332, pal, d);

        /* Right Bottom Card: Per-Game Profile Inspector */
        draw_card(hdc, 506, 398, 332, 162, pal, d);
        if (st->prof_game[0] != '\0') {
            char tmp[128];
            snprintf(tmp, sizeof(tmp), "独立配置 · %s%s", st->prof_game,
                     st->prof_has_override ? " [已启用]" : " (跟随全局)");
            utf8_to_wide(tmp, wprof, 128);
            draw_text_rc(hdc, st->f_semibold, st->prof_has_override ? pal->accent : pal->text_primary,
                         wprof, 518, 408, 308, 18, DT_LEFT | DT_SINGLELINE, d);
        } else {
            draw_text_rc(hdc, st->f_semibold, pal->text_muted, L"分游戏独立配置 (请在上方选中一款监控游戏)",
                         518, 408, 308, 18, DT_LEFT | DT_SINGLELINE, d);
        }
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"卡顿阈值", 518, 437, 56, 18, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"小飞机档", 674, 437, 56, 18, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"高频时钟", 518, 472, 56, 18, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_small, pal->text_secondary, L"极限电源", 674, 472, 56, 18, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);

    } else if (st->active_tab == 2) {
        draw_text_rc(hdc, st->f_title, pal->text_primary, L"对局战报与对比", 198, 18, 240, 26, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_card(hdc, 198, 54, 284, 506, pal, d);
        draw_text_rc(hdc, st->f_semibold, pal->text_primary, L"历史对局记录", 212, 66, 256, 18, DT_LEFT | DT_SINGLELINE, d);
        draw_text_rc(hdc, st->f_small, pal->text_muted, L"双击打开网页图表 · 任选两局做 A/B 对比", 212, 85, 256, 15, DT_LEFT | DT_SINGLELINE, d);
        paint_reports_right_panel(hdc, st, d);

    } else if (st->active_tab == 3) {
        draw_text_rc(hdc, st->f_title, pal->text_primary, L"调度设置", 198, 18, 180, 26, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_header_badge(hdc, st, 618, d);

        if (st->active_set_tab == 0) {
            static const struct { int y; const WCHAR *t; const WCHAR *sub; } rows[] = {
                { 108, L"EcoQoS 省电节流",             L"将后台移入 Windows 能效模式，降低抢核干扰" },
                { 144, L"降低内存优先级",              L"内存压力升高时优先让出后台缓存页" },
                { 180, L"降低磁盘 I/O 优先级",         L"防止后台读写拖慢地图加载 (需管理员)" },
                { 216, L"异构 CPU 小核 / 副 CCD 绑定", L"自动将后台固定至 E-Core 或第二 CCD" },
                { 252, L"Alt-Tab 焦点感知恢复",        L"切到被压制软件时自动整组解除压制" }
            };
            size_t i;
            HPEN dp = CreatePen(PS_SOLID, 1, pal->divider);
            HGDIOBJ op;

            draw_card(hdc, 198, 96, 640, 244, pal, d);
            for (i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
                draw_text_rc(hdc, st->f_semibold, pal->text_primary, rows[i].t,
                             214, rows[i].y, 260, 18, DT_LEFT | DT_SINGLELINE, d);
                draw_text_rc(hdc, st->f_small, pal->text_muted, rows[i].sub,
                             214, rows[i].y + 18, 480, 15, DT_LEFT | DT_SINGLELINE, d);
            }
            op = SelectObject(hdc, dp);
            MoveToEx(hdc, sx(214, d), sx(290, d), NULL);
            LineTo(hdc, sx(822, d), sx(290, d));
            SelectObject(hdc, op);

            draw_text_rc(hdc, st->f_small, pal->text_secondary, L"CPU 优先级",  214, 302, 70, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_small, pal->text_secondary, L"内存优先级",  412, 302, 70, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_small, pal->text_secondary, L"磁盘优先级",  610, 302, 70, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);

            draw_card(hdc, 198, 352, 640, 208, pal, d);
            draw_text_rc(hdc, st->f_regular, pal->text_primary, L"游戏时切换高性能电源方案",  214, 370, 236, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_regular, pal->text_primary, L"仅插电时切换 (电池保护)",   530, 370, 236, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_regular, pal->text_primary, L"极限插电优化 (禁休眠/ASPM)", 214, 406, 236, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_regular, pal->text_primary, L"0.5ms 高精度系统时钟",      530, 406, 236, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);

            op = SelectObject(hdc, dp);
            MoveToEx(hdc, sx(214, d), sx(442, d), NULL);
            LineTo(hdc, sx(822, d), sx(442, d));
            SelectObject(hdc, op);
            DeleteObject(dp);

            draw_text_rc(hdc, st->f_small, pal->text_secondary, L"小飞机游戏档", 214, 460, 86, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_small, pal->text_secondary, L"退出恢复档",   416, 460, 74, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_small, pal->text_muted,
                         L"MSI Afterburner 档位联动默认关闭，启用后仅在游戏启停时通过官方命令行切换档位，绝不修改超频曲线。",
                         214, 530, 608, 18, DT_LEFT | DT_SINGLELINE, d);
        } else {
            static const struct { int y; const WCHAR *t; const WCHAR *sub; } rows2[] = {
                { 106, L"NVIDIA 显卡只读监测 (NVML)",  L"采样温度、核心频率、功耗与限频原因" },
                { 144, L"DXGI 帧时间与 1% Low 采样",   L"零注入内核级帧间隔统计 (需管理员)" },
                { 182, L"自动检测未控抢核后台",        L"定位卡顿瞬间高占用的未控进程" },
                { 220, L"对局结束保存 JSON 数据战报",  L"用于战报列表查看与 A/B 对比" },
                { 258, L"生成离线 HTML 图表战报",      L"单文件 SVG 帧时间分布与时间轴曲线" },
                { 296, L"修改 gamepulse.ini 自动热重载", L"记事本保存配置后即时生效无需重启" }
            };
            size_t i;
            draw_card(hdc, 198, 96, 640, 294, pal, d);
            for (i = 0; i < sizeof(rows2) / sizeof(rows2[0]); i++) {
                draw_text_rc(hdc, st->f_semibold, pal->text_primary, rows2[i].t,
                             214, rows2[i].y, 260, 18, DT_LEFT | DT_SINGLELINE, d);
                draw_text_rc(hdc, st->f_small, pal->text_muted, rows2[i].sub,
                             214, rows2[i].y + 18, 480, 15, DT_LEFT | DT_SINGLELINE, d);
            }
            draw_text_rc(hdc, st->f_small, pal->text_secondary, L"卡顿尖峰判定阈值", 214, 350, 120, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);

            draw_card(hdc, 198, 404, 640, 156, pal, d);
            draw_text_rc(hdc, st->f_semibold, pal->text_primary, L"界面外观", 214, 418, 200, 20, DT_LEFT | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_small, pal->text_secondary, L"颜色主题", 214, 452, 120, 20, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
            draw_text_rc(hdc, st->f_small, pal->text_muted,
                         L"切换主题立即预览生效，点击“保存并应用”写入配置；深色模式同步适配 Windows 标题栏与滚动条。",
                         214, 492, 604, 36, DT_LEFT | DT_WORDBREAK, d);
        }

    } else if (st->active_tab == 4) {
        draw_text_rc(hdc, st->f_title, pal->text_primary, L"运行日志", 198, 18, 200, 26, DT_LEFT | DT_VCENTER | DT_SINGLELINE, d);
        draw_header_badge(hdc, st, 612, d);
        draw_card(hdc, 198, 54, 640, 506, pal, d);
    }

    BitBlt(hdc_out, 0, 0, cw, ch, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, old_bm);
    DeleteObject(hbm);
    DeleteDC(hdc);
}

static bool get_toggle_state(const ui_state_t *st, int id) {
    const gp_config_t *c = &st->working_bundle.base_cfg;
    switch (id) {
    case IDC_TOG_ECOQOS:     return c->enable_ecoqos;
    case IDC_TOG_MEMPRIO:    return c->enable_mem_priority;
    case IDC_TOG_IOPRIO:     return c->enable_io_priority;
    case IDC_TOG_CPUSETS:    return c->enable_cpu_sets;
    case IDC_TOG_FOCUS:      return c->enable_focus_aware;
    case IDC_TOG_POWER:      return c->switch_power_plan;
    case IDC_TOG_AC_ONLY:    return c->only_boost_power_on_ac;
    case IDC_TOG_EXTREME:    return c->extreme_power_tweaks;
    case IDC_TOG_TIMER:      return c->enable_high_res_timer;
    case IDC_TOG_NVML:       return c->enable_gpu_telemetry;
    case IDC_TOG_FRAMETIME:  return c->enable_frametime_etw;
    case IDC_TOG_HOGS:       return c->enable_hog_detector;
    case IDC_TOG_REPORTS:    return c->save_session_reports;
    case IDC_TOG_HTML:       return c->save_html_reports;
    case IDC_TOG_HOTRELOAD:  return c->hot_reload_config;
    default: return false;
    }
}

static bool is_toggle_id(int id) {
    return (id >= IDC_TOG_ECOQOS && id <= IDC_TOG_FOCUS) ||
           (id >= IDC_TOG_POWER && id <= IDC_TOG_TIMER) ||
           (id >= IDC_TOG_NVML && id <= IDC_TOG_HOTRELOAD);
}

static void draw_owner_button(const DRAWITEMSTRUCT *dis, ui_state_t *st) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int id = (int)dis->CtlID;
    int d = st->dpi;
    const ui_palette_t *pal = &st->pal;
    bool hovered  = (st->hover_id == id);
    bool pressed  = (dis->itemState & ODS_SELECTED) != 0;
    bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    bool focused  = ((dis->itemState & ODS_FOCUS) != 0) && ((dis->itemState & ODS_NOFOCUSRECT) == 0);
    WCHAR text[128] = L"";

    /* 0. Modern Pill Toggle Switches */
    if (is_toggle_id(id)) {
        gp_gfx_toggle_switch(hdc, &rc, get_toggle_state(st, id), hovered, disabled, focused,
                             pal->dark, pal->card_bg, pal->accent, d);
        return;
    }

    GetWindowTextW(dis->hwndItem, text, 128);

    /* 1. Left Sidebar Navigation Buttons */
    if (id >= IDC_NAV_OVERVIEW && id <= IDC_NAV_LOGS) {
        int my_tab = id - IDC_NAV_OVERVIEW;
        bool active = (st->active_tab == my_tab);
        COLORREF bg_col = active ? pal->accent_soft : (hovered ? pal->hover_soft : pal->sidebar_bg);
        COLORREF bd_col = focused ? pal->accent : bg_col;
        COLORREF tx_col = disabled ? pal->text_muted : (active ? pal->accent : pal->text_primary);
        RECT tr = rc;
        HGDIOBJ of;

        FillRect(hdc, &rc, st->br_sidebar);
        gp_gfx_round_rect(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                          sx(6, d), bg_col, 255u, bd_col, 255u, 1.0f);
        if (active) {
            gp_gfx_round_rect(hdc, rc.left + sx(4, d), rc.top + sx(8, d),
                              sx(3, d), (rc.bottom - rc.top) - sx(16, d),
                              sx(2, d), pal->accent, 255u, pal->accent, 0u, 0.0f);
        }
        of = SelectObject(hdc, active ? st->f_semibold : st->f_regular);
        tr.left += sx(18, d);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, tx_col);
        DrawTextW(hdc, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, of);
        return;
    }

    /* 2. Sidebar Bottom Utility Buttons */
    if (id == IDC_NAV_HIDE || id == IDC_NAV_EXIT) {
        COLORREF bg_col = pressed ? pal->btn_press_bg : (hovered ? pal->hover_soft : pal->sidebar_bg);
        COLORREF bd_col = focused ? pal->accent : (hovered ? pal->border : bg_col);
        COLORREF tx_col = (id == IDC_NAV_EXIT) ? pal->danger_text : pal->text_secondary;
        HGDIOBJ of;

        FillRect(hdc, &rc, st->br_sidebar);
        gp_gfx_round_rect(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                          sx(6, d), bg_col, 255u, bd_col, 255u, 1.0f);
        of = SelectObject(hdc, st->f_small);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, tx_col);
        DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, of);
        return;
    }

    /* 3. Primary Accent Action Buttons */
    if (id == IDC_BTN_SAVE_RULES || id == IDC_BTN_SAVE_CFG || id == IDC_BTN_REP_OPEN_HTML) {
        COLORREF bg_col = disabled ? pal->border
                        : (pressed ? pal->accent_pressed : (hovered ? pal->accent_hover : pal->accent));
        COLORREF bd_col = disabled ? pal->divider : (focused ? pal->text_primary : bg_col);
        COLORREF tx_col = disabled ? pal->text_muted
                        : (pal->dark ? RGB(10, 15, 24) : RGB(255, 255, 255));
        HGDIOBJ of;

        FillRect(hdc, &rc, st->br_canvas);
        gp_gfx_round_rect(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                          sx(6, d), bg_col, 255u, bd_col, 255u, 1.0f);
        of = SelectObject(hdc, st->f_semibold);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, tx_col);
        DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, of);
        return;
    }

    /* 4. Segmented Tabs (Rules & Settings Sub-tabs) */
    if (id == IDC_SEG_GAMES || id == IDC_SEG_THROTTLE || id == IDC_SEG_PROTECT ||
        id == IDC_SET_TAB_SCHED || id == IDC_SET_TAB_DIAG) {
        bool active = false;
        COLORREF bg_col, tx_col;
        HBRUSH b_bg;
        HGDIOBJ of;
        if (id == IDC_SEG_GAMES) active = (st->active_rule_cat == 0);
        else if (id == IDC_SEG_THROTTLE) active = (st->active_rule_cat == 1);
        else if (id == IDC_SEG_PROTECT) active = (st->active_rule_cat == 2);
        else if (id == IDC_SET_TAB_SCHED) active = (st->active_set_tab == 0);
        else if (id == IDC_SET_TAB_DIAG) active = (st->active_set_tab == 1);

        bg_col = active ? pal->accent_soft : (hovered ? pal->hover_soft :
                 ((id == IDC_SET_TAB_SCHED || id == IDC_SET_TAB_DIAG) ? pal->canvas_bg : pal->card_bg));
        tx_col = active ? pal->accent : pal->text_secondary;
        b_bg = CreateSolidBrush(bg_col);
        FillRect(hdc, &rc, b_bg);
        DeleteObject(b_bg);
        {
            RECT line = rc;
            HBRUSH b_ln = CreateSolidBrush(active ? pal->accent : pal->divider);
            line.top = rc.bottom - sx(active ? 2 : 1, d);
            FillRect(hdc, &line, b_ln);
            DeleteObject(b_ln);
        }
        of = SelectObject(hdc, active ? st->f_semibold : st->f_small);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, tx_col);
        DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, of);
        return;
    }

    /* 5. Unified Modern Secondary Buttons */
    {
        bool on_canvas = (id == IDC_BTN_RESET || id == IDC_BTN_REP_REFRESH || id == IDC_BTN_REP_COMPARE2 ||
                          id == IDC_BTN_LOG_COPY || id == IDC_BTN_LOG_CLEAR);
        HBRUSH parent_br = on_canvas ? st->br_canvas : st->br_card;
        COLORREF bg_col = disabled ? (pal->dark ? RGB(34, 36, 44) : RGB(248, 250, 252))
                        : (pressed ? pal->btn_press_bg : (hovered ? pal->btn_hover_bg : pal->card_bg));
        COLORREF bd_col = disabled ? pal->divider
                        : (focused ? pal->accent : (hovered ? pal->btn_hover_bd : pal->btn_border));
        COLORREF tx_col = disabled ? pal->text_muted : pal->text_primary;
        HGDIOBJ of;

        FillRect(hdc, &rc, parent_br);
        gp_gfx_round_rect(hdc, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                          sx(6, d), bg_col, 255u, bd_col, 255u, 1.0f);
        of = SelectObject(hdc, st->f_regular);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, tx_col);
        DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, of);
    }
}

static void draw_status_pill(HDC hdc, int right_x, int cy, const WCHAR *lbl,
                             COLORREF bg, COLORREF fg, HFONT font, int dpi) {
    int pw = sx(48, dpi);
    int ph = sx(17, dpi);
    int px = right_x - pw;
    int py = cy - ph / 2;
    RECT tr;
    HGDIOBJ of;
    gp_gfx_round_rect(hdc, px, py, pw, ph, sx(4, dpi), bg, 255u, bg, 0u, 0.0f);
    tr.left = px; tr.top = py; tr.right = px + pw; tr.bottom = py + ph;
    of = SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    DrawTextW(hdc, lbl, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, of);
}

static void draw_owner_listbox_item(const DRAWITEMSTRUCT *dis, ui_state_t *st) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int id = (int)dis->CtlID;
    int idx = (int)dis->itemID;
    int d = st->dpi;
    const ui_palette_t *pal = &st->pal;
    bool selected = ((dis->itemState & ODS_SELECTED) != 0) && (id != IDC_LST_LOGS);
    HBRUSH bg_br;

    if (idx < 0) return;
    bg_br = CreateSolidBrush(selected ? pal->sel_bg : pal->input_bg);
    FillRect(hdc, &rc, bg_br);
    DeleteObject(bg_br);

    if (id == IDC_LST_RUNNING || id == IDC_LST_RULE) {
        char exe[GP_MAX_NAME_LEN];
        WCHAR wexe[GP_MAX_NAME_LEN * 2];
        HICON ico = NULL;
        int ico_sz = sx(16, d);
        int cy = (rc.top + rc.bottom) / 2;
        RECT tr = rc;
        HGDIOBJ of;
        const WCHAR *badge = NULL;
        COLORREF b_bg = pal->accent_soft, b_fg = pal->accent;

        if (!lb_get_item_utf8(dis->hwndItem, idx, exe, sizeof(exe))) return;
        ico = get_cached_exe_icon(st, exe, find_running_path(st, exe));
        if (ico) {
            DrawIconEx(hdc, rc.left + sx(6, d), cy - ico_sz / 2, ico, ico_sz, ico_sz, 0, NULL, DI_NORMAL);
        } else {
            gp_gfx_round_rect(hdc, rc.left + sx(7, d), cy - sx(6, d), sx(12, d), sx(12, d),
                              sx(3, d), pal->border, 255u, pal->border, 0u, 0.0f);
        }

        if (id == IDC_LST_RUNNING) {
            if (st->live.boost_active && gp_str_ieq(st->live.active_game, exe)) {
                badge = L"游戏中"; b_bg = pal->green_soft; b_fg = pal->green_text;
            } else if (arr_contains_ieq(st->live.throttled_names, st->live.throttled_name_count, exe)) {
                badge = L"压制中"; b_bg = pal->amber_soft; b_fg = pal->amber_text;
            } else if (arr_contains_ieq(st->working_bundle.base_cfg.games, st->working_bundle.base_cfg.game_count, exe)) {
                badge = L"游戏"; b_bg = pal->accent_soft; b_fg = pal->accent;
            } else if (arr_contains_ieq(st->working_bundle.base_cfg.throttle_apps, st->working_bundle.base_cfg.throttle_count, exe)) {
                badge = L"压制"; b_bg = pal->amber_soft; b_fg = pal->amber_text;
            } else if (arr_contains_ieq(st->working_bundle.base_cfg.user_protect, st->working_bundle.base_cfg.user_protect_count, exe)) {
                badge = L"白名单"; b_bg = pal->hover_soft; b_fg = pal->text_secondary;
            }
        } else if (st->active_rule_cat == 0 && gp_config_find_profile(&st->working_bundle, exe) != NULL) {
            badge = L"独立档"; b_bg = pal->accent_soft; b_fg = pal->accent;
        }

        if (badge) {
            draw_status_pill(hdc, rc.right - sx(6, d), cy, badge, b_bg, b_fg, st->f_small, d);
            tr.right -= sx(58, d);
        } else {
            tr.right -= sx(6, d);
        }
        tr.left += sx(28, d);
        utf8_to_wide(exe, wexe, (int)(sizeof(wexe) / sizeof(wexe[0])));
        of = SelectObject(hdc, selected ? st->f_semibold : st->f_regular);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, pal->text_primary);
        DrawTextW(hdc, wexe, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, of);
        return;
    }

    if (id == IDC_LST_REPORTS && (size_t)idx < st->report_count) {
        const ui_report_item_t *it = &st->reports[idx];
        WCHAR w1[128], w2[128];
        char sub[128];
        RECT r1 = rc, r2 = rc, rd = rc;
        HGDIOBJ of;

        r1.left += sx(8, d); r1.top += sx(4, d); r1.bottom = r1.top + sx(18, d); r1.right -= sx(88, d);
        rd.left = rc.right - sx(86, d); rd.top = r1.top; rd.bottom = r1.bottom; rd.right -= sx(6, d);
        r2.left += sx(8, d); r2.top = r1.bottom; r2.bottom = rc.bottom - sx(3, d); r2.right -= sx(8, d);

        utf8_to_wide(it->sum.game, w1, 128);
        of = SelectObject(hdc, st->f_semibold);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, pal->text_primary);
        DrawTextW(hdc, w1, -1, &r1, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(hdc, st->f_small);
        if (idx == st->rep_idx_a) {
            SetTextColor(hdc, pal->accent);
            DrawTextW(hdc, L"[基线 A]", -1, &rd, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        } else if (idx == st->rep_idx_b) {
            SetTextColor(hdc, pal->green_text);
            DrawTextW(hdc, L"[目标 B]", -1, &rd, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        } else {
            utf8_to_wide(it->file.date_str, w2, 128);
            SetTextColor(hdc, pal->text_muted);
            DrawTextW(hdc, w2, -1, &rd, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }

        if (it->sum.total_frames > 0ULL) {
            snprintf(sub, sizeof(sub), "%.0f FPS · 1%% Low %.0f · %u°C",
                     it->sum.avg_fps, it->sum.low_1_fps, it->sum.max_temp_c);
        } else if (it->sum.gpu_samples > 0u) {
            if (it->sum.avg_core_mhz > 0u) {
                snprintf(sub, sizeof(sub), "%u MHz · 峰温 %u°C · %llu秒",
                         it->sum.avg_core_mhz, it->sum.max_temp_c, (unsigned long long)it->sum.duration_sec);
            } else {
                snprintf(sub, sizeof(sub), "峰温 %u°C · 时长 %llu秒",
                         it->sum.max_temp_c, (unsigned long long)it->sum.duration_sec);
            }
        } else {
            snprintf(sub, sizeof(sub), "时长 %llu 秒 · 最低内存 %u MB",
                     (unsigned long long)it->sum.duration_sec, it->sum.ram_min_free_mb);
        }
        utf8_to_wide(sub, w2, 128);
        SetTextColor(hdc, pal->text_secondary);
        DrawTextW(hdc, w2, -1, &r2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, of);
        return;
    }

    if (id == IDC_LST_LOGS && (size_t)idx < st->log_count) {
        const gp_log_entry_t *le = &st->logs[idx];
        WCHAR wt[24], wm[GP_LOG_MSG_LEN * 2];
        COLORREF dot = (le->level == GP_LOG_BOOST) ? pal->green
                     : ((le->level == GP_LOG_WARN) ? pal->amber : pal->accent);
        int cy = (rc.top + rc.bottom) / 2;
        RECT rt = rc, rm = rc;
        HGDIOBJ of;

        gp_gfx_circle(hdc, rc.left + sx(10, d), cy, sx(3, d), dot, 255u);
        rt.left += sx(20, d); rt.right = rt.left + sx(56, d);
        rm.left = rt.right + sx(6, d); rm.right -= sx(8, d);

        utf8_to_wide(le->time_str, wt, 24);
        utf8_to_wide(le->text, wm, (int)(sizeof(wm) / sizeof(wm[0])));
        SetBkMode(hdc, TRANSPARENT);

        of = SelectObject(hdc, st->f_small);
        SetTextColor(hdc, pal->text_muted);
        DrawTextW(hdc, wt, -1, &rt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        SelectObject(hdc, st->f_regular);
        SetTextColor(hdc, (le->level == GP_LOG_WARN) ? pal->amber_text : pal->text_primary);
        DrawTextW(hdc, wm, -1, &rm, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, of);
    }
}

static LRESULT CALLBACK main_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ui_state_t *st = (ui_state_t *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT *mis = (MEASUREITEMSTRUCT *)lp;
        int d = st ? st->dpi : get_system_dpi();
        if (mis && mis->CtlType == ODT_LISTBOX) {
            if (mis->CtlID == IDC_LST_REPORTS) mis->itemHeight = (UINT)sx(42, d);
            else if (mis->CtlID == IDC_LST_LOGS) mis->itemHeight = (UINT)sx(24, d);
            else mis->itemHeight = (UINT)sx(26, d);
            return TRUE;
        }
        break;
    }

    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
        ui_create_wrap_t *wrap = (ui_create_wrap_t *)cs->lpCreateParams;
        HWND cmb, edt, lb;
        size_t i;

        st = wrap->st;
        wrap->adopted = true;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        gp_gfx_init();

        /* ---- Left Sidebar Navigation (5 pages + utilities) ---- */
        make_ctrl(hwnd, st, L"BUTTON", L"概览",     BS_OWNERDRAW | WS_TABSTOP, 0, 12, 112, 152, 36, IDC_NAV_OVERVIEW);
        make_ctrl(hwnd, st, L"BUTTON", L"进程规则", BS_OWNERDRAW | WS_TABSTOP, 0, 12, 152, 152, 36, IDC_NAV_RULES);
        make_ctrl(hwnd, st, L"BUTTON", L"对局战报", BS_OWNERDRAW | WS_TABSTOP, 0, 12, 192, 152, 36, IDC_NAV_REPORTS);
        make_ctrl(hwnd, st, L"BUTTON", L"调度设置", BS_OWNERDRAW | WS_TABSTOP, 0, 12, 232, 152, 36, IDC_NAV_SETTINGS);
        make_ctrl(hwnd, st, L"BUTTON", L"运行日志", BS_OWNERDRAW | WS_TABSTOP, 0, 12, 272, 152, 36, IDC_NAV_LOGS);

        {
            HWND h_hide = make_ctrl(hwnd, st, L"BUTTON", L"最小化到托盘", BS_OWNERDRAW | WS_TABSTOP,
                                    0, 14, 500, 148, 28, IDC_NAV_HIDE);
            if (st->standalone && h_hide) ShowWindow(h_hide, SW_HIDE);
        }
        make_ctrl(hwnd, st, L"BUTTON", st->standalone ? L"关闭窗口" : L"退出并恢复",
                  BS_OWNERDRAW | WS_TABSTOP, 0, 14, 534, 148, 28, IDC_NAV_EXIT);

        /* ---- Page 0: Overview Action Controls ---- */
        make_ctrl(hwnd, st, L"BUTTON", L"暂停监控",        BS_OWNERDRAW | WS_TABSTOP, 0, 720, 80,  102, 30, IDC_BTN_PAUSE);
        make_ctrl(hwnd, st, L"BUTTON", L"最新战报 (HTML)", BS_OWNERDRAW | WS_TABSTOP, 0, 214, 464, 143, 30, IDC_BTN_OPEN_HTML);
        make_ctrl(hwnd, st, L"BUTTON", L"战报目录",        BS_OWNERDRAW | WS_TABSTOP, 0, 369, 464, 143, 30, IDC_BTN_OPEN_REPORTS);
        make_ctrl(hwnd, st, L"BUTTON", L"编辑配置 (INI)",  BS_OWNERDRAW | WS_TABSTOP, 0, 524, 464, 143, 30, IDC_BTN_OPEN_INI);
        make_ctrl(hwnd, st, L"BUTTON", L"开启开机自启",    BS_OWNERDRAW | WS_TABSTOP, 0, 679, 464, 143, 30, IDC_BTN_AUTOSTART);

        /* ---- Page 1: Process Rules + Steam Scan + Per-Game Profile ---- */
        make_ctrl(hwnd, st, L"BUTTON", L"保存并应用", BS_OWNERDRAW | WS_TABSTOP, 0, 730, 16, 108, 28, IDC_BTN_SAVE_RULES);

        edt = make_ctrl(hwnd, st, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                        0, 212, 106, 266, 24, IDC_EDT_SEARCH);
        if (edt) SendMessageW(edt, EM_SETCUEBANNER, TRUE, (LPARAM)L"筛选运行中的进程...");

        lb = make_ctrl(hwnd, st, L"LISTBOX", L"",
                       WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                       0, 212, 138, 266, 368, IDC_LST_RUNNING);
        if (lb) SendMessageW(lb, LB_SETITEMHEIGHT, 0, (LPARAM)sx(26, st->dpi));

        make_ctrl(hwnd, st, L"BUTTON", L"刷新",       BS_OWNERDRAW | WS_TABSTOP, 0, 212, 516, 78, 28, IDC_BTN_REFRESH_PROC);
        make_ctrl(hwnd, st, L"BUTTON", L"浏览 .exe",  BS_OWNERDRAW | WS_TABSTOP, 0, 298, 516, 86, 28, IDC_BTN_BROWSE_EXE);
        make_ctrl(hwnd, st, L"BUTTON", L"扫描 Steam", BS_OWNERDRAW | WS_TABSTOP, 0, 392, 516, 86, 28, IDC_BTN_SCAN_STEAM);

        make_ctrl(hwnd, st, L"BUTTON", L"监控游戏", BS_OWNERDRAW | WS_TABSTOP, 0, 518, 64, 100, 28, IDC_SEG_GAMES);
        make_ctrl(hwnd, st, L"BUTTON", L"后台压制", BS_OWNERDRAW | WS_TABSTOP, 0, 622, 64, 100, 28, IDC_SEG_THROTTLE);
        make_ctrl(hwnd, st, L"BUTTON", L"白名单",   BS_OWNERDRAW | WS_TABSTOP, 0, 726, 64, 100, 28, IDC_SEG_PROTECT);

        lb = make_ctrl(hwnd, st, L"LISTBOX", L"",
                       WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                       0, 518, 100, 308, 198, IDC_LST_RULE);
        if (lb) {
            SendMessageW(lb, LB_SETITEMHEIGHT, 0, (LPARAM)sx(26, st->dpi));
            SetWindowSubclass(lb, rule_list_subproc, (UINT_PTR)IDC_LST_RULE, 0);
        }

        edt = make_ctrl(hwnd, st, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                        0, 518, 306, 308, 24, IDC_EDT_MANUAL);
        if (edt) {
            SendMessageW(edt, EM_SETCUEBANNER, TRUE, (LPARAM)L"输入进程名 (如 cs2.exe)，回车添加");
            SetWindowSubclass(edt, manual_edit_subproc, (UINT_PTR)IDC_EDT_MANUAL, 0);
        }
        make_ctrl(hwnd, st, L"BUTTON", L"添加到当前列表", BS_OWNERDRAW | WS_TABSTOP, 0, 518, 340, 178, 28, IDC_BTN_ADD_RULE);
        make_ctrl(hwnd, st, L"BUTTON", L"移除选中",       BS_OWNERDRAW | WS_TABSTOP, 0, 706, 340, 120, 28, IDC_BTN_DEL_RULE);

        /* Per-Game Profile Controls */
        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                        0, 576, 433, 86, 130, IDC_CMB_PROF_STUT);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"跟随全局");
        for (i = 0; i < sizeof(k_stutter_opts) / sizeof(k_stutter_opts[0]); i++) {
            WCHAR wopt[24];
            _snwprintf(wopt, 24, L"%lu ms", (unsigned long)k_stutter_opts[i]);
            wopt[23] = L'\0';
            SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)wopt);
        }

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                        0, 732, 433, 94, 130, IDC_CMB_PROF_AB);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"跟随全局");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"关闭");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"1 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"2 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"3 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"4 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"5 档");

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                        0, 576, 468, 86, 110, IDC_CMB_PROF_TIMER);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"跟随全局");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"开启");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"关闭");

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                        0, 732, 468, 94, 110, IDC_CMB_PROF_EXT);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"跟随全局");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"开启");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"关闭");
        make_ctrl(hwnd, st, L"BUTTON", L"应用到选中游戏", BS_OWNERDRAW | WS_TABSTOP, 0, 518, 514, 152, 28, IDC_BTN_PROF_APPLY);
        make_ctrl(hwnd, st, L"BUTTON", L"恢复跟随全局",   BS_OWNERDRAW | WS_TABSTOP, 0, 680, 514, 146, 28, IDC_BTN_PROF_CLEAR);

        /* ---- Page 2: In-App Session Reports & A/B Compare ---- */
        make_ctrl(hwnd, st, L"BUTTON", L"刷新",           BS_OWNERDRAW | WS_TABSTOP, 0, 492, 16, 76,  28, IDC_BTN_REP_REFRESH);
        make_ctrl(hwnd, st, L"BUTTON", L"对比最近两局",   BS_OWNERDRAW | WS_TABSTOP, 0, 576, 16, 118, 28, IDC_BTN_REP_COMPARE2);
        make_ctrl(hwnd, st, L"BUTTON", L"打开 HTML 图表", BS_OWNERDRAW | WS_TABSTOP, 0, 702, 16, 136, 28, IDC_BTN_REP_OPEN_HTML);

        lb = make_ctrl(hwnd, st, L"LISTBOX", L"",
                       WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | WS_TABSTOP,
                       0, 212, 108, 256, 398, IDC_LST_REPORTS);
        if (lb) SendMessageW(lb, LB_SETITEMHEIGHT, 0, (LPARAM)sx(42, st->dpi));

        make_ctrl(hwnd, st, L"BUTTON", L"设为基线 (A)", BS_OWNERDRAW | WS_TABSTOP, 0, 212, 516, 124, 28, IDC_BTN_REP_SET_A);
        make_ctrl(hwnd, st, L"BUTTON", L"设为对比 (B)", BS_OWNERDRAW | WS_TABSTOP, 0, 344, 516, 124, 28, IDC_BTN_REP_SET_B);
        make_ctrl(hwnd, st, L"BUTTON", L"退出对比视图", BS_OWNERDRAW | WS_TABSTOP, 0, 510, 516, 146, 28, IDC_BTN_REP_CLEAR_AB);
        make_ctrl(hwnd, st, L"BUTTON", L"打开战报目录", BS_OWNERDRAW | WS_TABSTOP, 0, 666, 516, 158, 28, IDC_BTN_REP_FOLDER);

        /* ---- Page 3: Modern Toggle Settings (2 Sub-Tabs) ---- */
        make_ctrl(hwnd, st, L"BUTTON", L"恢复默认",   BS_OWNERDRAW | WS_TABSTOP, 0, 624, 16, 96,  28, IDC_BTN_RESET);
        make_ctrl(hwnd, st, L"BUTTON", L"保存并应用", BS_OWNERDRAW | WS_TABSTOP, 0, 730, 16, 108, 28, IDC_BTN_SAVE_CFG);
        make_ctrl(hwnd, st, L"BUTTON", L"调度与电源", BS_OWNERDRAW | WS_TABSTOP, 0, 198, 54, 140, 30, IDC_SET_TAB_SCHED);
        make_ctrl(hwnd, st, L"BUTTON", L"监测与外观", BS_OWNERDRAW | WS_TABSTOP, 0, 342, 54, 140, 30, IDC_SET_TAB_DIAG);

        /* Sub-tab 0 */
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 114, 44, 24, IDC_TOG_ECOQOS);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 150, 44, 24, IDC_TOG_MEMPRIO);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 186, 44, 24, IDC_TOG_IOPRIO);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 222, 44, 24, IDC_TOG_CPUSETS);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 258, 44, 24, IDC_TOG_FOCUS);

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 288, 298, 108, 110, IDC_CMB_CPUPRIO);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"保持默认");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"低于正常");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"空闲");

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 486, 298, 108, 110, IDC_CMB_MEMPRIO);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"极低");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"较低");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"低于正常");

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 684, 298, 108, 90, IDC_CMB_IOPRIO);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"极低");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"较低");

        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 456, 368, 44, 24, IDC_TOG_POWER);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 368, 44, 24, IDC_TOG_AC_ONLY);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 456, 404, 44, 24, IDC_TOG_EXTREME);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 404, 44, 24, IDC_TOG_TIMER);

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 304, 456, 94, 130, IDC_CMB_AB_GAME);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"关闭");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"1 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"2 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"3 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"4 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"5 档");

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 494, 456, 94, 130, IDC_CMB_AB_IDLE);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"关闭");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"1 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"2 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"3 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"4 档");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"5 档");

        make_ctrl(hwnd, st, L"BUTTON", L"选择小飞机路径...", BS_OWNERDRAW | WS_TABSTOP, 0, 696, 455, 126, 26, IDC_BTN_BROWSE_AB);
        make_ctrl(hwnd, st, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 0, 214, 496, 608, 24, IDC_EDT_AB_PATH);

        /* Sub-tab 1 */
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 112, 44, 24, IDC_TOG_NVML);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 150, 44, 24, IDC_TOG_FRAMETIME);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 188, 44, 24, IDC_TOG_HOGS);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 226, 44, 24, IDC_TOG_REPORTS);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 264, 44, 24, IDC_TOG_HTML);
        make_ctrl(hwnd, st, L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 0, 778, 302, 44, 24, IDC_TOG_HOTRELOAD);

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 340, 346, 110, 120, IDC_CMB_STUTTER);
        for (i = 0; i < sizeof(k_stutter_opts) / sizeof(k_stutter_opts[0]); i++) {
            WCHAR wopt[24];
            _snwprintf(wopt, 24, L"%lu ms", (unsigned long)k_stutter_opts[i]);
            wopt[23] = L'\0';
            SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)wopt);
        }

        cmb = make_ctrl(hwnd, st, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, 340, 448, 160, 100, IDC_CMB_THEME);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"跟随系统");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"浅色主题");
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"深色主题");

        /* ---- Page 4: Live Action Logs ---- */
        make_ctrl(hwnd, st, L"BUTTON", L"复制日志", BS_OWNERDRAW | WS_TABSTOP, 0, 620, 16, 106, 28, IDC_BTN_LOG_COPY);
        make_ctrl(hwnd, st, L"BUTTON", L"清空日志", BS_OWNERDRAW | WS_TABSTOP, 0, 734, 16, 104, 28, IDC_BTN_LOG_CLEAR);

        lb = make_ctrl(hwnd, st, L"LISTBOX", L"",
                       WS_BORDER | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | LBS_NOSEL,
                       0, 212, 68, 612, 478, IDC_LST_LOGS);
        if (lb) SendMessageW(lb, LB_SETITEMHEIGHT, 0, (LPARAM)sx(24, st->dpi));

        if (st->standalone) {
            EnableWindow(GetDlgItem(hwnd, IDC_NAV_OVERVIEW), FALSE);
            EnableWindow(GetDlgItem(hwnd, IDC_NAV_LOGS),     FALSE);
        }

        apply_dwm_and_uxtheme(hwnd, &st->pal);
        st->cached_autostart_mode = gp_win32_autostart_mode();
        load_settings_into_ui(hwnd, st);
        refresh_rule_listbox(hwnd, st);
        switch_tab(hwnd, st, st->active_tab);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint_window_canvas(hwnd, st, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC hdc = (HDC)wp;
        if (st) {
            SetBkColor(hdc, st->pal.input_bg);
            SetTextColor(hdc, st->pal.text_primary);
            return (LRESULT)st->br_input;
        }
        break;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC hdc = (HDC)wp;
        if (st) {
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, st->pal.text_primary);
            return (LRESULT)st->br_card;
        }
        break;
    }

    case WM_DRAWITEM:
        if (st && lp) {
            const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lp;
            if (dis->CtlType == ODT_BUTTON) {
                draw_owner_button(dis, st);
                return TRUE;
            }
            if (dis->CtlType == ODT_LISTBOX) {
                draw_owner_listbox_item(dis, st);
                return TRUE;
            }
        }
        break;

    case WM_SIZE:
        if (st) {
            sync_refresh_timer(hwnd, st);
            if (wp != SIZE_MINIMIZED && IsWindowVisible(hwnd)) {
                if (st->active_tab == 0) refresh_live_state(hwnd, st, false, false);
                else if (st->active_tab == 4) refresh_logs_list(hwnd, st, false);
            }
        }
        return 0;

    case WM_SETTINGCHANGE:
        if (st && st->working_bundle.base_cfg.ui_theme == GP_THEME_AUTO &&
            lp != 0 && _wcsicmp((const WCHAR *)lp, L"ImmersiveColorSet") == 0) {
            apply_theme_live(hwnd, st, GP_THEME_AUTO);
        }
        return 0;

    case WM_TIMER:
        if (wp == IDT_REFRESH && st && IsWindowVisible(hwnd) && !IsIconic(hwnd)) {
            if (st->active_tab == 0) refresh_live_state(hwnd, st, true, false);
            else if (st->active_tab == 4) refresh_logs_list(hwnd, st, false);
        } else if (wp == IDT_TOAST && st) {
            KillTimer(hwnd, IDT_TOAST);
            st->toast_active = false;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_COMMAND:
        if (!st) break;
        {
            int cid = LOWORD(wp);
            int code = HIWORD(wp);

            /* Toggle switches */
            if (is_toggle_id(cid) && code == BN_CLICKED) {
                gp_config_t *c = &st->working_bundle.base_cfg;
                switch (cid) {
                case IDC_TOG_ECOQOS:     c->enable_ecoqos          = !c->enable_ecoqos; break;
                case IDC_TOG_MEMPRIO:    c->enable_mem_priority    = !c->enable_mem_priority; break;
                case IDC_TOG_IOPRIO:     c->enable_io_priority     = !c->enable_io_priority; break;
                case IDC_TOG_CPUSETS:    c->enable_cpu_sets        = !c->enable_cpu_sets; break;
                case IDC_TOG_FOCUS:      c->enable_focus_aware     = !c->enable_focus_aware; break;
                case IDC_TOG_POWER:      c->switch_power_plan      = !c->switch_power_plan; break;
                case IDC_TOG_AC_ONLY:    c->only_boost_power_on_ac = !c->only_boost_power_on_ac; break;
                case IDC_TOG_EXTREME:    c->extreme_power_tweaks   = !c->extreme_power_tweaks; break;
                case IDC_TOG_TIMER:      c->enable_high_res_timer  = !c->enable_high_res_timer; break;
                case IDC_TOG_NVML:       c->enable_gpu_telemetry   = !c->enable_gpu_telemetry; break;
                case IDC_TOG_FRAMETIME:  c->enable_frametime_etw   = !c->enable_frametime_etw; break;
                case IDC_TOG_HOGS:       c->enable_hog_detector    = !c->enable_hog_detector; break;
                case IDC_TOG_REPORTS:    c->save_session_reports   = !c->save_session_reports; break;
                case IDC_TOG_HTML:       c->save_html_reports      = !c->save_html_reports; break;
                case IDC_TOG_HOTRELOAD:  c->hot_reload_config      = !c->hot_reload_config; break;
                default: break;
                }
                InvalidateRect(GetDlgItem(hwnd, cid), NULL, FALSE);
                mark_dirty(hwnd, st);
                return 0;
            }

            switch (cid) {
            case IDC_NAV_OVERVIEW: if (!st->standalone) switch_tab(hwnd, st, 0); break;
            case IDC_NAV_RULES:    switch_tab(hwnd, st, 1); break;
            case IDC_NAV_REPORTS:  switch_tab(hwnd, st, 2); break;
            case IDC_NAV_SETTINGS: switch_tab(hwnd, st, 3); break;
            case IDC_NAV_LOGS:     if (!st->standalone) switch_tab(hwnd, st, 4); break;

            case IDC_BTN_PAUSE:
                if (st->cbs.on_toggle_pause) st->cbs.on_toggle_pause(st->cbs.user);
                refresh_live_state(hwnd, st, false, false);
                break;
            case IDC_BTN_AUTOSTART: {
                int mode = gp_win32_autostart_mode();
                if (mode != 0) {
                    if (gp_win32_uninstall_autostart()) {
                        ui_show_msgbox(hwnd, st, L"已关闭开机自启。", MB_ICONINFORMATION | MB_OK);
                    } else {
                        ui_show_msgbox(hwnd, st, L"关闭开机自启失败（如由管理员创建，请右键以管理员运行后重试）。", MB_ICONWARNING | MB_OK);
                    }
                } else {
                    bool admin = gp_win32_is_admin();
                    if (gp_win32_install_autostart(admin)) {
                        int nm = gp_win32_autostart_mode();
                        ui_show_msgbox(hwnd, st, (nm == 1)
                                        ? L"已开启开机自启（计划任务模式，登录后静默启动到托盘）。"
                                        : L"已开启开机自启（登录自启模式）。如需免 UAC 自动启用 ETW，请以管理员身份运行一次重新开启。", MB_ICONINFORMATION | MB_OK);
                    } else {
                        ui_show_msgbox(hwnd, st, L"开启开机自启失败，请检查系统权限或安全软件拦截。", MB_ICONERROR | MB_OK);
                    }
                }
                if (ui_alive_after_modal(hwnd)) {
                    st->cached_autostart_mode = gp_win32_autostart_mode();
                    refresh_live_state(hwnd, st, false, false);
                }
                break;
            }
            case IDC_BTN_OPEN_HTML:
                if (st->cbs.on_open_latest_html) st->cbs.on_open_latest_html(st->cbs.user);
                break;
            case IDC_BTN_OPEN_REPORTS:
            case IDC_BTN_REP_FOLDER:
                if (st->cbs.on_open_reports) st->cbs.on_open_reports(st->cbs.user);
                break;
            case IDC_BTN_OPEN_INI:
                if (st->cbs.on_open_config) st->cbs.on_open_config(st->cbs.user);
                break;

            /* Page 1: Process Rules */
            case IDC_EDT_SEARCH:
                if (code == EN_CHANGE) filter_running_listbox(hwnd, st);
                break;
            case IDC_BTN_REFRESH_PROC:
                refresh_running_processes(hwnd, st);
                break;
            case IDC_BTN_BROWSE_EXE:
                (void)browse_exe_into_edit(hwnd, st, IDC_EDT_MANUAL, true, L"选择游戏或后台程序");
                break;
            case IDC_BTN_SCAN_STEAM:
                handle_scan_steam_games(hwnd, st);
                break;
            case IDC_LST_RUNNING:
                if (code == LBN_SELCHANGE) {
                    SetDlgItemTextW(hwnd, IDC_EDT_MANUAL, L"");
                } else if (code == LBN_DBLCLK) {
                    SetDlgItemTextW(hwnd, IDC_EDT_MANUAL, L"");
                    add_to_active_rule(hwnd, st);
                }
                break;
            case IDC_LST_RULE:
                if (code == LBN_SELCHANGE) sync_profile_editor_for_selection(hwnd, st);
                break;
            case IDC_SEG_GAMES:
                st->active_rule_cat = 0;
                refresh_rule_listbox(hwnd, st);
                break;
            case IDC_SEG_THROTTLE:
                st->active_rule_cat = 1;
                refresh_rule_listbox(hwnd, st);
                break;
            case IDC_SEG_PROTECT:
                st->active_rule_cat = 2;
                refresh_rule_listbox(hwnd, st);
                break;
            case IDC_BTN_ADD_RULE:
                add_to_active_rule(hwnd, st);
                break;
            case IDC_BTN_DEL_RULE:
                remove_from_active_rule(hwnd, st);
                break;
            case IDC_BTN_PROF_APPLY:
                handle_apply_game_profile(hwnd, st);
                break;
            case IDC_BTN_PROF_CLEAR:
                handle_clear_game_profile(hwnd, st);
                break;

            /* Page 2: Reports & A/B Compare */
            case IDC_BTN_REP_REFRESH:
                refresh_reports_list(hwnd, st);
                break;
            case IDC_LST_REPORTS:
                if (code == LBN_SELCHANGE) {
                    LRESULT sel = SendDlgItemMessageW(hwnd, IDC_LST_REPORTS, LB_GETCURSEL, 0, 0);
                    st->rep_sel = (sel != LB_ERR && sel >= 0) ? (int)sel : -1;
                    sync_report_buttons(hwnd, st);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (code == LBN_DBLCLK) {
                    LRESULT sel = SendDlgItemMessageW(hwnd, IDC_LST_REPORTS, LB_GETCURSEL, 0, 0);
                    if (sel != LB_ERR && sel >= 0 && (size_t)sel < st->report_count) {
                        if (st->reports[sel].file.has_html) {
                            gp_win32_open_path(st->reports[sel].file.html_path);
                        } else {
                            gp_win32_open_reports_folder();
                        }
                    }
                }
                break;
            case IDC_BTN_REP_SET_A:
                if (st->rep_sel >= 0 && (size_t)st->rep_sel < st->report_count) {
                    st->rep_idx_a = st->rep_sel;
                    if (st->rep_idx_b == st->rep_idx_a) st->rep_idx_b = -1;
                    sync_report_buttons(hwnd, st);
                    InvalidateRect(GetDlgItem(hwnd, IDC_LST_REPORTS), NULL, FALSE);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                break;
            case IDC_BTN_REP_SET_B:
                if (st->rep_sel >= 0 && (size_t)st->rep_sel < st->report_count) {
                    st->rep_idx_b = st->rep_sel;
                    if (st->rep_idx_a == st->rep_idx_b) st->rep_idx_a = -1;
                    sync_report_buttons(hwnd, st);
                    InvalidateRect(GetDlgItem(hwnd, IDC_LST_REPORTS), NULL, FALSE);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                break;
            case IDC_BTN_REP_COMPARE2:
                if (st->report_count >= 2u) {
                    st->rep_idx_a = 1; /* Older of the 2 latest = Baseline */
                    st->rep_idx_b = 0; /* Newest = Target */
                    sync_report_buttons(hwnd, st);
                    InvalidateRect(GetDlgItem(hwnd, IDC_LST_REPORTS), NULL, FALSE);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    ui_show_msgbox(hwnd, st, L"至少需要 2 份历史对局战报才能进行 A/B 对比。", MB_ICONINFORMATION | MB_OK);
                }
                break;
            case IDC_BTN_REP_CLEAR_AB:
                st->rep_idx_a = -1;
                st->rep_idx_b = -1;
                    sync_report_buttons(hwnd, st);
                InvalidateRect(GetDlgItem(hwnd, IDC_LST_REPORTS), NULL, FALSE);
                InvalidateRect(hwnd, NULL, FALSE);
                break;
            case IDC_BTN_REP_OPEN_HTML:
                if (st->rep_sel >= 0 && (size_t)st->rep_sel < st->report_count &&
                    st->reports[st->rep_sel].file.has_html) {
                    gp_win32_open_path(st->reports[st->rep_sel].file.html_path);
                } else if (st->cbs.on_open_latest_html) {
                    st->cbs.on_open_latest_html(st->cbs.user);
                }
                break;

            /* Page 3: Settings */
            case IDC_SET_TAB_SCHED:
                st->active_set_tab = 0;
                sync_settings_subtab_visibility(hwnd, st);
                InvalidateRect(hwnd, NULL, FALSE);
                break;
            case IDC_SET_TAB_DIAG:
                st->active_set_tab = 1;
                sync_settings_subtab_visibility(hwnd, st);
                InvalidateRect(hwnd, NULL, FALSE);
                break;
            case IDC_BTN_BROWSE_AB:
                if (browse_exe_into_edit(hwnd, st, IDC_EDT_AB_PATH, false, L"选择 MSIAfterburner.exe") && ui_alive_after_modal(hwnd)) {
                    mark_dirty(hwnd, st);
                }
                break;
            case IDC_EDT_AB_PATH:
                if (code == EN_CHANGE) mark_dirty(hwnd, st);
                break;
            case IDC_CMB_PROF_STUT:
            case IDC_CMB_PROF_AB:
            case IDC_CMB_PROF_TIMER:
            case IDC_CMB_PROF_EXT:
                if (code == CBN_SELCHANGE && !st->suppress_dirty && st->prof_game[0] != '\0') {
                    st->prof_dirty = true;
                    mark_dirty(hwnd, st);
                }
                break;
            case IDC_CMB_CPUPRIO:
            case IDC_CMB_MEMPRIO:
            case IDC_CMB_IOPRIO:
            case IDC_CMB_AB_GAME:
            case IDC_CMB_AB_IDLE:
            case IDC_CMB_STUTTER:
                if (code == CBN_SELCHANGE) mark_dirty(hwnd, st);
                break;
            case IDC_CMB_THEME:
                if (code == CBN_SELCHANGE) {
                    LRESULT tsel = SendDlgItemMessageW(hwnd, IDC_CMB_THEME, CB_GETCURSEL, 0, 0);
                    uint32_t thm = (tsel >= 0 && tsel <= 2) ? (uint32_t)tsel : GP_THEME_AUTO;
                    st->working_bundle.base_cfg.ui_theme = thm;
                    apply_theme_live(hwnd, st, thm);
                    mark_dirty(hwnd, st);
                }
                break;
            case IDC_BTN_RESET: {
                gp_config_t def;
                gp_config_t *cur = &st->working_bundle.base_cfg;
                gp_config_init_defaults(&def);
                /* Preserve user custom lists & theme when resetting scheduler toggles */
                def.game_count = cur->game_count;
                memcpy(def.games, cur->games, sizeof(def.games));
                def.throttle_count = cur->throttle_count;
                memcpy(def.throttle_apps, cur->throttle_apps, sizeof(def.throttle_apps));
                def.user_protect_count = cur->user_protect_count;
                memcpy(def.user_protect, cur->user_protect, sizeof(def.user_protect));
                def.ui_theme = cur->ui_theme;
                *cur = def;
                load_settings_into_ui(hwnd, st);
                mark_dirty(hwnd, st);
                break;
            }
            case IDC_BTN_SAVE_RULES:
            case IDC_BTN_SAVE_CFG:
                handle_save_config(hwnd, st);
                break;

            /* Page 4: Logs */
            case IDC_BTN_LOG_COPY:
                handle_copy_all_logs(hwnd, st);
                break;
            case IDC_BTN_LOG_CLEAR:
                if (st->cbs.clear_logs) st->cbs.clear_logs(st->cbs.user);
                refresh_logs_list(hwnd, st, true);
                show_inline_toast(hwnd, st, L"日志已清空");
                break;

            case IDC_NAV_HIDE:
            case IDCANCEL:
                if (st->standalone) {
                    DestroyWindow(hwnd);
                } else {
                    ShowWindow(hwnd, SW_HIDE);
                    sync_refresh_timer(hwnd, st);
                }
                break;
            case IDC_NAV_EXIT:
                if (st->standalone) {
                    DestroyWindow(hwnd);
                } else {
                    if (st->cbs.on_exit) st->cbs.on_exit(st->cbs.user);
                    DestroyWindow(hwnd);
                }
                break;
            default:
                break;
            }
        }
        return 0;

    case WM_CLOSE:
        if (st && !st->standalone) {
            ShowWindow(hwnd, SW_HIDE);
            sync_refresh_timer(hwnd, st);
        } else {
            DestroyWindow(hwnd);
        }
        return 0;

    case WM_DESTROY:
        if (st) {
            if (st->timer_running) {
                KillTimer(hwnd, IDT_REFRESH);
                st->timer_running = false;
            }
            if (st->toast_active) {
                KillTimer(hwnd, IDT_TOAST);
                st->toast_active = false;
            }
            g_main_hwnd = NULL;
            if (st->standalone) PostQuitMessage(0);
        }
        return 0;

    case WM_NCDESTROY:
        if (st) {
            destroy_ui_resources(st);
            gp_gfx_shutdown();
            free(st->running);
            free(st->reports);
            free(st->logs);
            free(st);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        }
        return DefWindowProcW(hwnd, msg, wp, lp);

    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static bool ensure_main_class(void) {
    WNDCLASSEXW wc;
    if (!g_commctrl_ready) {
        INITCOMMONCONTROLSEX icc;
        icc.dwSize = (DWORD)sizeof(icc);
        icc.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
        InitCommonControlsEx(&icc);
        g_commctrl_ready = true;
    }
    if (g_class_registered) return true;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = (UINT)sizeof(wc);
    wc.lpfnWndProc   = main_wnd_proc;
    wc.hInstance     = GetModuleHandleW(NULL);
    wc.hIcon         = (HICON)gp_win32_load_app_icon(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    wc.hIconSm       = (HICON)gp_win32_load_app_icon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
    wc.hCursor       = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"GamePulseMainWnd";
    if (!RegisterClassExW(&wc)) return false;
    g_class_registered = true;
    return true;
}

static HWND create_main_window(const gp_ui_callbacks_t *cbs, bool standalone, int initial_tab) {
    ui_state_t *st;
    RECT rc;
    int pos_x, pos_y, w, h;

    if (!cbs || !ensure_main_class()) return NULL;

    st = (ui_state_t *)calloc(1, sizeof(ui_state_t));
    if (!st) return NULL;
    st->running = (running_list_t *)calloc(1, sizeof(running_list_t));
    st->reports = (ui_report_item_t *)calloc(GP_MAX_REPORTS_UI, sizeof(ui_report_item_t));
    st->logs    = (gp_log_entry_t *)calloc(GP_LOG_MAX_ENTRIES, sizeof(gp_log_entry_t));
    if (!st->running || !st->reports || !st->logs) {
        free(st->running); free(st->reports); free(st->logs); free(st);
        return NULL;
    }

    st->cbs = *cbs;
    st->standalone = standalone;
    st->active_tab = (initial_tab >= 0 && initial_tab <= 4) ? initial_tab : (standalone ? 3 : 0);
    st->active_rule_cat = 0;
    st->active_set_tab = 0;
    st->rep_sel = -1;
    st->rep_idx_a = -1;
    st->rep_idx_b = -1;
    st->dpi = get_system_dpi();

    gp_config_bundle_init(&st->base_bundle);
    if (cbs->get_bundle) cbs->get_bundle(&st->base_bundle, cbs->user);
    st->working_bundle = st->base_bundle;
    create_ui_resources(st);

    rc.left = 0; rc.top = 0;
    rc.right = sx(UI_WIN_W, st->dpi);
    rc.bottom = sx(UI_WIN_H, st->dpi);
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, WS_EX_CONTROLPARENT);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    pos_x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    pos_y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    {
        ui_create_wrap_t wrap;
        wrap.st = st;
        wrap.adopted = false;
        g_main_hwnd = CreateWindowExW(
            WS_EX_CONTROLPARENT, L"GamePulseMainWnd", L"GamePulse",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
            pos_x, pos_y, w, h, NULL, NULL, GetModuleHandleW(NULL), &wrap);
        if (!g_main_hwnd) {
            if (!wrap.adopted) {
                destroy_ui_resources(st);
                free(st->running); free(st->reports); free(st->logs); free(st);
            }
            return NULL;
        }
    }

    ShowWindow(g_main_hwnd, SW_SHOWNORMAL);
    UpdateWindow(g_main_hwnd);
    SetForegroundWindow(g_main_hwnd);
    sync_refresh_timer(g_main_hwnd, st);
    return g_main_hwnd;
}

void gp_ui_show_main(const gp_ui_callbacks_t *cbs, int initial_tab) {
    if (g_main_hwnd && IsWindow(g_main_hwnd)) {
        ui_state_t *st = (ui_state_t *)GetWindowLongPtrW(g_main_hwnd, GWLP_USERDATA);
        if (st && st->modal_depth > 0) {
            HWND popup = GetLastActivePopup(g_main_hwnd);
            if (IsIconic(g_main_hwnd)) ShowWindow(g_main_hwnd, SW_RESTORE);
            SetForegroundWindow((popup && IsWindow(popup)) ? popup : g_main_hwnd);
            return;
        }
        if (st && !st->dirty && st->cbs.get_bundle) {
            st->cbs.get_bundle(&st->base_bundle, st->cbs.user);
            st->working_bundle = st->base_bundle;
            load_settings_into_ui(g_main_hwnd, st);
            refresh_rule_listbox(g_main_hwnd, st);
            apply_theme_live(g_main_hwnd, st, st->working_bundle.base_cfg.ui_theme);
        }
        ShowWindow(g_main_hwnd, IsIconic(g_main_hwnd) ? SW_RESTORE : SW_SHOWNORMAL);
        SetForegroundWindow(g_main_hwnd);
        if (st) {
            if (initial_tab >= 0 && initial_tab <= 4) {
                switch_tab(g_main_hwnd, st, initial_tab);
            } else {
                if (st->active_tab == 0) refresh_live_state(g_main_hwnd, st, true, true);
                if (st->active_tab == 1) refresh_running_processes(g_main_hwnd, st);
                if (st->active_tab == 2) refresh_reports_list(g_main_hwnd, st);
                if (st->active_tab == 4) refresh_logs_list(g_main_hwnd, st, true);
                sync_refresh_timer(g_main_hwnd, st);
            }
        }
        return;
    }
    create_main_window(cbs, false, (initial_tab >= 0 && initial_tab <= 4) ? initial_tab : 0);
}

void gp_ui_close_main(void) {
    if (g_main_hwnd && IsWindow(g_main_hwnd)) {
        ui_state_t *st = (ui_state_t *)GetWindowLongPtrW(g_main_hwnd, GWLP_USERDATA);
        if (st && st->modal_depth > 0) {
            HWND popup = GetLastActivePopup(g_main_hwnd);
            st->close_pending = true;
            if (popup && popup != g_main_hwnd && IsWindow(popup)) {
                PostMessageW(popup, WM_CLOSE, 0, 0);
            }
            return;
        }
        DestroyWindow(g_main_hwnd);
    }
}

bool gp_ui_is_dialog_message(MSG *msg) {
    if (g_main_hwnd && IsWindow(g_main_hwnd) && IsWindowVisible(g_main_hwnd) && msg) {
        return IsDialogMessageW(g_main_hwnd, msg) != FALSE;
    }
    return false;
}

int gp_ui_run_standalone(const gp_ui_callbacks_t *cbs, int initial_tab) {
    MSG msg;
    HWND hwnd = create_main_window(cbs, true, (initial_tab >= 1 && initial_tab <= 3) ? initial_tab : 3);
    if (!hwnd) return 1;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return 0;
}
