#define _CRT_SECURE_NO_WARNINGS
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "core.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const k_hard_protected_exact[] = {
    "System", "Registry", "smss.exe", "csrss.exe", "wininit.exe", "services.exe",
    "lsass.exe", "winlogon.exe", "dwm.exe", "explorer.exe", "svchost.exe",
    "audiodg.exe", "fontdrvhost.exe", "ctfmon.exe", "conhost.exe", "cmd.exe",
    "powershell.exe", "pwsh.exe", "WindowsTerminal.exe", "Taskmgr.exe", "sihost.exe",
    "MSIAfterburner.exe", "RTSS.exe", "RTSSHooksLoader64.exe", "EncoderServer.exe",
    "steam.exe", "steamservice.exe", "steamwebhelper.exe",
    "gamepulse.exe"
};

static const char *const k_hard_protected_patterns[] = {
    "nv*.exe", "NVIDIA*.exe",
    "RTSS*.exe", "RivaTuner*.exe",
    "EasyAntiCheat*.exe", "BEService*.exe", "BEDaisy*.exe",
    "vgc*.exe", "vgtray*.exe", "PnkBstr*.exe"
};

static void copy_str_trunc(char *dst, size_t dst_cap, const char *src) {
    size_t len;
    if (!dst || dst_cap == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    len = strlen(src);
    if (len >= dst_cap) len = dst_cap - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void trim_inplace(char *s) {
    char *start = s;
    size_t len;
    if (!s) return;
    while (*start && isspace((unsigned char)*start)) start++;
    if (start != s) memmove(s, start, strlen(start) + 1);
    len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
}

static bool has_exe_suffix(const char *s) {
    size_t len = strlen(s);
    if (len < 4) return false;
    return gp_str_ieq(s + len - 4, ".exe");
}

static void normalize_exe_name(char *dst, size_t dst_cap, const char *raw) {
    char trimmed[GP_MAX_PATH_UTF8];
    char tmp[GP_MAX_NAME_LEN];
    const char *base;
    size_t base_len;
    copy_str_trunc(trimmed, sizeof(trimmed), raw);
    trim_inplace(trimmed);
    base = gp_basename(trimmed);
    base_len = strlen(base);
    copy_str_trunc(tmp, sizeof(tmp), base);
    trim_inplace(tmp);
    if (tmp[0] == '\0') {
        dst[0] = '\0';
        return;
    }
    if (strchr(tmp, '*') || strchr(tmp, '?')) {
        fprintf(stderr, "[Config][WARN] Ignoring wildcard entry '%s' (exact .exe names required).\n", tmp);
        dst[0] = '\0';
        return;
    }
    if (!has_exe_suffix(tmp)) {
        if (base_len + 4 >= sizeof(tmp)) {
            fprintf(stderr, "[Config][WARN] Ignoring overlong entry '%s' (max %u chars).\n",
                    tmp, (unsigned)(sizeof(tmp) - 5));
            dst[0] = '\0';
            return;
        }
        strcat(tmp, ".exe");
    } else if (base_len >= sizeof(tmp)) {
        fprintf(stderr, "[Config][WARN] Ignoring overlong entry '%s' (max %u chars).\n",
                tmp, (unsigned)(sizeof(tmp) - 1));
        dst[0] = '\0';
        return;
    }
    copy_str_trunc(dst, dst_cap, tmp);
}

static void list_add_unique(char arr[][GP_MAX_NAME_LEN], size_t *count, const char *raw) {
    char norm[GP_MAX_NAME_LEN];
    size_t i;
    if (*count >= GP_MAX_LIST_ITEMS) return;
    normalize_exe_name(norm, sizeof(norm), raw);
    if (norm[0] == '\0') return;
    for (i = 0; i < *count; i++) {
        if (gp_str_ieq(arr[i], norm)) return;
    }
    copy_str_trunc(arr[*count], GP_MAX_NAME_LEN, norm);
    (*count)++;
}

bool gp_str_ieq(const char *a, const char *b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

bool gp_wildcard_imatch(const char *pattern, const char *str) {
    const char *p = pattern;
    const char *s = str;
    const char *star = NULL;
    const char *ss = NULL;

    if (!pattern || !str) return false;

    while (*s) {
        if (*p == '*') {
            star = p++;
            ss = s;
        } else if (*p == '?' || tolower((unsigned char)*p) == tolower((unsigned char)*s)) {
            p++;
            s++;
        } else if (star) {
            p = star + 1;
            s = ++ss;
        } else {
            return false;
        }
    }
    while (*p == '*') p++;
    return *p == '\0';
}

const char *gp_basename(const char *path) {
    const char *last;
    const char *p;
    if (!path) return "";
    last = path;
    for (p = path; *p; p++) {
        if (*p == '\\' || *p == '/') {
            last = p + 1;
        }
    }
    return last;
}

bool gp_is_hard_protected(const char *proc_name) {
    const char *base;
    size_t i;
    if (!proc_name || proc_name[0] == '\0') return true;
    base = gp_basename(proc_name);
    for (i = 0; i < sizeof(k_hard_protected_exact) / sizeof(k_hard_protected_exact[0]); i++) {
        if (gp_str_ieq(base, k_hard_protected_exact[i])) return true;
    }
    for (i = 0; i < sizeof(k_hard_protected_patterns) / sizeof(k_hard_protected_patterns[0]); i++) {
        if (gp_wildcard_imatch(k_hard_protected_patterns[i], base)) return true;
    }
    return false;
}

bool gp_is_protected(const gp_config_t *cfg, const char *proc_name) {
    const char *base;
    size_t i;
    if (gp_is_hard_protected(proc_name)) return true;
    if (!cfg) return false;
    base = gp_basename(proc_name);
    for (i = 0; i < cfg->user_protect_count; i++) {
        if (gp_str_ieq(base, cfg->user_protect[i])) return true;
    }
    return false;
}

bool gp_is_watched_game(const gp_config_t *cfg, const char *proc_name) {
    const char *base;
    size_t i;
    if (!cfg || !proc_name || proc_name[0] == '\0') return false;
    base = gp_basename(proc_name);
    for (i = 0; i < cfg->game_count; i++) {
        if (gp_str_ieq(base, cfg->games[i])) return true;
    }
    return false;
}

bool gp_is_throttle_target(const gp_config_t *cfg, const char *proc_name) {
    const char *base;
    size_t i;
    if (!cfg || !proc_name || proc_name[0] == '\0') return false;
    base = gp_basename(proc_name);
    if (gp_is_protected(cfg, base)) return false;
    if (gp_is_watched_game(cfg, base)) return false;
    for (i = 0; i < cfg->throttle_count; i++) {
        if (gp_str_ieq(base, cfg->throttle_apps[i])) return true;
    }
    return false;
}

void gp_config_init_defaults(gp_config_t *cfg) {
    static const char *const default_games[] = {
        "cs2.exe", "VALORANT-Win64-Shipping.exe", "r5apex.exe", "TslGame.exe"
    };
    static const char *const default_throttle[] = {
        "chrome.exe", "msedge.exe", "firefox.exe", "brave.exe",
        "OneDrive.exe", "Dropbox.exe", "Spotify.exe", "Discord.exe",
        "Widgets.exe", "WidgetService.exe", "SearchIndexer.exe",
        "wallpaper32.exe", "wallpaper64.exe"
    };
    size_t i;
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->enable_ecoqos = true;
    cfg->enable_mem_priority = true;
    cfg->enable_cpu_sets = true;
    cfg->switch_power_plan = true;
    cfg->extreme_power_tweaks = false;
    cfg->enable_gpu_telemetry = true;
    cfg->enable_frametime_etw = true;
    cfg->enable_hog_detector = true;
    cfg->hot_reload_config = true;
    cfg->save_session_reports = true;
    cfg->throttle_priority = GP_PRIO_BELOW_NORMAL;
    cfg->throttle_mem_priority = GP_MEM_PRIO_VERY_LOW;
    cfg->stutter_threshold_ms = 25u;
    copy_str_trunc(cfg->power_plan_name, sizeof(cfg->power_plan_name), "GamePulse-Performance");
    cfg->fallback_poll_ms = 2000;
    cfg->telemetry_interval_ms = 1000;

    for (i = 0; i < sizeof(default_games) / sizeof(default_games[0]); i++) {
        list_add_unique(cfg->games, &cfg->game_count, default_games[i]);
    }
    for (i = 0; i < sizeof(default_throttle) / sizeof(default_throttle[0]); i++) {
        list_add_unique(cfg->throttle_apps, &cfg->throttle_count, default_throttle[i]);
    }
}

static bool parse_bool_key(const char *key, const char *val, bool fallback) {
    if (gp_str_ieq(val, "true") || gp_str_ieq(val, "1") || gp_str_ieq(val, "yes") || gp_str_ieq(val, "on")) {
        return true;
    }
    if (gp_str_ieq(val, "false") || gp_str_ieq(val, "0") || gp_str_ieq(val, "no") || gp_str_ieq(val, "off")) {
        return false;
    }
    fprintf(stderr, "[Config][WARN] Invalid boolean for '%s': '%s' (inline comments need a leading space).\n",
            key, val);
    return fallback;
}

bool gp_config_parse_text(gp_config_t *cfg, const char *text) {
    char section[32] = "";
    const char *p;
    bool cleared_games = false;
    bool cleared_throttle = false;
    bool cleared_protect = false;

    if (!cfg || !text) return false;

    if ((unsigned char)text[0] == 0xEF &&
        (unsigned char)text[1] == 0xBB &&
        (unsigned char)text[2] == 0xBF) {
        text += 3;
    }

    p = text;
    while (*p) {
        char line[2048];
        size_t len = 0;
        char *eq;

        {
            bool line_trunc = false;
            while (*p && *p != '\n' && *p != '\r') {
                if (len + 1 < sizeof(line)) line[len++] = *p;
                else line_trunc = true;
                p++;
            }
            line[len] = '\0';
            if (line_trunc) {
                fprintf(stderr, "[Config][WARN] Truncated INI line exceeding %u chars.\n",
                        (unsigned)(sizeof(line) - 1));
            }
        }
        while (*p == '\r' || *p == '\n') p++;

        {
            size_t ci;
            for (ci = 0; line[ci] != '\0'; ci++) {
                if ((line[ci] == '#' || line[ci] == ';') &&
                    (ci == 0 || isspace((unsigned char)line[ci - 1]))) {
                    line[ci] = '\0';
                    break;
                }
            }
        }
        trim_inplace(line);
        if (line[0] == '\0') continue;

        if (line[0] == '[') {
            char *end = strchr(line, ']');
            if (end) {
                *end = '\0';
                copy_str_trunc(section, sizeof(section), line + 1);
                trim_inplace(section);
                if (gp_str_ieq(section, "games") && !cleared_games) {
                    cfg->game_count = 0;
                    cleared_games = true;
                } else if (gp_str_ieq(section, "throttle") && !cleared_throttle) {
                    cfg->throttle_count = 0;
                    cleared_throttle = true;
                } else if (gp_str_ieq(section, "protect") && !cleared_protect) {
                    cfg->user_protect_count = 0;
                    cleared_protect = true;
                }
            }
            continue;
        }

        if (gp_str_ieq(section, "games")) {
            list_add_unique(cfg->games, &cfg->game_count, line);
            continue;
        }
        if (gp_str_ieq(section, "throttle")) {
            list_add_unique(cfg->throttle_apps, &cfg->throttle_count, line);
            continue;
        }
        if (gp_str_ieq(section, "protect")) {
            list_add_unique(cfg->user_protect, &cfg->user_protect_count, line);
            continue;
        }

        eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        {
            char *key = line;
            char *val = eq + 1;
            trim_inplace(key);
            trim_inplace(val);

            if (gp_str_ieq(key, "enable_ecoqos")) {
                cfg->enable_ecoqos = parse_bool_key(key, val, cfg->enable_ecoqos);
            } else if (gp_str_ieq(key, "enable_mem_priority")) {
                cfg->enable_mem_priority = parse_bool_key(key, val, cfg->enable_mem_priority);
            } else if (gp_str_ieq(key, "enable_cpu_sets")) {
                cfg->enable_cpu_sets = parse_bool_key(key, val, cfg->enable_cpu_sets);
            } else if (gp_str_ieq(key, "switch_power_plan")) {
                cfg->switch_power_plan = parse_bool_key(key, val, cfg->switch_power_plan);
            } else if (gp_str_ieq(key, "extreme_power_tweaks")) {
                cfg->extreme_power_tweaks = parse_bool_key(key, val, cfg->extreme_power_tweaks);
            } else if (gp_str_ieq(key, "enable_gpu_telemetry")) {
                cfg->enable_gpu_telemetry = parse_bool_key(key, val, cfg->enable_gpu_telemetry);
            } else if (gp_str_ieq(key, "enable_frametime_etw")) {
                cfg->enable_frametime_etw = parse_bool_key(key, val, cfg->enable_frametime_etw);
            } else if (gp_str_ieq(key, "enable_hog_detector")) {
                cfg->enable_hog_detector = parse_bool_key(key, val, cfg->enable_hog_detector);
            } else if (gp_str_ieq(key, "hot_reload_config")) {
                cfg->hot_reload_config = parse_bool_key(key, val, cfg->hot_reload_config);
            } else if (gp_str_ieq(key, "save_session_reports")) {
                cfg->save_session_reports = parse_bool_key(key, val, cfg->save_session_reports);
            } else if (gp_str_ieq(key, "power_plan_name") && val[0] != '\0') {
                copy_str_trunc(cfg->power_plan_name, sizeof(cfg->power_plan_name), val);
            } else if (gp_str_ieq(key, "throttle_priority")) {
                if (gp_str_ieq(val, "idle")) cfg->throttle_priority = GP_PRIO_IDLE;
                else if (gp_str_ieq(val, "below_normal")) cfg->throttle_priority = GP_PRIO_BELOW_NORMAL;
                else if (gp_str_ieq(val, "keep")) cfg->throttle_priority = GP_PRIO_KEEP;
                else fprintf(stderr, "[Config][WARN] Invalid throttle_priority '%s' (use keep|below_normal|idle).\n", val);
            } else if (gp_str_ieq(key, "throttle_mem_priority")) {
                if (gp_str_ieq(val, "very_low") || gp_str_ieq(val, "1")) cfg->throttle_mem_priority = GP_MEM_PRIO_VERY_LOW;
                else if (gp_str_ieq(val, "low") || gp_str_ieq(val, "2")) cfg->throttle_mem_priority = GP_MEM_PRIO_LOW;
                else if (gp_str_ieq(val, "below_normal") || gp_str_ieq(val, "4")) cfg->throttle_mem_priority = GP_MEM_PRIO_BELOW_NORMAL;
                else if (gp_str_ieq(val, "keep") || gp_str_ieq(val, "0")) cfg->throttle_mem_priority = GP_MEM_PRIO_KEEP;
                else fprintf(stderr, "[Config][WARN] Invalid throttle_mem_priority '%s'.\n", val);
            } else if (gp_str_ieq(key, "fallback_poll_ms")) {
                char *endp = NULL;
                long ms = strtol(val, &endp, 10);
                if (endp != val && *endp == '\0' && ms >= 250 && ms <= 10000) cfg->fallback_poll_ms = (uint32_t)ms;
                else fprintf(stderr, "[Config][WARN] Invalid fallback_poll_ms '%s' (expected 250..10000).\n", val);
            } else if (gp_str_ieq(key, "telemetry_interval_ms")) {
                char *endp = NULL;
                long ms = strtol(val, &endp, 10);
                if (endp != val && *endp == '\0' && ms >= 500 && ms <= 10000) cfg->telemetry_interval_ms = (uint32_t)ms;
                else fprintf(stderr, "[Config][WARN] Invalid telemetry_interval_ms '%s' (expected 500..10000).\n", val);
            } else if (gp_str_ieq(key, "stutter_threshold_ms")) {
                char *endp = NULL;
                long ms = strtol(val, &endp, 10);
                if (endp != val && *endp == '\0' && ms >= 10 && ms <= 200) cfg->stutter_threshold_ms = (uint32_t)ms;
                else fprintf(stderr, "[Config][WARN] Invalid stutter_threshold_ms '%s' (expected 10..200).\n", val);
            }
        }
    }
    return true;
}

static FILE *open_utf8_rb(const char *path) {
#ifdef _WIN32
    WCHAR wpath[1024];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 1024) <= 0) {
        return NULL;
    }
    return _wfopen(wpath, L"rb");
#else
    return fopen(path, "rb");
#endif
}

bool gp_config_load_file(gp_config_t *cfg, const char *path) {
    FILE *fp;
    long sz;
    char *buf;
    size_t nread;
    bool ok;

    if (!cfg || !path) return false;
    fp = open_utf8_rb(path);
    if (!fp) return false;

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    sz = ftell(fp);
    if (sz < 0 || sz > 1024 * 1024) {
        fclose(fp);
        return false;
    }
    rewind(fp);

    buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(fp);
        return false;
    }
    nread = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[nread] = '\0';

    ok = gp_config_parse_text(cfg, buf);
    free(buf);
    return ok;
}

void gp_state_init(gp_state_t *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
}

static bool state_has_game_pid(const gp_state_t *st, uint32_t pid) {
    size_t i;
    for (i = 0; i < st->active_game_count; i++) {
        if (st->active_games[i].pid == pid) return true;
    }
    return false;
}

gp_action_t gp_state_on_proc_start(gp_state_t *st, const gp_config_t *cfg,
                                   uint32_t pid, uint32_t self_pid, const char *proc_name) {
    const char *base;
    if (!st || !cfg || pid == 0 || pid == self_pid || !proc_name || proc_name[0] == '\0') {
        return GP_ACT_NONE;
    }
    base = gp_basename(proc_name);

    if (gp_is_watched_game(cfg, base)) {
        if (!state_has_game_pid(st, pid) && st->active_game_count < GP_MAX_ACTIVE_GAMES) {
            st->active_games[st->active_game_count].pid = pid;
            st->active_games[st->active_game_count].last_present_qpc = 0;
            copy_str_trunc(st->active_games[st->active_game_count].name, GP_MAX_NAME_LEN, base);
            st->active_game_count++;
            if (!st->boost_active) {
                st->boost_active = true;
                return GP_ACT_ENTER_BOOST;
            }
        }
        return GP_ACT_NONE;
    }

    if (st->boost_active && gp_is_throttle_target(cfg, base) && !gp_state_is_throttled(st, pid)) {
        return GP_ACT_THROTTLE_PID;
    }
    return GP_ACT_NONE;
}

gp_action_t gp_state_on_proc_stop(gp_state_t *st, uint32_t pid) {
    size_t i;
    if (!st || pid == 0) return GP_ACT_NONE;

    for (i = 0; i < st->throttled_count; i++) {
        if (st->throttled[i].pid == pid) {
            st->throttled[i] = st->throttled[st->throttled_count - 1];
            st->throttled_count--;
            break;
        }
    }

    for (i = 0; i < st->active_game_count; i++) {
        if (st->active_games[i].pid == pid) {
            st->active_games[i] = st->active_games[st->active_game_count - 1];
            st->active_game_count--;
            if (st->active_game_count == 0 && st->boost_active) {
                st->boost_active = false;
                return GP_ACT_EXIT_BOOST;
            }
            return GP_ACT_NONE;
        }
    }
    return GP_ACT_NONE;
}

bool gp_state_is_throttled(const gp_state_t *st, uint32_t pid) {
    size_t i;
    if (!st || pid == 0) return false;
    for (i = 0; i < st->throttled_count; i++) {
        if (st->throttled[i].pid == pid) return true;
    }
    return false;
}

bool gp_state_is_active_game_pid(const gp_state_t *st, uint32_t pid) {
    if (!st || pid == 0) return false;
    return state_has_game_pid(st, pid);
}

gp_game_entry_t *gp_state_find_game(gp_state_t *st, uint32_t pid) {
    size_t i;
    if (!st || pid == 0) return NULL;
    for (i = 0; i < st->active_game_count; i++) {
        if (st->active_games[i].pid == pid) return &st->active_games[i];
    }
    return NULL;
}

gp_action_t gp_state_prune_unwatched_games(gp_state_t *st, const gp_config_t *cfg) {
    size_t i = 0;
    if (!st || !cfg) return GP_ACT_NONE;
    while (i < st->active_game_count) {
        if (!gp_is_watched_game(cfg, st->active_games[i].name)) {
            st->active_games[i] = st->active_games[st->active_game_count - 1];
            st->active_game_count--;
        } else {
            i++;
        }
    }
    if (st->boost_active && st->active_game_count == 0) {
        st->boost_active = false;
        return GP_ACT_EXIT_BOOST;
    }
    return GP_ACT_NONE;
}

bool gp_state_record_throttled(gp_state_t *st, uint32_t pid, uint32_t orig_priority,
                               uint32_t orig_mem_priority, bool ecoqos_applied,
                               bool cpu_sets_pinned, const char *proc_name) {
    if (!st || pid == 0 || gp_state_is_throttled(st, pid)) return false;
    if (st->throttled_count >= GP_MAX_THROTTLED) return false;
    st->throttled[st->throttled_count].pid = pid;
    st->throttled[st->throttled_count].orig_priority = orig_priority;
    st->throttled[st->throttled_count].orig_mem_priority = orig_mem_priority;
    st->throttled[st->throttled_count].ecoqos_applied = ecoqos_applied;
    st->throttled[st->throttled_count].cpu_sets_pinned = cpu_sets_pinned;
    copy_str_trunc(st->throttled[st->throttled_count].name, GP_MAX_NAME_LEN, gp_basename(proc_name));
    st->throttled_count++;
    return true;
}

bool gp_state_remove_throttled(gp_state_t *st, uint32_t pid) {
    size_t i;
    if (!st || pid == 0) return false;
    for (i = 0; i < st->throttled_count; i++) {
        if (st->throttled[i].pid == pid) {
            st->throttled[i] = st->throttled[st->throttled_count - 1];
            st->throttled_count--;
            return true;
        }
    }
    return false;
}

void gp_state_clear_throttled(gp_state_t *st) {
    if (!st) return;
    st->throttled_count = 0;
}

void gp_session_reset(gp_session_stats_t *ss, const char *game_name, uint64_t now_ms, uint32_t free_ram_mb) {
    if (!ss) return;
    memset(ss, 0, sizeof(*ss));
    copy_str_trunc(ss->game_name, sizeof(ss->game_name), gp_basename(game_name));
    ss->start_ms = now_ms;
    ss->end_ms = now_ms;
    ss->start_free_ram_mb = free_ram_mb;
    ss->min_free_ram_mb = free_ram_mb;
}

void gp_session_record_sample(gp_session_stats_t *ss, const gp_gpu_sample_t *gpu,
                              uint32_t free_ram_mb, size_t throttled_count) {
    bool is_idle_sample;
    if (!ss) return;
    if (free_ram_mb > 0 && (ss->min_free_ram_mb == 0 || free_ram_mb < ss->min_free_ram_mb)) {
        ss->min_free_ram_mb = free_ram_mb;
    }
    if (throttled_count > ss->peak_throttled_count) {
        ss->peak_throttled_count = throttled_count;
    }

    if (!gpu || !gpu->valid) return;

    ss->gpu_samples++;
    ss->sum_temp_c += gpu->temp_c;
    if (gpu->temp_c > ss->max_temp_c) ss->max_temp_c = gpu->temp_c;

    ss->sum_power_mw += gpu->power_mw;
    if (gpu->power_mw > ss->max_power_mw) ss->max_power_mw = gpu->power_mw;
    if (gpu->power_limit_mw > 0) ss->power_limit_mw = gpu->power_limit_mw;

    /* Exclude GPU_IDLE (menus / alt-tab) from active clock floor and throttle ratio */
    is_idle_sample = ((gpu->throttle_mask & GP_THROTTLE_GPU_IDLE) != 0ULL) && (gpu->gpu_util_pct < 10u);
    if (!is_idle_sample) {
        ss->active_gpu_samples++;
        if (gpu->core_mhz > 0) {
            ss->sum_core_mhz += gpu->core_mhz;
            if (ss->min_core_mhz == 0 || gpu->core_mhz < ss->min_core_mhz) ss->min_core_mhz = gpu->core_mhz;
            if (gpu->core_mhz > ss->max_core_mhz) ss->max_core_mhz = gpu->core_mhz;
        }
        if ((gpu->throttle_mask & GP_THROTTLE_SW_POWER_CAP) != 0ULL) {
            ss->power_cap_hits++;
        }
        if ((gpu->throttle_mask & (GP_THROTTLE_SW_THERMAL | GP_THROTTLE_HW_THERMAL)) != 0ULL) {
            ss->thermal_hits++;
        }
        if ((gpu->throttle_mask & (GP_THROTTLE_HW_SLOWDOWN | GP_THROTTLE_HW_POWER_BRAKE)) != 0ULL) {
            ss->hw_slowdown_hits++;
        }
    }
}

static void append_token(char *out, size_t cap, const char *tok) {
    size_t cur;
    size_t tlen;
    if (!out || cap == 0 || !tok) return;
    cur = strlen(out);
    if (cur > 0 && cur + 2 < cap) {
        out[cur++] = ',';
        out[cur++] = ' ';
        out[cur] = '\0';
    }
    tlen = strlen(tok);
    if (cur + tlen >= cap) tlen = (cap - 1 > cur) ? (cap - 1 - cur) : 0;
    if (tlen > 0) {
        memcpy(out + cur, tok, tlen);
        out[cur + tlen] = '\0';
    }
}

void gp_format_throttle_mask(uint64_t mask, char *out, size_t cap) {
    if (!out || cap == 0) return;
    out[0] = '\0';
    if (mask == 0ULL) {
        copy_str_trunc(out, cap, "None (Unthrottled)");
        return;
    }
    if (mask & GP_THROTTLE_SW_POWER_CAP)   append_token(out, cap, "PowerCap");
    if (mask & GP_THROTTLE_SW_THERMAL)     append_token(out, cap, "SwThermal");
    if (mask & GP_THROTTLE_HW_THERMAL)     append_token(out, cap, "HwThermal");
    if (mask & GP_THROTTLE_HW_SLOWDOWN)    append_token(out, cap, "HwSlowdown");
    if (mask & GP_THROTTLE_HW_POWER_BRAKE) append_token(out, cap, "PowerBrake");
    if (mask & GP_THROTTLE_GPU_IDLE)       append_token(out, cap, "GpuIdle");
    if (mask & GP_THROTTLE_APP_CLOCKS)     append_token(out, cap, "AppClocks");
    if (out[0] == '\0') copy_str_trunc(out, cap, "Other");
}

const char *gp_session_verdict(const gp_session_stats_t *ss) {
    if (!ss) return "No telemetry recorded.";
    if (ss->gpu_samples > 0) {
        uint32_t denom = (ss->active_gpu_samples > 0) ? ss->active_gpu_samples : ss->gpu_samples;
        uint32_t therm_pct = (ss->thermal_hits * 100u) / denom;
        uint32_t pwr_pct   = (ss->power_cap_hits * 100u) / denom;

        if (ss->hw_slowdown_hits > 0 || therm_pct >= 10u) {
            return "Thermal/HW throttle detected -> Check cooling or lower Afterburner voltage curve.";
        }
        if (pwr_pct >= 35u) {
            return "Frequent PowerCap hits -> Undervolting curve (MSI Afterburner) can unlock higher steady clocks.";
        }
    }
    if (ss->hog_count > 0 && (ss->ft.stutter_cpu_hog > 0 || ss->hogs[0].peak_cpu_pct >= 8.0)) {
        return "Unthrottled background CPU hog detected -> Consider adding suspect process to [throttle].";
    }
    if (ss->min_free_ram_mb > 0 && ss->min_free_ram_mb < 1024u) {
        return "Free RAM dipped under 1 GB -> Consider adding memory-heavy apps to [throttle].";
    }
    if (ss->ft.total_frames >= 120ULL && ss->ft.stutter_count > 0) {
        double stutter_pct = (100.0 * (double)ss->ft.stutter_count) / (double)ss->ft.total_frames;
        if (stutter_pct >= 1.0) {
            return "Frametime spikes detected without GPU/RAM throttle -> Check shader compile or in-game cap.";
        }
    }
    if (ss->gpu_samples == 0 && ss->ft.total_frames == 0) {
        return "Session completed cleanly (no GPU/DXGI telemetry sampled).";
    }
    return "Healthy: steady frametimes and GPU clocks with minimal throttling.";
}

bool gp_is_valid_guid_str(const char *s) {
    size_t i;
    if (!s || strlen(s) != 36) return false;
    for (i = 0; i < 36; i++) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (s[i] != '-') return false;
        } else {
            if (!isxdigit((unsigned char)s[i])) return false;
        }
    }
    return true;
}

static void json_escape_str(const char *src, char *dst, size_t cap) {
    size_t j = 0;
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    for (; *src && j + 1 < cap; src++) {
        unsigned char c = (unsigned char)*src;
        if (c == '"' || c == '\\') {
            if (j + 2 >= cap) break;
            dst[j++] = '\\';
            dst[j++] = (char)c;
        } else if (c >= 0x20) {
            dst[j++] = (char)c;
        }
    }
    dst[j] = '\0';
}

size_t gp_session_format_json(const gp_session_stats_t *ss, const char *gpu_name, char *out, size_t cap) {
    char esc_game[GP_MAX_NAME_LEN * 2];
    char esc_gpu[192];
    uint64_t dur_sec;
    uint32_t denom;
    uint32_t avg_temp = 0;
    uint32_t avg_clk = 0;
    double avg_w = 0.0, max_w = 0.0, lim_w = 0.0, pwr_pct = 0.0, thm_pct = 0.0;
    gp_frametime_summary_t fts;
    size_t pos = 0;
    size_t i;
    int n;

    if (!ss || !out || cap == 0) return 0;
    out[0] = '\0';
    json_escape_str(ss->game_name[0] ? ss->game_name : "unknown", esc_game, sizeof(esc_game));
    json_escape_str((gpu_name && gpu_name[0]) ? gpu_name : "Unavailable", esc_gpu, sizeof(esc_gpu));
    dur_sec = (ss->end_ms > ss->start_ms) ? ((ss->end_ms - ss->start_ms) / 1000ULL) : 0ULL;

    if (ss->gpu_samples > 0) {
        denom    = (ss->active_gpu_samples > 0) ? ss->active_gpu_samples : ss->gpu_samples;
        avg_temp = (uint32_t)(ss->sum_temp_c / ss->gpu_samples);
        avg_clk  = (ss->active_gpu_samples > 0) ? (uint32_t)(ss->sum_core_mhz / ss->active_gpu_samples) : 0u;
        avg_w    = (double)(ss->sum_power_mw / ss->gpu_samples) / 1000.0;
        max_w    = (double)ss->max_power_mw / 1000.0;
        lim_w    = (double)ss->power_limit_mw / 1000.0;
        pwr_pct  = (100.0 * (double)ss->power_cap_hits) / (double)denom;
        thm_pct  = (100.0 * (double)ss->thermal_hits) / (double)denom;
    }

    memset(&fts, 0, sizeof(fts));
    gp_ft_compute_summary(&ss->ft, &fts);

    n = snprintf(out, cap,
        "{\n"
        "  \"version\": \"%s\",\n"
        "  \"game\": \"%s\",\n"
        "  \"duration_sec\": %llu,\n"
        "  \"peak_ecoqos_pids\": %zu,\n"
        "  \"ram_start_free_mb\": %u,\n"
        "  \"ram_min_free_mb\": %u,\n"
        "  \"frametime\": {\n"
        "    \"total_frames\": %llu,\n"
        "    \"avg_fps\": %.1f,\n"
        "    \"low_1_fps\": %.1f,\n"
        "    \"low_01_fps\": %.1f,\n"
        "    \"avg_ms\": %.2f,\n"
        "    \"p99_ms\": %.2f,\n"
        "    \"max_ms\": %.2f,\n"
        "    \"stutter_spikes\": %u,\n"
        "    \"stutter_causes\": {\n"
        "      \"gpu_thermal\": %u,\n"
        "      \"gpu_power_cap\": %u,\n"
        "      \"ram_low\": %u,\n"
        "      \"cpu_hog\": %u\n"
        "    }\n"
        "  },\n"
        "  \"gpu\": {\n"
        "    \"name\": \"%s\",\n"
        "    \"samples\": %u,\n"
        "    \"active_samples\": %u,\n"
        "    \"avg_temp_c\": %u,\n"
        "    \"max_temp_c\": %u,\n"
        "    \"avg_core_mhz\": %u,\n"
        "    \"min_core_mhz\": %u,\n"
        "    \"max_core_mhz\": %u,\n"
        "    \"avg_power_w\": %.1f,\n"
        "    \"max_power_w\": %.1f,\n"
        "    \"power_limit_w\": %.1f,\n"
        "    \"power_cap_pct\": %.1f,\n"
        "    \"thermal_pct\": %.1f,\n"
        "    \"hw_slowdown_hits\": %u\n"
        "  },\n"
        "  \"suspect_hogs\": [",
        GP_VERSION, esc_game, (unsigned long long)dur_sec, ss->peak_throttled_count,
        ss->start_free_ram_mb, ss->min_free_ram_mb,
        (unsigned long long)ss->ft.total_frames,
        fts.avg_fps, fts.low_1_fps, fts.low_01_fps, fts.avg_ms, fts.p99_ms, fts.max_ms,
        ss->ft.stutter_count,
        ss->ft.stutter_gpu_thermal, ss->ft.stutter_gpu_power, ss->ft.stutter_ram_low, ss->ft.stutter_cpu_hog,
        esc_gpu, ss->gpu_samples, ss->active_gpu_samples,
        avg_temp, ss->max_temp_c, avg_clk, ss->min_core_mhz, ss->max_core_mhz,
        avg_w, max_w, lim_w, pwr_pct, thm_pct, ss->hw_slowdown_hits);

    if (n < 0) { out[0] = '\0'; return 0; }
    pos = ((size_t)n >= cap) ? (cap - 1) : (size_t)n;

    for (i = 0; i < ss->hog_count && pos + 2 < cap; i++) {
        char esc_hog[GP_MAX_NAME_LEN * 2];
        json_escape_str(ss->hogs[i].name, esc_hog, sizeof(esc_hog));
        n = snprintf(out + pos, cap - pos,
                     "%s\n    {\"name\": \"%s\", \"peak_cpu_pct\": %.1f, \"hits\": %u, \"during_stutter\": %s}",
                     (i > 0) ? "," : "",
                     esc_hog, ss->hogs[i].peak_cpu_pct, ss->hogs[i].hits,
                     ss->hogs[i].during_stutter ? "true" : "false");
        if (n > 0) pos += ((size_t)n >= cap - pos) ? (cap - 1 - pos) : (size_t)n;
    }

    if (pos + 2 < cap) {
        char esc_verdict[256];
        json_escape_str(gp_session_verdict(ss), esc_verdict, sizeof(esc_verdict));
        n = snprintf(out + pos, cap - pos,
                     "%s],\n  \"verdict\": \"%s\"\n}\n",
                     (ss->hog_count > 0) ? "\n  " : "",
                     esc_verdict);
        if (n > 0) pos += ((size_t)n >= cap - pos) ? (cap - 1 - pos) : (size_t)n;
    }
    return pos;
}

static FILE *open_utf8_wb(const char *path) {
#ifdef _WIN32
    WCHAR wpath[1024];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 1024) <= 0) {
        return NULL;
    }
    return _wfopen(wpath, L"wb");
#else
    return fopen(path, "wb");
#endif
}

static size_t append_fmt(char *out, size_t cap, size_t pos, const char *s) {
    size_t len;
    if (!out || cap == 0 || pos + 1 >= cap || !s) return pos;
    len = strlen(s);
    if (pos + len >= cap) len = cap - 1 - pos;
    memcpy(out + pos, s, len);
    pos += len;
    out[pos] = '\0';
    return pos;
}

size_t gp_config_format_ini(const gp_config_t *cfg, char *out, size_t cap) {
    const char *prio_s = "below_normal";
    const char *mem_s  = "very_low";
    char hdr[1024];
    size_t pos = 0;
    size_t i;

    if (!cfg || !out || cap == 0) return 0;
    out[0] = '\0';

    if (cfg->throttle_priority == GP_PRIO_IDLE) prio_s = "idle";
    else if (cfg->throttle_priority == GP_PRIO_KEEP) prio_s = "keep";

    if (cfg->throttle_mem_priority == GP_MEM_PRIO_LOW) mem_s = "low";
    else if (cfg->throttle_mem_priority == GP_MEM_PRIO_BELOW_NORMAL) mem_s = "below_normal";
    else if (cfg->throttle_mem_priority == GP_MEM_PRIO_KEEP) mem_s = "keep";

    snprintf(hdr, sizeof(hdr),
        "# GamePulse v%s Configuration\n"
        "# Hard-protected: NVIDIA drivers, MSI Afterburner, RTSS, Steam, Anti-Cheat, Windows core\n\n"
        "[general]\n"
        "enable_ecoqos = %s\n"
        "enable_mem_priority = %s\n"
        "enable_cpu_sets = %s\n"
        "switch_power_plan = %s\n"
        "extreme_power_tweaks = %s\n"
        "enable_gpu_telemetry = %s\n"
        "enable_frametime_etw = %s\n"
        "enable_hog_detector = %s\n"
        "hot_reload_config = %s\n"
        "save_session_reports = %s\n"
        "throttle_priority = %s\n"
        "throttle_mem_priority = %s\n"
        "stutter_threshold_ms = %u\n"
        "power_plan_name = %s\n"
        "fallback_poll_ms = %u\n"
        "telemetry_interval_ms = %u\n\n"
        "[games]\n",
        GP_VERSION,
        cfg->enable_ecoqos ? "true" : "false",
        cfg->enable_mem_priority ? "true" : "false",
        cfg->enable_cpu_sets ? "true" : "false",
        cfg->switch_power_plan ? "true" : "false",
        cfg->extreme_power_tweaks ? "true" : "false",
        cfg->enable_gpu_telemetry ? "true" : "false",
        cfg->enable_frametime_etw ? "true" : "false",
        cfg->enable_hog_detector ? "true" : "false",
        cfg->hot_reload_config ? "true" : "false",
        cfg->save_session_reports ? "true" : "false",
        prio_s,
        mem_s,
        cfg->stutter_threshold_ms ? cfg->stutter_threshold_ms : 25u,
        cfg->power_plan_name[0] ? cfg->power_plan_name : "GamePulse-Performance",
        cfg->fallback_poll_ms ? cfg->fallback_poll_ms : 2000u,
        cfg->telemetry_interval_ms ? cfg->telemetry_interval_ms : 1000u);

    pos = append_fmt(out, cap, pos, hdr);
    for (i = 0; i < cfg->game_count; i++) {
        pos = append_fmt(out, cap, pos, cfg->games[i]);
        pos = append_fmt(out, cap, pos, "\n");
    }
    pos = append_fmt(out, cap, pos, "\n[throttle]\n");
    for (i = 0; i < cfg->throttle_count; i++) {
        pos = append_fmt(out, cap, pos, cfg->throttle_apps[i]);
        pos = append_fmt(out, cap, pos, "\n");
    }
    pos = append_fmt(out, cap, pos, "\n[protect]\n");
    for (i = 0; i < cfg->user_protect_count; i++) {
        pos = append_fmt(out, cap, pos, cfg->user_protect[i]);
        pos = append_fmt(out, cap, pos, "\n");
    }
    return pos;
}

static bool atomic_replace_utf8(const char *tmp_path, const char *dst_path) {
#ifdef _WIN32
    WCHAR wtmp[1024];
    WCHAR wdst[1024];
    if (MultiByteToWideChar(CP_UTF8, 0, tmp_path, -1, wtmp, 1024) > 0 &&
        MultiByteToWideChar(CP_UTF8, 0, dst_path, -1, wdst, 1024) > 0) {
        if (MoveFileExW(wtmp, wdst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            return true;
        }
        DeleteFileW(wtmp);
        return false;
    }
    return false;
#else
    if (rename(tmp_path, dst_path) == 0) return true;
    remove(tmp_path);
    return false;
#endif
}

bool gp_config_save_file(const gp_config_t *cfg, const char *path) {
    char *buf;
    char tmp_path[GP_MAX_PATH_UTF8];
    size_t len;
    FILE *fp;
    bool ok;

    if (!cfg || !path || path[0] == '\0') return false;
    if (strlen(path) + 5 >= sizeof(tmp_path)) return false;
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);

    buf = (char *)malloc(32768);
    if (!buf) return false;
    len = gp_config_format_ini(cfg, buf, 32768);
    if (len == 0) {
        free(buf);
        return false;
    }

    fp = open_utf8_wb(tmp_path);
    if (!fp) {
        free(buf);
        return false;
    }
    ok = (fwrite(buf, 1, len, fp) == len) && (fflush(fp) == 0);
    fclose(fp);
    free(buf);

    if (!ok) {
        remove(tmp_path);
        return false;
    }
    return atomic_replace_utf8(tmp_path, path);
}

/* ==================== CPU TOPOLOGY CLASSIFIER ==================== */
void gp_topology_analyze(const gp_cpu_set_entry_t *entries, size_t count, gp_cpu_topology_t *out) {
    uint8_t min_eff = 255u, max_eff = 0u;
    uint8_t min_llc = 255u, max_llc = 0u;
    size_t i;

    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!entries || count == 0) {
        out->kind = GP_TOPO_UNKNOWN;
        copy_str_trunc(out->summary, sizeof(out->summary), "Unknown CPU topology (CPU Sets unavailable)");
        return;
    }

    out->total_logical = (uint32_t)count;
    for (i = 0; i < count; i++) {
        if (entries[i].efficiency_class < min_eff) min_eff = entries[i].efficiency_class;
        if (entries[i].efficiency_class > max_eff) max_eff = entries[i].efficiency_class;
        if (entries[i].llc_index < min_llc) min_llc = entries[i].llc_index;
        if (entries[i].llc_index > max_llc) max_llc = entries[i].llc_index;
    }

    /* Priority 1: Intel Hybrid P-Core / E-Core (handles both 2-tier and 3-tier LP-E topologies) */
    if (min_eff < max_eff) {
        out->kind = GP_TOPO_HYBRID_ECORE;
        for (i = 0; i < count; i++) {
            if (entries[i].efficiency_class < max_eff) {
                if (out->bg_count < GP_MAX_CPU_SETS) {
                    out->bg_ids[out->bg_count++] = entries[i].id;
                }
            } else {
                out->primary_count++;
            }
        }
        snprintf(out->summary, sizeof(out->summary),
                 "Hybrid CPU (%u P-Threads / %zu E-Core IDs -> BG pinned to E-Cores)",
                 out->primary_count, out->bg_count);
        return;
    }

    /* Priority 2: AMD Multi-CCD / Asymmetric L3 Cache (multiple LLC domains) */
    if (min_llc < max_llc) {
        out->kind = GP_TOPO_MULTI_CCD;
        for (i = 0; i < count; i++) {
            if (entries[i].llc_index == max_llc) {
                if (out->bg_count < GP_MAX_CPU_SETS) {
                    out->bg_ids[out->bg_count++] = entries[i].id;
                }
            } else {
                out->primary_count++;
            }
        }
        snprintf(out->summary, sizeof(out->summary),
                 "Multi-CCD CPU (%u Primary / %zu Secondary-LLC IDs -> BG pinned to 2nd CCD)",
                 out->primary_count, out->bg_count);
        return;
    }

    /* Homogeneous single-LLC CPU: rely on EcoQoS without artificial core starvation */
    out->kind = GP_TOPO_HOMOGENEOUS;
    out->primary_count = (uint32_t)count;
    out->bg_count = 0;
    snprintf(out->summary, sizeof(out->summary),
             "Homogeneous CPU (%u logical threads, single LLC -> EcoQoS managed)",
             out->total_logical);
}

/* ==================== FRAMETIME HISTOGRAM & STUTTER ENGINE ==================== */
void gp_ft_reset(gp_frametime_stats_t *ft) {
    if (!ft) return;
    memset(ft, 0, sizeof(*ft));
}

bool gp_ft_record_ms(gp_frametime_stats_t *ft, double dt_ms, uint32_t stutter_threshold_ms) {
    uint32_t bucket;
    bool is_stutter = false;
    double thresh = (stutter_threshold_ms >= 10u) ? (double)stutter_threshold_ms : 25.0;

    if (!ft) return false;
    /* Filter duplicate Present bursts (<0.2ms) and loading/alt-tab pauses (>500ms) */
    if (dt_ms < 0.2 || dt_ms > 500.0) return false;

    bucket = (uint32_t)(dt_ms * 10.0 + 0.5);
    if (bucket >= GP_FT_HIST_BUCKETS) bucket = GP_FT_HIST_BUCKETS - 1u;

    ft->hist[bucket]++;
    ft->total_frames++;
    ft->sum_ms += dt_ms;
    if (dt_ms > ft->max_ms) ft->max_ms = dt_ms;

    if (ft->ema_ms <= 0.0) {
        ft->ema_ms = dt_ms;
    } else {
        /* Stutter = exceeds absolute floor AND significantly slower than running cadence */
        if (dt_ms >= thresh && dt_ms >= ft->ema_ms * 1.8) {
            ft->stutter_count++;
            is_stutter = true;
        }
        ft->ema_ms = ft->ema_ms * 0.95 + dt_ms * 0.05;
    }
    return is_stutter;
}

void gp_ft_attribute_stutter(gp_frametime_stats_t *ft, const gp_gpu_sample_t *last_gpu,
                             uint32_t free_ram_mb) {
    if (!ft) return;
    if (last_gpu && last_gpu->valid) {
        if ((last_gpu->throttle_mask & (GP_THROTTLE_SW_THERMAL | GP_THROTTLE_HW_THERMAL |
                                        GP_THROTTLE_HW_SLOWDOWN | GP_THROTTLE_HW_POWER_BRAKE)) != 0ULL) {
            ft->stutter_gpu_thermal++;
            return;
        }
        if ((last_gpu->throttle_mask & GP_THROTTLE_SW_POWER_CAP) != 0ULL) {
            ft->stutter_gpu_power++;
            return;
        }
    }
    if (free_ram_mb > 0 && free_ram_mb < 1024u) {
        ft->stutter_ram_low++;
    }
}

static double hist_worst_tail_avg_ms(const gp_frametime_stats_t *ft, uint64_t tail_frames, double *out_threshold_ms) {
    uint64_t remaining = tail_frames;
    double weighted_ms = 0.0;
    int i;

    if (remaining == 0) remaining = 1;
    for (i = GP_FT_HIST_BUCKETS - 1; i >= 0 && remaining > 0; i--) {
        uint32_t c = ft->hist[i];
        if (c == 0) continue;
        {
            uint64_t take = ((uint64_t)c < remaining) ? (uint64_t)c : remaining;
            double bucket_ms = ((double)i) / 10.0;
            if (bucket_ms < 0.1) bucket_ms = 0.1;
            weighted_ms += (double)take * bucket_ms;
            remaining -= take;
            if (remaining == 0 && out_threshold_ms) {
                *out_threshold_ms = bucket_ms;
            }
        }
    }
    return weighted_ms / (double)tail_frames;
}

bool gp_ft_compute_summary(const gp_frametime_stats_t *ft, gp_frametime_summary_t *out) {
    uint64_t n1, n01;
    double low1_ms, low01_ms, p99_ms = 0.0;

    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (!ft || ft->total_frames == 0 || ft->sum_ms <= 0.0) return false;

    out->valid   = true;
    out->avg_ms  = ft->sum_ms / (double)ft->total_frames;
    out->avg_fps = 1000.0 / out->avg_ms;
    out->max_ms  = ft->max_ms;

    n1  = ft->total_frames / 100ULL;
    if (n1 == 0) n1 = 1;
    n01 = ft->total_frames / 1000ULL;
    if (n01 == 0) n01 = 1;

    low1_ms  = hist_worst_tail_avg_ms(ft, n1, &p99_ms);
    low01_ms = hist_worst_tail_avg_ms(ft, n01, NULL);

    out->p99_ms     = p99_ms;
    out->low_1_fps  = (low1_ms > 0.0) ? (1000.0 / low1_ms) : 0.0;
    out->low_01_fps = (low01_ms > 0.0) ? (1000.0 / low01_ms) : 0.0;
    return true;
}

/* ==================== BACKGROUND CPU HOG TRACKER ==================== */
void gp_session_record_hog(gp_session_stats_t *ss, const char *proc_name,
                           double cpu_pct, bool during_stutter) {
    const char *base;
    size_t i;
    size_t min_idx = 0;

    if (!ss || !proc_name || proc_name[0] == '\0' || cpu_pct <= 0.0) return;
    base = gp_basename(proc_name);

    for (i = 0; i < ss->hog_count; i++) {
        if (gp_str_ieq(ss->hogs[i].name, base)) {
            ss->hogs[i].hits++;
            if (cpu_pct > ss->hogs[i].peak_cpu_pct) ss->hogs[i].peak_cpu_pct = cpu_pct;
            if (during_stutter) ss->hogs[i].during_stutter = true;
            return;
        }
    }

    if (ss->hog_count < GP_MAX_SUSPECT_HOGS) {
        size_t idx = ss->hog_count++;
        copy_str_trunc(ss->hogs[idx].name, GP_MAX_NAME_LEN, base);
        ss->hogs[idx].peak_cpu_pct = cpu_pct;
        ss->hogs[idx].hits = 1u;
        ss->hogs[idx].during_stutter = during_stutter;
        return;
    }

    /* Replace lowest peak entry if new culprit is heavier */
    for (i = 1; i < ss->hog_count; i++) {
        if (ss->hogs[i].peak_cpu_pct < ss->hogs[min_idx].peak_cpu_pct) min_idx = i;
    }
    if (cpu_pct > ss->hogs[min_idx].peak_cpu_pct) {
        copy_str_trunc(ss->hogs[min_idx].name, GP_MAX_NAME_LEN, base);
        ss->hogs[min_idx].peak_cpu_pct = cpu_pct;
        ss->hogs[min_idx].hits = 1u;
        ss->hogs[min_idx].during_stutter = during_stutter;
    }
}

/* ==================== CRASH-SAFE STATE SNAPSHOT ==================== */
size_t gp_snapshot_format(const gp_state_snapshot_t *snap, char *out, size_t cap) {
    size_t pos = 0;
    size_t i;
    char line[256];

    if (!snap || !out || cap == 0) return 0;
    out[0] = '\0';

    if (gp_is_valid_guid_str(snap->prev_power_guid)) {
        snprintf(line, sizeof(line), "prev_power_guid=%s\n", snap->prev_power_guid);
        pos = append_fmt(out, cap, pos, line);
    }
    for (i = 0; i < snap->throttled_count && i < GP_MAX_THROTTLED; i++) {
        const gp_throttled_entry_t *e = &snap->throttled[i];
        if (e->pid == 0 || e->name[0] == '\0') continue;
        snprintf(line, sizeof(line), "pid=%u,%u,%u,%u,%u,%s\n",
                 e->pid, e->orig_priority, e->orig_mem_priority,
                 e->ecoqos_applied ? 1u : 0u,
                 e->cpu_sets_pinned ? 1u : 0u,
                 e->name);
        pos = append_fmt(out, cap, pos, line);
    }
    return pos;
}

bool gp_snapshot_parse(gp_state_snapshot_t *snap, const char *text) {
    const char *p;
    bool any = false;

    if (!snap || !text) return false;
    memset(snap, 0, sizeof(*snap));

    p = text;
    while (*p) {
        char line[256];
        size_t len = 0;
        while (*p && *p != '\n' && *p != '\r') {
            if (len + 1 < sizeof(line)) line[len++] = *p;
            p++;
        }
        line[len] = '\0';
        while (*p == '\r' || *p == '\n') p++;
        trim_inplace(line);
        if (line[0] == '\0') continue;

        if (strncmp(line, "prev_power_guid=", 16) == 0) {
            const char *v = line + 16;
            if (gp_is_valid_guid_str(v)) {
                copy_str_trunc(snap->prev_power_guid, sizeof(snap->prev_power_guid), v);
                any = true;
            }
        } else if (strncmp(line, "pid=", 4) == 0 && snap->throttled_count < GP_MAX_THROTTLED) {
            unsigned long pid_v = 0, prio_v = 0, mem_v = 0, eco_v = 0, cpu_v = 0;
            int consumed = 0;
            if (sscanf(line + 4, "%lu,%lu,%lu,%lu,%lu,%n",
                       &pid_v, &prio_v, &mem_v, &eco_v, &cpu_v, &consumed) == 5 &&
                consumed > 0 && pid_v > 0) {
                const char *name = line + 4 + consumed;
                if (name[0] != '\0') {
                    gp_throttled_entry_t *e = &snap->throttled[snap->throttled_count++];
                    e->pid               = (uint32_t)pid_v;
                    e->orig_priority     = (uint32_t)prio_v;
                    e->orig_mem_priority = (uint32_t)mem_v;
                    e->ecoqos_applied    = (eco_v != 0);
                    e->cpu_sets_pinned   = (cpu_v != 0);
                    copy_str_trunc(e->name, sizeof(e->name), gp_basename(name));
                    any = true;
                }
            }
        }
    }
    return any;
}
