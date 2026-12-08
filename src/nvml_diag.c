#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "nvml_diag.h"

#ifndef LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR
#define LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR 0x00000100u
#endif
#ifndef LOAD_LIBRARY_SEARCH_SYSTEM32
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800u
#endif

#include <stdio.h>
#include <string.h>

typedef int nvmlReturn_t;
typedef void *nvmlDevice_t;

typedef struct {
    unsigned int gpu;
    unsigned int memory;
} gp_nvml_util_t;

typedef nvmlReturn_t (*pfn_nvmlInit_v2)(void);
typedef nvmlReturn_t (*pfn_nvmlShutdown)(void);
typedef nvmlReturn_t (*pfn_nvmlDeviceGetHandleByIndex_v2)(unsigned int, nvmlDevice_t *);
typedef nvmlReturn_t (*pfn_nvmlDeviceGetName)(nvmlDevice_t, char *, unsigned int);
typedef nvmlReturn_t (*pfn_nvmlDeviceGetTemperature)(nvmlDevice_t, int, unsigned int *);
typedef nvmlReturn_t (*pfn_nvmlDeviceGetClockInfo)(nvmlDevice_t, int, unsigned int *);
typedef nvmlReturn_t (*pfn_nvmlDeviceGetPowerUsage)(nvmlDevice_t, unsigned int *);
typedef nvmlReturn_t (*pfn_nvmlDeviceGetEnforcedPowerLimit)(nvmlDevice_t, unsigned int *);
typedef nvmlReturn_t (*pfn_nvmlDeviceGetUtilizationRates)(nvmlDevice_t, gp_nvml_util_t *);
typedef nvmlReturn_t (*pfn_nvmlDeviceGetCurrentClocksThrottleReasons)(nvmlDevice_t, unsigned long long *);

static INIT_ONCE        g_nvml_lock_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_nvml_lock;

static HMODULE g_nvml_dll = NULL;
static nvmlDevice_t g_nvml_dev = NULL;
static bool g_nvml_ready = false;
static char g_gpu_name[96] = "";

static pfn_nvmlInit_v2                              fn_init = NULL;
static pfn_nvmlShutdown                             fn_shutdown = NULL;
static pfn_nvmlDeviceGetHandleByIndex_v2            fn_get_handle = NULL;
static pfn_nvmlDeviceGetName                        fn_get_name = NULL;
static pfn_nvmlDeviceGetTemperature                 fn_get_temp = NULL;
static pfn_nvmlDeviceGetClockInfo                   fn_get_clock = NULL;
static pfn_nvmlDeviceGetPowerUsage                  fn_get_power = NULL;
static pfn_nvmlDeviceGetEnforcedPowerLimit          fn_get_plimit = NULL;
static pfn_nvmlDeviceGetUtilizationRates            fn_get_util = NULL;
static pfn_nvmlDeviceGetCurrentClocksThrottleReasons fn_get_throttle = NULL;

static BOOL CALLBACK init_nvml_lock_cb(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx;
    InitializeCriticalSection(&g_nvml_lock);
    return TRUE;
}

static void nvml_lock(void) {
    InitOnceExecuteOnce(&g_nvml_lock_once, init_nvml_lock_cb, NULL, NULL);
    EnterCriticalSection(&g_nvml_lock);
}

static void nvml_unlock(void) {
    LeaveCriticalSection(&g_nvml_lock);
}

static void load_sym(HMODULE dll, const char *name, void *dst, size_t sz) {
    FARPROC sym = GetProcAddress(dll, name);
    if (sym) memcpy(dst, &sym, sz);
}

static bool query_program_files_dir_w(WCHAR *out_dir, size_t cap) {
    HKEY hkey = NULL;
    DWORD sz, type = 0;
    if (!out_dir || cap == 0) return false;
    memset(out_dir, 0, cap * sizeof(WCHAR));
    /* Prefer trusted HKLM ProgramFilesDir over user-mutable %ProgramFiles% environment variable */
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion",
                      0, KEY_QUERY_VALUE, &hkey) == ERROR_SUCCESS) {
        sz = (DWORD)((cap - 1u) * sizeof(WCHAR));
        if (RegQueryValueExW(hkey, L"ProgramFilesDir", NULL, &type, (LPBYTE)out_dir, &sz) == ERROR_SUCCESS &&
            type == REG_SZ && sz >= sizeof(WCHAR)) {
            size_t wchars = (size_t)sz / sizeof(WCHAR);
            if (wchars >= cap) wchars = cap - 1u;
            out_dir[wchars] = L'\0';
            if (out_dir[0] != L'\0') {
                RegCloseKey(hkey);
                return true;
            }
        }
        RegCloseKey(hkey);
    }
    {
        DWORD n = GetEnvironmentVariableW(L"ProgramFiles", out_dir, (DWORD)cap);
        if (n > 0 && n < (DWORD)cap) {
            out_dir[cap - 1u] = L'\0';
            return true;
        }
    }
    return false;
}

static HMODULE load_nvml_library(void) {
    HMODULE h = LoadLibraryExW(L"nvml.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (h) return h;

    {
        WCHAR prog[MAX_PATH];
        if (query_program_files_dir_w(prog, MAX_PATH)) {
            WCHAR fallback[MAX_PATH];
            _snwprintf(fallback, MAX_PATH, L"%ls\\NVIDIA Corporation\\NVSMI\\nvml.dll", prog);
            fallback[MAX_PATH - 1] = L'\0';
            h = LoadLibraryExW(fallback, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        }
    }
    return h;
}

static void nvml_shutdown_locked(void) {
    if (g_nvml_ready && fn_shutdown) {
        fn_shutdown();
    }
    g_nvml_ready = false;
    fn_init = NULL; fn_shutdown = NULL; fn_get_handle = NULL; fn_get_name = NULL;
    fn_get_temp = NULL; fn_get_clock = NULL; fn_get_power = NULL; fn_get_plimit = NULL;
    fn_get_util = NULL; fn_get_throttle = NULL;
    g_nvml_dev = NULL;
    g_gpu_name[0] = '\0';
    if (g_nvml_dll) {
        FreeLibrary(g_nvml_dll);
        g_nvml_dll = NULL;
    }
}

bool gp_nvml_init(void) {
    nvml_lock();
    if (g_nvml_ready) {
        nvml_unlock();
        return true;
    }

    g_nvml_dll = load_nvml_library();
    if (!g_nvml_dll) {
        nvml_unlock();
        return false;
    }

    load_sym(g_nvml_dll, "nvmlInit_v2", &fn_init, sizeof(fn_init));
    load_sym(g_nvml_dll, "nvmlShutdown", &fn_shutdown, sizeof(fn_shutdown));
    load_sym(g_nvml_dll, "nvmlDeviceGetHandleByIndex_v2", &fn_get_handle, sizeof(fn_get_handle));
    load_sym(g_nvml_dll, "nvmlDeviceGetName", &fn_get_name, sizeof(fn_get_name));
    load_sym(g_nvml_dll, "nvmlDeviceGetTemperature", &fn_get_temp, sizeof(fn_get_temp));
    load_sym(g_nvml_dll, "nvmlDeviceGetClockInfo", &fn_get_clock, sizeof(fn_get_clock));
    load_sym(g_nvml_dll, "nvmlDeviceGetPowerUsage", &fn_get_power, sizeof(fn_get_power));
    load_sym(g_nvml_dll, "nvmlDeviceGetEnforcedPowerLimit", &fn_get_plimit, sizeof(fn_get_plimit));
    load_sym(g_nvml_dll, "nvmlDeviceGetUtilizationRates", &fn_get_util, sizeof(fn_get_util));
    load_sym(g_nvml_dll, "nvmlDeviceGetCurrentClocksThrottleReasons", &fn_get_throttle, sizeof(fn_get_throttle));

    if (!fn_init || !fn_shutdown || !fn_get_handle) {
        nvml_shutdown_locked();
        nvml_unlock();
        return false;
    }

    if (fn_init() != 0) {
        nvml_shutdown_locked();
        nvml_unlock();
        return false;
    }

    if (fn_get_handle(0, &g_nvml_dev) != 0 || !g_nvml_dev) {
        fn_shutdown();
        nvml_shutdown_locked();
        nvml_unlock();
        return false;
    }

    if (fn_get_name) {
        if (fn_get_name(g_nvml_dev, g_gpu_name, (unsigned int)sizeof(g_gpu_name)) != 0) {
            snprintf(g_gpu_name, sizeof(g_gpu_name), "NVIDIA GPU");
        }
    } else {
        snprintf(g_gpu_name, sizeof(g_gpu_name), "NVIDIA GPU");
    }

    g_nvml_ready = true;
    nvml_unlock();
    return true;
}

void gp_nvml_shutdown(void) {
    nvml_lock();
    nvml_shutdown_locked();
    nvml_unlock();
}

bool gp_nvml_is_available(void) {
    bool r;
    nvml_lock();
    r = g_nvml_ready;
    nvml_unlock();
    return r;
}

bool gp_nvml_get_gpu_name(char *out_name, size_t out_cap) {
    bool ok = false;
    if (!out_name || out_cap == 0) return false;
    nvml_lock();
    if (g_nvml_ready) {
        snprintf(out_name, out_cap, "%s", g_gpu_name);
        ok = true;
    }
    nvml_unlock();
    return ok;
}

bool gp_nvml_sample(gp_gpu_sample_t *out_sample) {
    unsigned int val = 0;
    unsigned long long mask = 0;
    gp_nvml_util_t util;
    bool got_core_metric = false;

    if (!out_sample) return false;
    memset(out_sample, 0, sizeof(*out_sample));

    nvml_lock();
    if (!g_nvml_ready || !g_nvml_dev) {
        nvml_unlock();
        return false;
    }

    if (fn_get_temp && fn_get_temp(g_nvml_dev, 0, &val) == 0 && val > 0) {
        out_sample->temp_c = (uint32_t)val;
        got_core_metric = true;
    }
    if (fn_get_clock && fn_get_clock(g_nvml_dev, 0, &val) == 0 && val > 0) {
        out_sample->core_mhz = (uint32_t)val;
        got_core_metric = true;
    }
    if (fn_get_clock && fn_get_clock(g_nvml_dev, 2, &val) == 0) {
        out_sample->mem_mhz = (uint32_t)val;
    }
    /* Filter out bogus sentinel readings on mobile GPUs without power telemetry (e.g. MX350 5001 W) */
    if (fn_get_power && fn_get_power(g_nvml_dev, &val) == 0 && val <= 1000000u) {
        out_sample->power_mw = (uint32_t)val;
    }
    if (fn_get_plimit && fn_get_plimit(g_nvml_dev, &val) == 0 && val > 0u && val <= 1000000u) {
        out_sample->power_limit_mw = (uint32_t)val;
    }
    memset(&util, 0, sizeof(util));
    if (fn_get_util && fn_get_util(g_nvml_dev, &util) == 0) {
        out_sample->gpu_util_pct = (uint32_t)util.gpu;
        out_sample->mem_util_pct = (uint32_t)util.memory;
    }
    if (fn_get_throttle && fn_get_throttle(g_nvml_dev, &mask) == 0) {
        out_sample->throttle_mask = (uint64_t)mask;
    }

    /* Guard against Optimus D3cold sleep or driver TDR returning all zeros */
    out_sample->valid = got_core_metric;
    nvml_unlock();
    return got_core_metric;
}
