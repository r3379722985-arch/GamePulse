#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include "win32_tray.h"
#include "win32_sys.h"

#include <stdio.h>
#include <string.h>

#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")
#endif

#define GP_WM_TRAY       (WM_APP + 101)
#define GP_WM_UPDATE_TIP (WM_APP + 102)
#define GP_WM_SHOW_MAIN  (WM_APP + 103)
#define GP_TRAY_UID      1u

#define IDM_STATUS       1001
#define IDM_OPEN_MAIN    1008
#define IDM_MANAGE_APPS  1009
#define IDM_REPORTS_TAB  1010
#define IDM_SETTINGS     1006
#define IDM_LOG_TAB      1011
#define IDM_PAUSE        1002
#define IDM_OPEN_CFG     1003
#define IDM_OPEN_REPORTS 1004
#define IDM_OPEN_HTML    1007
#define IDM_EXIT         1005

static CRITICAL_SECTION g_tray_lock;
static bool   g_lock_ready  = false;
static HANDLE g_tray_thread = NULL;
static HANDLE g_tray_ready  = NULL;
static HWND   g_tray_hwnd   = NULL;
static UINT   g_wm_taskbar_created = 0;
static gp_tray_callbacks_t g_cbs;
static NOTIFYICONDATAW g_nid;
static WCHAR g_pending_tip[128] = L"GamePulse - 待机中";
static int   g_pending_state    = GP_TRAY_STATE_IDLE;

static HICON icon_for_state(int state) {
    uint32_t res_id = 101u;
    if (state == GP_TRAY_STATE_BOOST) res_id = 102u;
    else if (state == GP_TRAY_STATE_PAUSED) res_id = 103u;
    return (HICON)gp_win32_load_app_icon_id(res_id, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
}

static void copy_pending_state(WCHAR *dst, size_t cap, int *out_state) {
    EnterCriticalSection(&g_tray_lock);
    wcsncpy(dst, g_pending_tip, cap - 1);
    dst[cap - 1] = L'\0';
    if (out_state) *out_state = g_pending_state;
    LeaveCriticalSection(&g_tray_lock);
}

static void add_tray_icon(HWND hwnd) {
    int st = GP_TRAY_STATE_IDLE;
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = (DWORD)sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = GP_TRAY_UID;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = GP_WM_TRAY;
    copy_pending_state(g_nid.szTip, 128, &st);
    g_nid.hIcon = icon_for_state(st);
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void show_context_menu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    char status_utf8[128] = "GamePulse";
    WCHAR status_w[128] = L"GamePulse";
    bool paused = false;
    POINT pt;

    if (!menu) return;
    if (g_cbs.get_status_text) {
        g_cbs.get_status_text(status_utf8, (int)sizeof(status_utf8), &paused, g_cbs.user);
        MultiByteToWideChar(CP_UTF8, 0, status_utf8, -1, status_w, 128);
    }

    AppendMenuW(menu, MF_STRING | MF_GRAYED, IDM_STATUS, status_w);
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, IDM_OPEN_MAIN,    L"打开主界面");
    AppendMenuW(menu, MF_STRING, IDM_MANAGE_APPS,  L"进程规则...");
    AppendMenuW(menu, MF_STRING, IDM_REPORTS_TAB,  L"对局战报与对比...");
    AppendMenuW(menu, MF_STRING, IDM_SETTINGS,     L"调度设置...");
    AppendMenuW(menu, MF_STRING, IDM_LOG_TAB,      L"运行日志...");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, IDM_PAUSE, paused ? L"恢复监控" : L"暂停监控");
    AppendMenuW(menu, MF_STRING, IDM_OPEN_HTML,    L"打开最新图表战报 (HTML)");
    AppendMenuW(menu, MF_STRING, IDM_OPEN_REPORTS, L"打开战报文件夹");
    AppendMenuW(menu, MF_STRING, IDM_OPEN_CFG,     L"编辑配置文件 (INI)");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, IDM_EXIT,         L"退出 GamePulse");
    SetMenuDefaultItem(menu, IDM_OPEN_MAIN, FALSE);

    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

static LRESULT CALLBACK tray_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_wm_taskbar_created && g_wm_taskbar_created != 0) {
        add_tray_icon(hwnd);
        return 0;
    }

    switch (msg) {
    case GP_WM_TRAY:
        if (lp == WM_LBUTTONDBLCLK) {
            gp_ui_show_main(&g_cbs.ui_cbs, 0);
        } else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
            show_context_menu(hwnd);
        }
        return 0;

    case GP_WM_UPDATE_TIP: {
        int st = GP_TRAY_STATE_IDLE;
        copy_pending_state(g_nid.szTip, 128, &st);
        g_nid.hIcon = icon_for_state(st);
        g_nid.uFlags = NIF_TIP | NIF_ICON;
        Shell_NotifyIconW(NIM_MODIFY, &g_nid);
        return 0;
    }

    case GP_WM_SHOW_MAIN:
        gp_ui_show_main(&g_cbs.ui_cbs, 0);
        return 0;

    case WM_ENDSESSION:
        if (wp != 0 && g_cbs.on_exit) {
            g_cbs.on_exit(g_cbs.user);
            gp_win32_wait_cleanup_done(3000);
        }
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDM_OPEN_MAIN:   gp_ui_show_main(&g_cbs.ui_cbs, 0); break;
        case IDM_MANAGE_APPS: gp_ui_show_main(&g_cbs.ui_cbs, 1); break;
        case IDM_REPORTS_TAB: gp_ui_show_main(&g_cbs.ui_cbs, 2); break;
        case IDM_SETTINGS:    gp_ui_show_main(&g_cbs.ui_cbs, 3); break;
        case IDM_LOG_TAB:     gp_ui_show_main(&g_cbs.ui_cbs, 4); break;
        case IDM_PAUSE:
            if (g_cbs.on_toggle_pause) g_cbs.on_toggle_pause(g_cbs.user);
            break;
        case IDM_OPEN_CFG:
            if (g_cbs.on_open_config) g_cbs.on_open_config(g_cbs.user);
            break;
        case IDM_OPEN_HTML:
            if (g_cbs.on_open_latest_html) g_cbs.on_open_latest_html(g_cbs.user);
            break;
        case IDM_OPEN_REPORTS:
            if (g_cbs.on_open_reports) g_cbs.on_open_reports(g_cbs.user);
            break;
        case IDM_EXIT:
            if (g_cbs.on_exit) g_cbs.on_exit(g_cbs.user);
            DestroyWindow(hwnd);
            break;
        default:
            break;
        }
        return 0;

    case WM_DESTROY:
        gp_ui_close_main();
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        EnterCriticalSection(&g_tray_lock);
        g_tray_hwnd = NULL;
        LeaveCriticalSection(&g_tray_lock);
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

static void allow_uipi_wake_message(HWND hwnd) {
    typedef BOOL (WINAPI *pfn_ChangeWindowMessageFilterEx)(HWND, UINT, DWORD, PVOID);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    FARPROC sym;
    if (!hwnd || !u32) return;
    sym = GetProcAddress(u32, "ChangeWindowMessageFilterEx");
    if (sym) {
        pfn_ChangeWindowMessageFilterEx fn = NULL;
        memcpy(&fn, &sym, sizeof(fn));
        /* MSGFLT_ALLOW = 1: lets standard-user double-click wake an elevated Admin tray instance */
        (void)fn(hwnd, GP_WM_SHOW_MAIN, 1u, NULL);
    }
}

static DWORD WINAPI tray_thread_proc(LPVOID param) {
    WNDCLASSW wc;
    MSG msg;
    HWND hwnd;
    (void)param;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = tray_wnd_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"GamePulseTrayClass";
    RegisterClassW(&wc);

    g_wm_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    hwnd = CreateWindowExW(0, wc.lpszClassName, L"GamePulse", 0,
                           0, 0, 0, 0, NULL, NULL, wc.hInstance, NULL);
    EnterCriticalSection(&g_tray_lock);
    g_tray_hwnd = hwnd;
    LeaveCriticalSection(&g_tray_lock);

    if (hwnd) {
        allow_uipi_wake_message(hwnd);
        add_tray_icon(hwnd);
        if (g_cbs.start_visible) {
            gp_ui_show_main(&g_cbs.ui_cbs, 0);
        }
    }
    if (g_tray_ready) SetEvent(g_tray_ready);
    if (!hwnd) return 1;

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!gp_ui_is_dialog_message(&msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return 0;
}

bool gp_tray_start(const gp_tray_callbacks_t *cbs) {
    HWND hwnd;
    if (!cbs || g_tray_thread) return false;
    g_cbs = *cbs;
    if (!g_lock_ready) {
        InitializeCriticalSection(&g_tray_lock);
        g_lock_ready = true;
    }
    g_tray_ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_tray_thread = CreateThread(NULL, 0, tray_thread_proc, NULL, 0, NULL);
    if (!g_tray_thread) {
        if (g_tray_ready) { CloseHandle(g_tray_ready); g_tray_ready = NULL; }
        return false;
    }
    if (g_tray_ready) {
        WaitForSingleObject(g_tray_ready, 3000);
        CloseHandle(g_tray_ready);
        g_tray_ready = NULL;
    }
    EnterCriticalSection(&g_tray_lock);
    hwnd = g_tray_hwnd;
    LeaveCriticalSection(&g_tray_lock);
    return hwnd != NULL;
}

void gp_tray_update_status(const char *utf8_tip, int tray_state) {
    HWND hwnd;
    if (!utf8_tip || !g_lock_ready) return;
    EnterCriticalSection(&g_tray_lock);
    MultiByteToWideChar(CP_UTF8, 0, utf8_tip, -1, g_pending_tip, 128);
    g_pending_tip[127] = L'\0';
    g_pending_state = tray_state;
    hwnd = g_tray_hwnd;
    LeaveCriticalSection(&g_tray_lock);
    if (hwnd) PostMessageW(hwnd, GP_WM_UPDATE_TIP, 0, 0);
}

void gp_tray_stop(void) {
    HWND hwnd = NULL;
    bool joined = true;
    if (g_lock_ready) {
        EnterCriticalSection(&g_tray_lock);
        hwnd = g_tray_hwnd;
        LeaveCriticalSection(&g_tray_lock);
    }
    if (hwnd) {
        PostMessageW(hwnd, WM_CANCELMODE, 0, 0);
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    if (g_tray_thread) {
        joined = (WaitForSingleObject(g_tray_thread, 3000) == WAIT_OBJECT_0);
        CloseHandle(g_tray_thread);
        g_tray_thread = NULL;
    }
    if (g_lock_ready && joined) {
        DeleteCriticalSection(&g_tray_lock);
        g_lock_ready = false;
    }
}

bool gp_tray_activate_existing(void) {
    HWND existing = FindWindowW(L"GamePulseTrayClass", L"GamePulse");
    if (!existing) return false;
    PostMessageW(existing, GP_WM_SHOW_MAIN, 0, 0);
    return true;
}
