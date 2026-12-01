#define _CRT_SECURE_NO_WARNINGS
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN

#include "win32_sys.h"

#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <powrprof.h>
#include <tlhelp32.h>
#include <shellapi.h>

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "powrprof.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#endif

#ifndef PROCESS_POWER_THROTTLING_CURRENT_VERSION
#define PROCESS_POWER_THROTTLING_CURRENT_VERSION 1
#define PROCESS_POWER_THROTTLING_EXECUTION_SPEED 0x1
#define GP_PROC_INFO_POWER_THROTTLING ((PROCESS_INFORMATION_CLASS)4)
typedef struct _GP_PROCESS_POWER_THROTTLING_STATE {
    ULONG Version;
    ULONG ControlMask;
    ULONG StateMask;
} GP_PROCESS_POWER_THROTTLING_STATE;
#else
#define GP_PROC_INFO_POWER_THROTTLING ProcessPowerThrottling
typedef PROCESS_POWER_THROTTLING_STATE GP_PROCESS_POWER_THROTTLING_STATE;
#endif


#ifndef MEMORY_PRIORITY_NORMAL
#define GP_PROC_INFO_MEM_PRIORITY ((PROCESS_INFORMATION_CLASS)0)
typedef struct _GP_MEMORY_PRIORITY_INFO {
    ULONG MemoryPriority;
} GP_MEMORY_PRIORITY_INFO;
#else
#define GP_PROC_INFO_MEM_PRIORITY ProcessMemoryPriority
typedef MEMORY_PRIORITY_INFORMATION GP_MEMORY_PRIORITY_INFO;
#endif

#define GP_ETW_SESSION_NAME L"GamePulse_ETW_Session"
#define GP_WINEVENT_KEYWORD_PROCESS 0x10ULL

static const GUID k_guid_kernel_process = {
    0x22fb2cd6u, 0x0e7bu, 0x422bu, { 0xa0, 0xc7, 0x2f, 0xad, 0x1f, 0xd0, 0xe7, 0x16 }
};

/* Microsoft-Windows-DXGI: {ca11c036-0102-4a2d-a6ad-f03cfed5d3c9} */
static const GUID k_guid_dxgi = {
    0xca11c036u, 0x0102u, 0x4a2du, { 0xa6, 0xad, 0xf0, 0x3c, 0xfe, 0xd5, 0xd3, 0xc9 }
};

/* Win32 SYSTEM_CPU_SET_INFORMATION binary ABI (zero SDK header version risk) */
typedef struct {
    DWORD Size;
    DWORD Type;
    DWORD Id;
    WORD  Group;
    BYTE  LogicalProcessorIndex;
    BYTE  CoreIndex;
    BYTE  LastLevelCacheIndex;
    BYTE  NumaNodeIndex;
    BYTE  EfficiencyClass;
    BYTE  AllFlags;
    DWORD ReservedOrSched;
    DWORD64 AllocationTag;
} gp_win_cpu_set_info_t;

_Static_assert(sizeof(gp_win_cpu_set_info_t) == 32, "SYSTEM_CPU_SET_INFORMATION ABI size mismatch");
_Static_assert(offsetof(gp_win_cpu_set_info_t, LastLevelCacheIndex) == 16, "LLC offset mismatch");
_Static_assert(offsetof(gp_win_cpu_set_info_t, EfficiencyClass) == 18, "EfficiencyClass offset mismatch");

typedef BOOL (WINAPI *pfn_GetSystemCpuSetInformation)(void *, ULONG, PULONG, HANDLE, ULONG);
typedef BOOL (WINAPI *pfn_SetProcessDefaultCpuSets)(HANDLE, const ULONG *, ULONG);

static pfn_GetSystemCpuSetInformation g_fn_get_cpu_sets = NULL;
static pfn_SetProcessDefaultCpuSets   g_fn_set_cpu_sets = NULL;
static bool g_cpu_set_api_loaded = false;

static void load_cpu_set_api(void) {
    HMODULE k32;
    FARPROC sym;
    if (g_cpu_set_api_loaded) return;
    g_cpu_set_api_loaded = true;
    k32 = GetModuleHandleW(L"kernel32.dll");
    if (!k32) return;
    sym = GetProcAddress(k32, "GetSystemCpuSetInformation");
    if (sym) memcpy(&g_fn_get_cpu_sets, &sym, sizeof(g_fn_get_cpu_sets));
    sym = GetProcAddress(k32, "SetProcessDefaultCpuSets");
    if (sym) memcpy(&g_fn_set_cpu_sets, &sym, sizeof(g_fn_set_cpu_sets));
}

static const GUID k_guid_balanced = {
    0x381b4222u, 0xf694u, 0x41f0u, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e }
};
static const GUID k_guid_high_perf = {
    0x8c5e7fdau, 0xe8bfu, 0x4a96u, { 0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c }
};
static const GUID k_guid_ultimate = {
    0xe9a42b02u, 0xd5dfu, 0x448du, { 0xaa, 0x00, 0x03, 0xf1, 0x47, 0x49, 0xeb, 0x61 }
};
static const GUID k_sub_processor = {
    0x54533251u, 0x82beu, 0x4824u, { 0x96, 0xc1, 0x47, 0xb6, 0x0b, 0x74, 0x0d, 0x00 }
};
static const GUID k_set_core_park_min = {
    0x0cc5b647u, 0xc1dfu, 0x4637u, { 0x89, 0x1a, 0xde, 0xc3, 0x5c, 0x31, 0x85, 0x83 }
};
static const GUID k_set_proc_min = {
    0x893dee8eu, 0x2befu, 0x41e0u, { 0x89, 0xc6, 0xb5, 0x5d, 0x09, 0x29, 0x96, 0x4c }
};
static const GUID k_set_proc_max = {
    0xbc5038f7u, 0x23e0u, 0x4960u, { 0x96, 0xda, 0x33, 0xab, 0xaf, 0x59, 0x35, 0xec }
};
static const GUID k_sub_pcie = {
    0x501a4d13u, 0x42afu, 0x4429u, { 0x9f, 0xd1, 0xa8, 0x21, 0x8c, 0x26, 0x8e, 0x20 }
};
static const GUID k_set_pcie_aspm = {
    0xee12f906u, 0xd277u, 0x404bu, { 0xb6, 0xda, 0xe5, 0xfa, 0x1a, 0x57, 0x6d, 0xf5 }
};
static const GUID k_sub_usb = {
    0x2a737441u, 0x1930u, 0x4402u, { 0x8d, 0x77, 0xb2, 0xbe, 0xbb, 0xa3, 0x08, 0xa3 }
};
static const GUID k_set_usb_suspend = {
    0x48e6b7a6u, 0x50f5u, 0x4782u, { 0xa5, 0xd4, 0x53, 0xbb, 0x8f, 0x07, 0xe2, 0x26 }
};

typedef struct {
    EVENT_TRACE_PROPERTIES props;
    WCHAR name[64];
} gp_etw_props_t;

static HANDLE g_mutex = NULL;
static HANDLE g_stop_event = NULL;
static HANDLE g_cleanup_done_event = NULL;
static volatile LONG g_stop_requested = 0;
static CRITICAL_SECTION g_etw_lock;
static bool g_etw_lock_ready = false;
static volatile LONG g_etw_active = 0;
static TRACEHANDLE g_etw_session = 0;
static volatile LONG g_dxgi_wanted = 0;
static uint64_t g_qpc_freq = 0;

static void guid_to_str(const GUID *g, char *out, size_t cap) {
    if (!g || !out || cap < 37) return;
    snprintf(out, cap,
             "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
             (unsigned long)g->Data1,
             (unsigned int)g->Data2,
             (unsigned int)g->Data3,
             (unsigned int)g->Data4[0], (unsigned int)g->Data4[1],
             (unsigned int)g->Data4[2], (unsigned int)g->Data4[3],
             (unsigned int)g->Data4[4], (unsigned int)g->Data4[5],
             (unsigned int)g->Data4[6], (unsigned int)g->Data4[7]);
}

static bool str_to_guid(const char *s, GUID *out) {
    unsigned long d1 = 0;
    unsigned int d2 = 0, d3 = 0;
    unsigned int b[8] = {0};
    int n;
    size_t i;

    if (!gp_is_valid_guid_str(s) || !out) return false;
    n = sscanf(s, "%8lx-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x",
               &d1, &d2, &d3,
               &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &b[6], &b[7]);
    if (n != 11) return false;

    out->Data1 = (ULONG)d1;
    out->Data2 = (USHORT)d2;
    out->Data3 = (USHORT)d3;
    for (i = 0; i < 8; i++) out->Data4[i] = (BYTE)b[i];
    return true;
}

static void wide_to_utf8(const WCHAR *w, char *out, size_t cap) {
    int n;
    int req;
    char *tmp;
    size_t len;
    if (!out || cap == 0) return;
    if (!w || w[0] == L'\0') {
        out[0] = '\0';
        return;
    }
    n = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)cap, NULL, NULL);
    if (n > 0) return;

    /* Buffer too small: allocate exact size and truncate at a valid UTF-8 codepoint boundary */
    req = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (req <= 0) {
        out[0] = '\0';
        return;
    }
    tmp = (char *)malloc((size_t)req);
    if (!tmp) {
        out[0] = '\0';
        return;
    }
    n = WideCharToMultiByte(CP_UTF8, 0, w, -1, tmp, req, NULL, NULL);
    if (n <= 0) {
        free(tmp);
        out[0] = '\0';
        return;
    }
    len = cap - 1;
    if (len >= (size_t)n) len = (size_t)n - 1;
    while (len > 0 && (((unsigned char)tmp[len] & 0xC0u) == 0x80u)) {
        len--;
    }
    memcpy(out, tmp, len);
    out[len] = '\0';
    free(tmp);
}

void gp_win32_init_console(void) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    if (!g_etw_lock_ready) {
        InitializeCriticalSection(&g_etw_lock);
        g_etw_lock_ready = true;
    }
    if (!g_stop_event) {
        g_stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    }
    if (!g_cleanup_done_event) {
        g_cleanup_done_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    }
}

bool gp_win32_is_admin(void) {
    BOOL is_admin = FALSE;
    SID_IDENTIFIER_AUTHORITY nt_auth = SECURITY_NT_AUTHORITY;
    PSID admin_group = NULL;

    if (AllocateAndInitializeSid(&nt_auth, 2,
                                 SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS,
                                 0, 0, 0, 0, 0, 0, &admin_group)) {
        CheckTokenMembership(NULL, admin_group, &is_admin);
        FreeSid(admin_group);
    }
    return is_admin != FALSE;
}

uint32_t gp_win32_self_pid(void) {
    return (uint32_t)GetCurrentProcessId();
}

uint64_t gp_win32_now_ms(void) {
    return (uint64_t)GetTickCount64();
}


uint64_t gp_win32_system_time_100ns(void) {
    FILETIME ft;
    ULARGE_INTEGER ui;
    GetSystemTimeAsFileTime(&ft);
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    return (uint64_t)ui.QuadPart;
}

uint32_t gp_win32_logical_cpu_count(void) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return (si.dwNumberOfProcessors > 0) ? (uint32_t)si.dwNumberOfProcessors : 1u;
}

bool gp_win32_detect_cpu_topology(gp_cpu_topology_t *out_topo) {
    ULONG req_len = 0;
    BYTE *buf = NULL;
    gp_cpu_set_entry_t entries[GP_MAX_CPU_SETS];
    size_t count = 0;
    ULONG offset = 0;

    if (!out_topo) return false;
    load_cpu_set_api();
    if (!g_fn_get_cpu_sets) {
        gp_topology_analyze(NULL, 0, out_topo);
        return false;
    }

    g_fn_get_cpu_sets(NULL, 0, &req_len, GetCurrentProcess(), 0);
    if (req_len == 0 || req_len > 262144u) {
        gp_topology_analyze(NULL, 0, out_topo);
        return false;
    }

    buf = (BYTE *)calloc(1, req_len);
    if (!buf) {
        gp_topology_analyze(NULL, 0, out_topo);
        return false;
    }

    if (!g_fn_get_cpu_sets(buf, req_len, &req_len, GetCurrentProcess(), 0)) {
        free(buf);
        gp_topology_analyze(NULL, 0, out_topo);
        return false;
    }

    while (offset + 24u <= req_len && count < GP_MAX_CPU_SETS) {
        gp_win_cpu_set_info_t info;
        DWORD rec_sz = 0;
        memcpy(&rec_sz, buf + offset, sizeof(rec_sz));
        if (rec_sz < 24u || offset + rec_sz > req_len) break;
        memset(&info, 0, sizeof(info));
        memcpy(&info, buf + offset, ((size_t)rec_sz < sizeof(info)) ? (size_t)rec_sz : sizeof(info));
        if (info.Type == 0u) {
            entries[count].id               = (uint32_t)info.Id;
            entries[count].efficiency_class = (uint8_t)info.EfficiencyClass;
            entries[count].llc_index        = (uint8_t)info.LastLevelCacheIndex;
            entries[count].core_index       = (uint8_t)info.CoreIndex;
            count++;
        }
        offset += rec_sz;
    }

    free(buf);
    gp_topology_analyze(entries, count, out_topo);
    return count > 0;
}

bool gp_win32_scan_cpu_times(gp_proc_cpu_cb cb, void *user) {
    HANDLE snap;
    PROCESSENTRY32W pe;

    if (!cb) return false;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;

    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            uint32_t pid = (uint32_t)pe.th32ProcessID;
            HANDLE h;
            if (pid <= 4u) continue;
            h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
            if (h) {
                FILETIME ct, et, kt, ut;
                if (GetProcessTimes(h, &ct, &et, &kt, &ut)) {
                    ULARGE_INTEGER k, u;
                    char name[GP_MAX_NAME_LEN];
                    k.LowPart = kt.dwLowDateTime; k.HighPart = kt.dwHighDateTime;
                    u.LowPart = ut.dwLowDateTime; u.HighPart = ut.dwHighDateTime;
                    wide_to_utf8(pe.szExeFile, name, sizeof(name));
                    cb(pid, name, (uint64_t)(k.QuadPart + u.QuadPart), user);
                }
                CloseHandle(h);
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return true;
}

uint32_t gp_win32_get_free_ram_mb(uint32_t *out_total_mb) {
    MEMORYSTATUSEX ms;
    memset(&ms, 0, sizeof(ms));
    ms.dwLength = sizeof(ms);
    if (!GlobalMemoryStatusEx(&ms)) {
        if (out_total_mb) *out_total_mb = 0;
        return 0;
    }
    if (out_total_mb) *out_total_mb = (uint32_t)(ms.ullTotalPhys / (1024ULL * 1024ULL));
    return (uint32_t)(ms.ullAvailPhys / (1024ULL * 1024ULL));
}

bool gp_win32_acquire_single_instance(void) {
    g_mutex = CreateMutexW(NULL, FALSE, L"Local\\GamePulse_SingleInstance");
    if (!g_mutex) return false;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(g_mutex);
        g_mutex = NULL;
        return false;
    }
    return true;
}

void gp_win32_release_single_instance(void) {
    if (g_mutex) {
        CloseHandle(g_mutex);
        g_mutex = NULL;
    }
}

bool gp_win32_get_exe_dir(char *out_dir, size_t out_cap) {
    WCHAR raw_path[1024];
    WCHAR full_path[1024];
    WCHAR *use_path = raw_path;
    DWORD len;
    WCHAR *slash;

    if (!out_dir || out_cap == 0) return false;
    len = GetModuleFileNameW(NULL, raw_path, 1024);
    if (len == 0 || len >= 1024) return false;

    {
        DWORD flen = GetFullPathNameW(raw_path, 1024, full_path, NULL);
        if (flen > 0 && flen < 1024) use_path = full_path;
    }

    slash = wcsrchr(use_path, L'\\');
    if (!slash) slash = wcsrchr(use_path, L'/');
    if (slash) {
        if (slash == use_path + 2 && use_path[1] == L':') {
            slash[1] = L'\0';
        } else {
            *slash = L'\0';
        }
    }
    wide_to_utf8(use_path, out_dir, out_cap);
    return out_dir[0] != '\0';
}

bool gp_win32_get_file_mtime(const char *path, uint64_t *out_mtime) {
    WCHAR wpath[1024];
    WIN32_FILE_ATTRIBUTE_DATA fad;
    ULARGE_INTEGER ui;

    if (!path || !out_mtime) return false;
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 1024) <= 0) return false;
    if (!GetFileAttributesExW(wpath, GetFileExInfoStandard, &fad)) return false;

    ui.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    ui.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    *out_mtime = (uint64_t)ui.QuadPart;
    return true;
}

void *gp_win32_dir_watch_open(const char *file_path) {
    WCHAR wpath[1024];
    WCHAR *slash;
    HANDLE h;

    if (!file_path || file_path[0] == '\0') return NULL;
    if (MultiByteToWideChar(CP_UTF8, 0, file_path, -1, wpath, 1024) <= 0) return NULL;
    slash = wcsrchr(wpath, L'\\');
    if (!slash) slash = wcsrchr(wpath, L'/');
    if (slash) {
        if (slash == wpath + 2 && wpath[1] == L':') {
            slash[1] = L'\0'; /* Preserve drive root e.g. "C:\" */
        } else {
            *slash = L'\0';
        }
    } else {
        wcscpy(wpath, L".");
    }

    h = FindFirstChangeNotificationW(wpath, FALSE,
                                     FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    return (void *)h;
}

void gp_win32_dir_watch_next(void *watch_handle) {
    if (watch_handle) {
        FindNextChangeNotification((HANDLE)watch_handle);
    }
}

void gp_win32_dir_watch_close(void *watch_handle) {
    if (watch_handle) {
        FindCloseChangeNotification((HANDLE)watch_handle);
    }
}

bool gp_win32_query_proc_name(uint32_t pid, char *out_name, size_t out_cap) {
    HANDLE h;
    WCHAR wpath[1024];
    DWORD sz = 1024;
    char utf8[GP_MAX_PATH_UTF8];
    const char *base;
    size_t blen;

    if (!out_name || out_cap == 0 || pid == 0) return false;
    out_name[0] = '\0';

    h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    if (!h) return false;

    if (!QueryFullProcessImageNameW(h, 0, wpath, &sz)) {
        DWORD err = GetLastError();
        CloseHandle(h);
        SetLastError(err);
        return false;
    }
    CloseHandle(h);

    wide_to_utf8(wpath, utf8, sizeof(utf8));
    base = gp_basename(utf8);
    blen = strlen(base);
    if (blen == 0) return false;
    if (blen >= out_cap) blen = out_cap - 1;
    memcpy(out_name, base, blen);
    out_name[blen] = '\0';
    return true;
}

bool gp_win32_enum_processes(gp_proc_enum_cb cb, void *user) {
    HANDLE snap;
    PROCESSENTRY32W pe;

    if (!cb) return false;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;

    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            char name[GP_MAX_NAME_LEN];
            wide_to_utf8(pe.szExeFile, name, sizeof(name));
            cb((uint32_t)pe.th32ProcessID, name, user);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return true;
}

bool gp_win32_throttle_pid(uint32_t pid, bool enable_ecoqos, gp_throttle_prio_t prio,
                           bool enable_mem_prio, uint32_t mem_prio,
                           const uint32_t *cpu_set_ids, size_t cpu_set_count,
                           uint32_t *out_orig_prio, uint32_t *out_orig_mem_prio,
                           bool *out_ecoqos_applied, bool *out_cpu_sets_pinned) {
    HANDLE h;
    DWORD orig;
    bool changed = false;

    if (out_orig_prio) *out_orig_prio = 0;
    if (out_orig_mem_prio) *out_orig_mem_prio = 0;
    if (out_ecoqos_applied) *out_ecoqos_applied = false;
    if (out_cpu_sets_pinned) *out_cpu_sets_pinned = false;
    if (pid == 0 || pid == (uint32_t)GetCurrentProcessId()) return false;
    load_cpu_set_api();

    h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_INFORMATION, FALSE, (DWORD)pid);
    if (!h) return false;

    orig = GetPriorityClass(h);
    if (prio == GP_PRIO_IDLE) {
        if (SetPriorityClass(h, IDLE_PRIORITY_CLASS)) {
            if (out_orig_prio) *out_orig_prio = (uint32_t)orig;
            changed = true;
        }
    } else if (prio == GP_PRIO_BELOW_NORMAL) {
        if (SetPriorityClass(h, BELOW_NORMAL_PRIORITY_CLASS)) {
            if (out_orig_prio) *out_orig_prio = (uint32_t)orig;
            changed = true;
        }
    }

    if (enable_ecoqos) {
        GP_PROCESS_POWER_THROTTLING_STATE pts;
        memset(&pts, 0, sizeof(pts));
        pts.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        pts.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        pts.StateMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        if (SetProcessInformation(h, GP_PROC_INFO_POWER_THROTTLING, &pts, sizeof(pts))) {
            if (out_ecoqos_applied) *out_ecoqos_applied = true;
            changed = true;
        }
    }

    if (enable_mem_prio && mem_prio >= GP_MEM_PRIO_VERY_LOW && mem_prio <= GP_MEM_PRIO_NORMAL) {
        GP_MEMORY_PRIORITY_INFO orig_mpi;
        GP_MEMORY_PRIORITY_INFO new_mpi;
        uint32_t saved_mem = GP_MEM_PRIO_NORMAL;
        memset(&orig_mpi, 0, sizeof(orig_mpi));
        if (GetProcessInformation(h, GP_PROC_INFO_MEM_PRIORITY, &orig_mpi, sizeof(orig_mpi)) &&
            orig_mpi.MemoryPriority >= GP_MEM_PRIO_VERY_LOW &&
            orig_mpi.MemoryPriority <= GP_MEM_PRIO_NORMAL) {
            saved_mem = (uint32_t)orig_mpi.MemoryPriority;
        }
        new_mpi.MemoryPriority = (ULONG)mem_prio;
        if (SetProcessInformation(h, GP_PROC_INFO_MEM_PRIORITY, &new_mpi, sizeof(new_mpi))) {
            if (out_orig_mem_prio) *out_orig_mem_prio = saved_mem;
            changed = true;
        }
    }

    if (cpu_set_ids && cpu_set_count > 0 && g_fn_set_cpu_sets) {
        if (g_fn_set_cpu_sets(h, (const ULONG *)cpu_set_ids, (ULONG)cpu_set_count)) {
            if (out_cpu_sets_pinned) *out_cpu_sets_pinned = true;
            changed = true;
        }
    }

    CloseHandle(h);
    return changed;
}

gp_restore_res_t gp_win32_restore_pid(uint32_t pid, uint32_t orig_prio, uint32_t orig_mem_prio,
                                      bool restore_ecoqos, bool restore_cpu_sets,
                                      const char *expected_name) {
    HANDLE h;
    bool all_ok = true;

    if (pid == 0) return GP_RESTORE_GONE;

    if (expected_name && expected_name[0] != '\0') {
        char cur_name[GP_MAX_NAME_LEN];
        if (!gp_win32_query_proc_name(pid, cur_name, sizeof(cur_name)) ||
            !gp_str_ieq(cur_name, expected_name)) {
            return GP_RESTORE_GONE;
        }
    }

    h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, (DWORD)pid);
    if (!h) {
        return (GetLastError() == ERROR_INVALID_PARAMETER) ? GP_RESTORE_GONE : GP_RESTORE_FAIL;
    }

    if (restore_ecoqos) {
        /* Step 1: Explicitly disable EcoQoS (ControlMask=EXEC_SPEED, StateMask=0).
           Step 2: Best-effort reset to OS auto-management (ControlMask=0, StateMask=0). */
        GP_PROCESS_POWER_THROTTLING_STATE pts;
        memset(&pts, 0, sizeof(pts));
        pts.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        pts.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        pts.StateMask = 0;
        if (!SetProcessInformation(h, GP_PROC_INFO_POWER_THROTTLING, &pts, sizeof(pts))) {
            all_ok = false;
        } else {
            pts.ControlMask = 0;
            pts.StateMask = 0;
            (void)SetProcessInformation(h, GP_PROC_INFO_POWER_THROTTLING, &pts, sizeof(pts));
        }
    }

    if (orig_mem_prio >= GP_MEM_PRIO_VERY_LOW && orig_mem_prio <= GP_MEM_PRIO_NORMAL) {
        GP_MEMORY_PRIORITY_INFO mpi;
        mpi.MemoryPriority = (ULONG)orig_mem_prio;
        if (!SetProcessInformation(h, GP_PROC_INFO_MEM_PRIORITY, &mpi, sizeof(mpi))) {
            all_ok = false;
        }
    }

    if (restore_cpu_sets) {
        load_cpu_set_api();
        if (!g_fn_set_cpu_sets || !g_fn_set_cpu_sets(h, NULL, 0)) {
            all_ok = false;
        }
    }

    if (orig_prio != 0) {
        if (!SetPriorityClass(h, (DWORD)orig_prio)) {
            all_ok = false;
        }
    }

    CloseHandle(h);
    return all_ok ? GP_RESTORE_OK : GP_RESTORE_FAIL;
}

bool gp_win32_get_active_power_guid(char *out_guid, size_t out_cap) {
    GUID *active = NULL;
    if (!out_guid || out_cap < 37) return false;
    if (PowerGetActiveScheme(NULL, &active) != ERROR_SUCCESS || !active) return false;
    guid_to_str(active, out_guid, out_cap);
    LocalFree(active);
    return true;
}

static bool read_power_friendly_name(const GUID *scheme, char *out_name, size_t out_cap) {
    WCHAR wbuf[128];
    DWORD sz = sizeof(wbuf);
    if (!scheme || !out_name || out_cap == 0) return false;
    if (PowerReadFriendlyName(NULL, scheme, NULL, NULL, (UCHAR *)wbuf, &sz) != ERROR_SUCCESS) {
        return false;
    }
    wbuf[(sizeof(wbuf) / sizeof(wbuf[0])) - 1] = L'\0';
    wide_to_utf8(wbuf, out_name, out_cap);
    return true;
}

bool gp_win32_get_active_power_name(char *out_name, size_t out_cap) {
    GUID *active = NULL;
    bool ok;
    if (!out_name || out_cap == 0) return false;
    if (PowerGetActiveScheme(NULL, &active) != ERROR_SUCCESS || !active) return false;
    ok = read_power_friendly_name(active, out_name, out_cap);
    if (!ok) guid_to_str(active, out_name, out_cap);
    LocalFree(active);
    return true;
}

static bool find_power_scheme_by_name(const char *target_name, GUID *out_guid) {
    ULONG idx = 0;
    for (;;) {
        GUID g;
        DWORD sz = sizeof(g);
        DWORD rc = PowerEnumerate(NULL, NULL, NULL, ACCESS_SCHEME, idx++, (UCHAR *)&g, &sz);
        if (rc == ERROR_NO_MORE_ITEMS) break;
        if (rc == ERROR_SUCCESS) {
            char name[128];
            if (read_power_friendly_name(&g, name, sizeof(name)) && gp_str_ieq(name, target_name)) {
                *out_guid = g;
                return true;
            }
        }
    }
    return false;
}

bool gp_win32_activate_game_power(const gp_config_t *cfg, char *out_prev_guid, size_t prev_cap) {
    GUID target;
    bool have_target = false;

    if (!cfg) return false;
    if (out_prev_guid && prev_cap >= 37) {
        char cur_name[128] = "";
        if (!gp_win32_get_active_power_guid(out_prev_guid, prev_cap)) {
            out_prev_guid[0] = '\0';
        } else if (gp_win32_get_active_power_name(cur_name, sizeof(cur_name)) &&
                   gp_str_ieq(cur_name, cfg->power_plan_name)) {
            guid_to_str(&k_guid_balanced, out_prev_guid, prev_cap);
        }
    }

    if (!cfg->extreme_power_tweaks) {
        if (PowerSetActiveScheme(NULL, &k_guid_high_perf) == ERROR_SUCCESS) return true;
        if (PowerSetActiveScheme(NULL, &k_guid_ultimate) == ERROR_SUCCESS) return true;
    }

    if (find_power_scheme_by_name(cfg->power_plan_name, &target)) {
        have_target = true;
    } else {
        GUID *dup = NULL;
        DWORD rc = PowerDuplicateScheme(NULL, &k_guid_ultimate, &dup);
        if (rc != ERROR_SUCCESS || !dup) rc = PowerDuplicateScheme(NULL, &k_guid_high_perf, &dup);
        if (rc != ERROR_SUCCESS || !dup) rc = PowerDuplicateScheme(NULL, &k_guid_balanced, &dup);
        if (rc == ERROR_SUCCESS && dup) {
            WCHAR wname[GP_MAX_NAME_LEN];
            int wlen = MultiByteToWideChar(CP_UTF8, 0, cfg->power_plan_name, -1, wname, GP_MAX_NAME_LEN);
            if (wlen > 0) {
                PowerWriteFriendlyName(NULL, dup, NULL, NULL, (UCHAR *)wname, (DWORD)(wlen * (int)sizeof(WCHAR)));
            }
            target = *dup;
            LocalFree(dup);
            have_target = true;
        }
    }

    if (!have_target) return false;

    PowerWriteACValueIndex(NULL, &target, &k_sub_processor, &k_set_proc_min, 100);
    PowerWriteACValueIndex(NULL, &target, &k_sub_processor, &k_set_proc_max, 100);
    if (cfg->extreme_power_tweaks) {
        PowerWriteACValueIndex(NULL, &target, &k_sub_processor, &k_set_core_park_min, 100);
        PowerWriteACValueIndex(NULL, &target, &k_sub_pcie, &k_set_pcie_aspm, 0);
        PowerWriteACValueIndex(NULL, &target, &k_sub_usb, &k_set_usb_suspend, 0);
    } else {
        PowerWriteACValueIndex(NULL, &target, &k_sub_processor, &k_set_core_park_min, 50);
        PowerWriteACValueIndex(NULL, &target, &k_sub_pcie, &k_set_pcie_aspm, 1);
        PowerWriteACValueIndex(NULL, &target, &k_sub_usb, &k_set_usb_suspend, 1);
    }

    return PowerSetActiveScheme(NULL, &target) == ERROR_SUCCESS;
}

bool gp_win32_set_power_guid(const char *guid_str) {
    GUID g;
    if (!str_to_guid(guid_str, &g)) return false;
    return PowerSetActiveScheme(NULL, &g) == ERROR_SUCCESS;
}

static bool get_state_file_path(WCHAR *out_path, size_t cap, bool create_dir) {
    WCHAR local_app[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", local_app, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;

    if (create_dir) {
        WCHAR dir[MAX_PATH];
        _snwprintf(dir, MAX_PATH, L"%ls\\GamePulse", local_app);
        dir[MAX_PATH - 1] = L'\0';
        CreateDirectoryW(dir, NULL);
    }
    _snwprintf(out_path, cap, L"%ls\\GamePulse\\state.ini", local_app);
    out_path[cap - 1] = L'\0';
    return true;
}

bool gp_win32_state_file_save(const gp_state_snapshot_t *snap) {
    WCHAR path[MAX_PATH];
    WCHAR tmp_path[MAX_PATH];
    char *buf;
    size_t len;
    FILE *fp;
    bool ok;

    if (!snap) return false;
    if (!gp_is_valid_guid_str(snap->prev_power_guid) && snap->throttled_count == 0) {
        gp_win32_state_file_clear();
        return true;
    }
    if (!get_state_file_path(path, MAX_PATH, true)) return false;
    if (wcslen(path) + 5 >= MAX_PATH) return false;
    _snwprintf(tmp_path, MAX_PATH, L"%ls.tmp", path);
    tmp_path[MAX_PATH - 1] = L'\0';

    buf = (char *)malloc(65536);
    if (!buf) return false;
    len = gp_snapshot_format(snap, buf, 65536);
    if (len == 0) {
        free(buf);
        gp_win32_state_file_clear();
        return true;
    }

    fp = _wfopen(tmp_path, L"wb");
    if (!fp) {
        free(buf);
        return false;
    }
    ok = (fwrite(buf, 1, len, fp) == len) && (fflush(fp) == 0);
    fclose(fp);
    free(buf);

    if (!ok) {
        DeleteFileW(tmp_path);
        return false;
    }
    if (!MoveFileExW(tmp_path, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp_path);
        return false;
    }
    return true;
}

gp_snap_load_res_t gp_win32_state_file_load(gp_state_snapshot_t *out_snap) {
    WCHAR path[MAX_PATH];
    DWORD attrs;
    FILE *fp;
    long sz;
    char *buf;
    size_t nread;
    bool ok;

    if (!out_snap) return GP_SNAP_NONE;
    memset(out_snap, 0, sizeof(*out_snap));
    if (!get_state_file_path(path, MAX_PATH, false)) return GP_SNAP_NONE;

    attrs = GetFileAttributesW(path);
    if (attrs == INVALID_FILE_ATTRIBUTES) return GP_SNAP_NONE;

    fp = _wfopen(path, L"rb");
    if (!fp) return GP_SNAP_CORRUPT;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return GP_SNAP_CORRUPT; }
    sz = ftell(fp);
    if (sz <= 0 || sz > 262144) { fclose(fp); return GP_SNAP_CORRUPT; }
    rewind(fp);

    buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(fp); return GP_SNAP_CORRUPT; }
    nread = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[nread] = '\0';

    ok = gp_snapshot_parse(out_snap, buf);
    free(buf);
    return ok ? GP_SNAP_OK : GP_SNAP_CORRUPT;
}

void gp_win32_state_file_clear(void) {
    WCHAR path[MAX_PATH];
    if (get_state_file_path(path, MAX_PATH, false)) {
        DeleteFileW(path);
    }
}

/* ==================== ETW REAL-TIME KERNEL MONITOR ==================== */
static void stop_etw_session_now(void) {
    gp_etw_props_t p;
    memset(&p, 0, sizeof(p));
    p.props.Wnode.BufferSize = (ULONG)sizeof(p);
    p.props.LoggerNameOffset = (ULONG)offsetof(gp_etw_props_t, name);
    ControlTraceW(0, GP_ETW_SESSION_NAME, &p.props, EVENT_TRACE_CONTROL_STOP);
}

static bool lookup_proc_name_toolhelp(uint32_t target_pid, char *out_name, size_t out_cap) {
    HANDLE snap;
    PROCESSENTRY32W pe;
    bool found = false;

    if (!out_name || out_cap == 0 || target_pid == 0) return false;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;

    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if ((uint32_t)pe.th32ProcessID == target_pid) {
                wide_to_utf8(pe.szExeFile, out_name, out_cap);
                found = (out_name[0] != '\0');
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

static VOID WINAPI etw_record_cb(PEVENT_RECORD ev) {
    const gp_monitor_callbacks_t *cbs;
    USHORT eid;

    if (!ev || !ev->UserContext) return;
    if (InterlockedCompareExchange(&g_stop_requested, 0, 0) != 0) return;

    cbs = (const gp_monitor_callbacks_t *)ev->UserContext;
    eid = ev->EventHeader.EventDescriptor.Id;

    if (memcmp(&ev->EventHeader.ProviderId, &k_guid_kernel_process, sizeof(GUID)) == 0) {
        uint32_t pid = 0;
        if (!ev->UserData || ev->UserDataLength < sizeof(uint32_t)) return;
        memcpy(&pid, ev->UserData, sizeof(pid));
        if (pid == 0) return;
        if (eid == 1 && cbs->on_start) {
            char name[GP_MAX_NAME_LEN];
            bool got_name = gp_win32_query_proc_name(pid, name, sizeof(name));
            if (!got_name && GetLastError() == ERROR_ACCESS_DENIED) {
                /* Only fall back to Toolhelp32 when blocked by anti-cheat / PPL (skip short-lived exited PIDs) */
                got_name = lookup_proc_name_toolhelp(pid, name, sizeof(name));
            }
            if (got_name) {
                cbs->on_start(pid, name, cbs->user);
            }
        } else if (eid == 2 && cbs->on_stop) {
            cbs->on_stop(pid, cbs->user);
        }
    } else if (memcmp(&ev->EventHeader.ProviderId, &k_guid_dxgi, sizeof(GUID)) == 0) {
        /* DXGI Present_Start (42) / PresentMultiplaneOverlay_Start (55) */
        if ((eid == 42u || eid == 55u) && cbs->on_present && g_qpc_freq > 0) {
            uint32_t pid = (uint32_t)ev->EventHeader.ProcessId;
            uint64_t ts  = (uint64_t)ev->EventHeader.TimeStamp.QuadPart;
            if (pid != 0 && ts != 0) {
                cbs->on_present(pid, ts, g_qpc_freq, cbs->user);
            }
        }
    }
}

bool gp_win32_set_dxgi_trace(bool enable) {
    ULONG rc = ERROR_INVALID_HANDLE;
    InterlockedExchange(&g_dxgi_wanted, enable ? 1 : 0);
    if (!g_etw_lock_ready) return false;
    EnterCriticalSection(&g_etw_lock);
    if (InterlockedCompareExchange(&g_etw_active, 0, 0) != 0 && g_etw_session != 0) {
        rc = EnableTraceEx2(g_etw_session, &k_guid_dxgi,
                            enable ? EVENT_CONTROL_CODE_ENABLE_PROVIDER : EVENT_CONTROL_CODE_DISABLE_PROVIDER,
                            TRACE_LEVEL_INFORMATION,
                            0xFFFFFFFFFFFFFFFFULL, 0, 0, NULL);
    }
    LeaveCriticalSection(&g_etw_lock);
    return rc == ERROR_SUCCESS;
}

void gp_win32_request_stop(void) {
    InterlockedExchange(&g_stop_requested, 1);
    if (g_stop_event) SetEvent(g_stop_event);
    if (InterlockedCompareExchange(&g_etw_active, 0, 0) != 0) {
        stop_etw_session_now();
    }
}

bool gp_win32_is_etw_active(void) {
    return InterlockedCompareExchange(&g_etw_active, 0, 0) != 0;
}

bool gp_win32_is_stop_requested(void) {
    return InterlockedCompareExchange(&g_stop_requested, 0, 0) != 0;
}

void gp_win32_signal_cleanup_done(void) {
    if (g_cleanup_done_event) SetEvent(g_cleanup_done_event);
}

void gp_win32_wait_cleanup_done(uint32_t timeout_ms) {
    if (g_cleanup_done_event) {
        WaitForSingleObject(g_cleanup_done_event, (DWORD)timeout_ms);
    }
}

typedef struct {
    uint32_t pids[2048];
    char names[2048][GP_MAX_NAME_LEN];
    size_t count;
} snap_list_t;

static void collect_snap_cb(uint32_t pid, const char *name, void *user) {
    snap_list_t *list = (snap_list_t *)user;
    if (list->count >= 2048) return;
    list->pids[list->count] = pid;
    snprintf(list->names[list->count], GP_MAX_NAME_LEN, "%s", name);
    list->count++;
}

static bool snap_has_pid(const snap_list_t *list, uint32_t pid) {
    size_t i;
    for (i = 0; i < list->count; i++) {
        if (list->pids[i] == pid) return true;
    }
    return false;
}

static int run_fallback_monitor(const gp_config_t *cfg, const gp_monitor_callbacks_t *cbs) {
    snap_list_t *prev = (snap_list_t *)calloc(1, sizeof(snap_list_t));
    snap_list_t *curr = (snap_list_t *)calloc(1, sizeof(snap_list_t));
    DWORD wait_ms = (cfg && cfg->fallback_poll_ms >= 250) ? (DWORD)cfg->fallback_poll_ms : 2000;

    if (!prev || !curr) {
        free(prev);
        free(curr);
        return -1;
    }

    gp_win32_enum_processes(collect_snap_cb, prev);
    if (cbs->on_monitor_ready) cbs->on_monitor_ready(false, cbs->user);

    while (!gp_win32_is_stop_requested()) {
        size_t i;
        if (WaitForSingleObject(g_stop_event, wait_ms) == WAIT_OBJECT_0) break;

        curr->count = 0;
        gp_win32_enum_processes(collect_snap_cb, curr);

        for (i = 0; i < curr->count; i++) {
            if (!snap_has_pid(prev, curr->pids[i]) && cbs->on_start) {
                cbs->on_start(curr->pids[i], curr->names[i], cbs->user);
            }
        }
        for (i = 0; i < prev->count; i++) {
            if (!snap_has_pid(curr, prev->pids[i]) && cbs->on_stop) {
                cbs->on_stop(prev->pids[i], cbs->user);
            }
        }

        {
            snap_list_t *tmp = prev;
            prev = curr;
            curr = tmp;
        }
    }

    free(prev);
    free(curr);
    return 0;
}

int gp_win32_run_monitor(const gp_config_t *cfg, const gp_monitor_callbacks_t *cbs) {
    gp_etw_props_t props;
    TRACEHANDLE h_session = 0;
    TRACEHANDLE h_trace = INVALID_PROCESSTRACE_HANDLE;
    EVENT_TRACE_LOGFILEW logfile;
    gp_monitor_callbacks_t cb_copy;
    ULONG rc;

    if (!cbs) return -1;
    if (gp_win32_is_stop_requested()) return 0;
    cb_copy = *cbs;
    if (!g_stop_event) g_stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);

    stop_etw_session_now();

    memset(&props, 0, sizeof(props));
    props.props.Wnode.BufferSize = (ULONG)sizeof(props);
    props.props.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    props.props.Wnode.ClientContext = 1;
    props.props.BufferSize = 64;     /* 64 KB buffers prevent DXGI drops at 300-500 FPS */
    props.props.MinimumBuffers = 4;
    props.props.MaximumBuffers = 16;
    props.props.LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    props.props.FlushTimer = 1;      /* 1s max flush: eliminates 10-30s idle buffer stall */
    props.props.LoggerNameOffset = (ULONG)offsetof(gp_etw_props_t, name);

    rc = StartTraceW(&h_session, GP_ETW_SESSION_NAME, &props.props);
    if (rc != ERROR_SUCCESS) {
        printf("[Monitor] ETW unavailable (err=%lu, run as Admin for 0%% CPU kernel events).\n", (unsigned long)rc);
        printf("[Monitor] Fallback wait-loop monitor active (%u ms).\n",
               cfg ? cfg->fallback_poll_ms : 2000u);
        fflush(stdout);
        rc = (ULONG)run_fallback_monitor(cfg, &cb_copy);
        return (int)rc;
    }

    rc = EnableTraceEx2(h_session, &k_guid_kernel_process,
                        EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                        TRACE_LEVEL_INFORMATION,
                        GP_WINEVENT_KEYWORD_PROCESS, 0, 0, NULL);
    if (rc != ERROR_SUCCESS) {
        stop_etw_session_now();
        printf("[Monitor] EnableTraceEx2 failed (err=%lu), using fallback monitor.\n", (unsigned long)rc);
        fflush(stdout);
        rc = (ULONG)run_fallback_monitor(cfg, &cb_copy);
        return (int)rc;
    }

    memset(&logfile, 0, sizeof(logfile));
    logfile.LoggerName = (LPWSTR)GP_ETW_SESSION_NAME;
    logfile.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    logfile.EventRecordCallback = etw_record_cb;
    logfile.Context = (PVOID)&cb_copy;

    h_trace = OpenTraceW(&logfile);
    if (h_trace == INVALID_PROCESSTRACE_HANDLE) {
        stop_etw_session_now();
        printf("[Monitor] OpenTraceW failed (err=%lu), using fallback monitor.\n", (unsigned long)GetLastError());
        fflush(stdout);
        rc = (ULONG)run_fallback_monitor(cfg, &cb_copy);
        return (int)rc;
    }

    {
        LARGE_INTEGER fq;
        if (QueryPerformanceFrequency(&fq) && fq.QuadPart > 0) g_qpc_freq = (uint64_t)fq.QuadPart;
    }
    if (g_etw_lock_ready) EnterCriticalSection(&g_etw_lock);
    g_etw_session = h_session;
    InterlockedExchange(&g_etw_active, 1);
    if (InterlockedCompareExchange(&g_dxgi_wanted, 0, 0) != 0) {
        EnableTraceEx2(g_etw_session, &k_guid_dxgi, EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                       TRACE_LEVEL_INFORMATION, 0xFFFFFFFFFFFFFFFFULL, 0, 0, NULL);
    }
    if (g_etw_lock_ready) LeaveCriticalSection(&g_etw_lock);

    /* Dekker barrier: if stop arrived during ETW startup, skip blocking ProcessTrace */
    if (!gp_win32_is_stop_requested()) {
        if (cb_copy.on_monitor_ready) cb_copy.on_monitor_ready(true, cb_copy.user);
        printf("[Monitor] Real-time ETW Kernel-Process session active (0%% CPU idle). Press Ctrl+C to stop.\n");
        fflush(stdout);
        ProcessTrace(&h_trace, 1, NULL, NULL);
    }

    if (g_etw_lock_ready) EnterCriticalSection(&g_etw_lock);
    InterlockedExchange(&g_etw_active, 0);
    g_etw_session = 0;
    if (g_etw_lock_ready) LeaveCriticalSection(&g_etw_lock);
    CloseTrace(h_trace);
    stop_etw_session_now();
    return 0;
}

bool gp_win32_save_session_report(const char *game_name, const char *json_text, char *out_path, size_t out_cap) {
    WCHAR local_app[MAX_PATH];
    WCHAR dir[MAX_PATH];
    WCHAR rep_dir[MAX_PATH];
    WCHAR full[MAX_PATH];
    SYSTEMTIME st;
    char safe_game[32];
    size_t i, j = 0;
    FILE *fp;

    if (!json_text) return false;
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", local_app, MAX_PATH) == 0) return false;

    _snwprintf(dir, MAX_PATH, L"%ls\\GamePulse", local_app);
    dir[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(dir, NULL);

    _snwprintf(rep_dir, MAX_PATH, L"%ls\\GamePulse\\reports", local_app);
    rep_dir[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(rep_dir, NULL);

    if (!game_name || game_name[0] == '\0') game_name = "session";
    {
        size_t glen = strlen(game_name);
        if (glen > 4 && gp_str_ieq(game_name + glen - 4, ".exe")) glen -= 4;
        for (i = 0; i < glen && j + 1 < sizeof(safe_game); i++) {
            char c = game_name[i];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
                safe_game[j++] = c;
            }
        }
    }
    if (j == 0) { strcpy(safe_game, "game"); } else { safe_game[j] = '\0'; }

    GetLocalTime(&st);
    {
        WCHAR wgame[32];
        MultiByteToWideChar(CP_UTF8, 0, safe_game, -1, wgame, 32);
        _snwprintf(full, MAX_PATH, L"%ls\\%04u%02u%02u_%02u%02u%02u_%ls.json",
                   rep_dir, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, wgame);
        full[MAX_PATH - 1] = L'\0';
    }

    fp = _wfopen(full, L"wb");
    if (!fp) return false;
    fwrite(json_text, 1, strlen(json_text), fp);
    fclose(fp);

    if (out_path && out_cap > 0) {
        wide_to_utf8(full, out_path, out_cap);
    }
    return true;
}

void gp_win32_open_reports_folder(void) {
    WCHAR local_app[MAX_PATH];
    WCHAR rep_dir[MAX_PATH];
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", local_app, MAX_PATH) == 0) return;
    _snwprintf(rep_dir, MAX_PATH, L"%ls\\GamePulse", local_app);
    rep_dir[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(rep_dir, NULL);
    _snwprintf(rep_dir, MAX_PATH, L"%ls\\GamePulse\\reports", local_app);
    rep_dir[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(rep_dir, NULL);
    ShellExecuteW(NULL, L"open", rep_dir, NULL, NULL, SW_SHOWNORMAL);
}

void gp_win32_open_file_in_editor(const char *utf8_path) {
    WCHAR wpath[1024];
    WCHAR wparam[1030];
    if (!utf8_path || utf8_path[0] == '\0') return;
    if (MultiByteToWideChar(CP_UTF8, 0, utf8_path, -1, wpath, 1024) > 0) {
        _snwprintf(wparam, 1030, L"\"%ls\"", wpath);
        wparam[1029] = L'\0';
        ShellExecuteW(NULL, L"open", L"notepad.exe", wparam, NULL, SW_SHOWNORMAL);
    }
}

void gp_win32_hide_console(void) {
    HWND hwnd = GetConsoleWindow();
    if (hwnd) ShowWindow(hwnd, SW_HIDE);
}
