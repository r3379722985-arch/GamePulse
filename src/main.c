#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "core.h"
#include "nvml_diag.h"
#include "report_html.h"
#include "win32_sys.h"
#include "win32_tray.h"
#include "win32_ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GP_MAX_CPU_SNAP 1024

typedef struct {
    uint32_t pid;
    uint64_t cpu_100ns;
    char name[GP_MAX_NAME_LEN];
} cpu_snap_item_t;

typedef struct {
    cpu_snap_item_t items[GP_MAX_CPU_SNAP];
    size_t count;
    uint64_t wall_100ns;
} cpu_snap_t;

typedef struct {
    CRITICAL_SECTION lock;
    CRITICAL_SECTION cfg_io_lock;
    HANDLE wake_worker_event;

    gp_config_bundle_t bundle;
    gp_config_t cfg;
    gp_state_t state;
    gp_log_ring_t log_ring;
    uint32_t last_fg_pid;
    gp_cpu_topology_t topo;
    gp_session_stats_t session;
    gp_gpu_sample_t last_gpu;
    uint32_t last_free_ram_mb;
    uint64_t last_tl_frames;
    uint32_t last_tl_stutters;
    uint64_t last_tl_ms;

    volatile LONG stutter_probe_pending;
    volatile LONG boost_active_flag;

    char cfg_path[GP_MAX_PATH_UTF8];
    bool cfg_loaded_from_file;
    uint64_t cfg_mtime;
    uint32_t self_pid;
    uint32_t logical_cpus;
    bool dry_run;
    bool tray_mode;
    bool gui_visible;
    bool paused;
    char saved_power_guid[GP_MAX_GUID_STR];
    bool active_power_extreme;
    bool timer_res_boosted;
    bool afterburner_switched;
    uint32_t active_ab_game_profile;
    uint32_t saved_ab_idle_profile;
    char saved_ab_path[GP_MAX_PATH_UTF8];
} app_ctx_t;

static void sync_boost_flag_locked(app_ctx_t *ctx) {
    LONG active = (ctx->state.boost_active && !ctx->paused) ? 1 : 0;
    InterlockedExchange(&ctx->boost_active_flag, active);
    if (active && ctx->state.active_game_count > 0) {
        uint32_t pids[GP_MAX_ACTIVE_GAMES];
        size_t i, n = ctx->state.active_game_count;
        if (n > GP_MAX_ACTIVE_GAMES) n = GP_MAX_ACTIVE_GAMES;
        for (i = 0; i < n; i++) pids[i] = ctx->state.active_games[i].pid;
        gp_win32_set_tracked_game_pids(pids, n);
    } else {
        gp_win32_set_tracked_game_pids(NULL, 0);
    }
}


static void log_event_locked(app_ctx_t *ctx, uint8_t level, const char *fmt, ...) {
    char tbuf[12];
    char msg[GP_LOG_MSG_LEN];
    va_list ap;
    if (!ctx || !fmt) return;
    gp_win32_format_local_time(tbuf, sizeof(tbuf));
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    gp_log_push(&ctx->log_ring, level, tbuf, msg);
}

static bool is_app_focus_lifted_locked(const app_ctx_t *ctx, const char *name) {
    size_t i;
    if (!ctx || !name || name[0] == '\0') return false;
    for (i = 0; i < ctx->state.throttled_count; i++) {
        if (ctx->state.throttled[i].focus_lifted &&
            gp_str_ieq(ctx->state.throttled[i].name, name)) {
            return true;
        }
    }
    return false;
}

static void update_tray_tip_locked(const app_ctx_t *ctx) {
    char tip[128];
    int tstate = GP_TRAY_STATE_IDLE;
    if (!ctx->tray_mode) return;
    if (ctx->paused) {
        tstate = GP_TRAY_STATE_PAUSED;
        snprintf(tip, sizeof(tip), "GamePulse v%s - 已暂停", GP_VERSION);
    } else if (ctx->state.boost_active) {
        tstate = GP_TRAY_STATE_BOOST;
        snprintf(tip, sizeof(tip), "GamePulse v%s - 加速中 (%s | 已压制 %zu 个后台)",
                 GP_VERSION,
                 ctx->session.game_name[0] ? ctx->session.game_name : "游戏",
                 ctx->state.throttled_count);
    } else {
        tstate = GP_TRAY_STATE_IDLE;
        snprintf(tip, sizeof(tip), "GamePulse v%s - 待机中 (%s)",
                 GP_VERSION, gp_win32_is_etw_active() ? "ETW 0%% CPU" : "轮询模式");
    }
    gp_tray_update_status(tip, tstate);
}

static BOOL WINAPI console_ctrl_handler(DWORD ctrl_type) {
    switch (ctrl_type) {
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
    case CTRL_CLOSE_EVENT:
    case CTRL_SHUTDOWN_EVENT:
        printf("\n[GamePulse] Shutdown signal received, restoring system state...\n");
        fflush(stdout);
        gp_win32_request_stop();
        if (ctrl_type == CTRL_CLOSE_EVENT || ctrl_type == CTRL_SHUTDOWN_EVENT) {
            gp_win32_wait_cleanup_done(3000);
        }
        return TRUE;
    default:
        return FALSE;
    }
}


static void persist_state_snapshot_locked(const app_ctx_t *ctx) {
    gp_state_snapshot_t *snap;
    if (!ctx || ctx->dry_run) return;
    snap = (gp_state_snapshot_t *)calloc(1, sizeof(gp_state_snapshot_t));
    if (!snap) return;
    gp_state_build_snapshot(&ctx->state, ctx->saved_power_guid,
                            ctx->afterburner_switched ? ctx->saved_ab_idle_profile : 0u,
                            ctx->saved_ab_path, snap);
    if (!gp_win32_state_file_save(snap)) {
        fflush(stdout);
        fprintf(stderr, "  [State][WARN] Failed to persist crash-recovery snapshot (state.ini).\n");
    }
    free(snap);
}

static bool restore_from_snapshot(const gp_state_snapshot_t *snap, const char *tag) {
    gp_state_snapshot_t *rem = (gp_state_snapshot_t *)calloc(1, sizeof(gp_state_snapshot_t));
    size_t i, restored = 0, gone = 0, failed = 0;
    bool power_ok = true;

    if (!snap || !rem) {
        free(rem);
        return false;
    }

    if (snap->throttled_count > 0) {
        for (i = 0; i < snap->throttled_count; i++) {
            const gp_throttled_entry_t *e = &snap->throttled[i];
            gp_restore_res_t rr = gp_win32_restore_pid(
                e->pid, e->orig_priority, e->orig_mem_priority, e->orig_io_priority,
                e->ecoqos_applied, e->cpu_sets_pinned, e->io_prio_applied, e->name);
            if (rr == GP_RESTORE_OK) {
                restored++;
            } else if (rr == GP_RESTORE_GONE) {
                gone++;
            } else {
                failed++;
                if (rem->throttled_count < GP_MAX_THROTTLED) {
                    rem->throttled[rem->throttled_count++] = *e;
                }
                fflush(stdout);
                fprintf(stderr, "[%s][WARN] Failed to restore PID %u (%s)\n", tag, e->pid, e->name);
            }
        }
        printf("[%s] Background PIDs: restored %zu, exited %zu, failed %zu (of %zu).\n",
               tag, restored, gone, failed, snap->throttled_count);
    }

    if (gp_is_valid_guid_str(snap->prev_power_guid)) {
        if (gp_win32_set_power_guid(snap->prev_power_guid)) {
            char pname[128] = "";
            gp_win32_get_active_power_name(pname, sizeof(pname));
            printf("[%s] Restored power plan: %s (%s)\n", tag, pname, snap->prev_power_guid);
        } else {
            power_ok = false;
            snprintf(rem->prev_power_guid, sizeof(rem->prev_power_guid), "%s", snap->prev_power_guid);
            fflush(stdout);
            fprintf(stderr, "[%s][ERROR] Failed to restore power GUID %s; keeping state.ini.\n",
                    tag, snap->prev_power_guid);
        }
    }

    {
        bool ab_ok = true;
        if (snap->afterburner_idle_profile >= 1u && snap->afterburner_idle_profile <= 5u &&
            snap->afterburner_path[0] != '\0') {
            if (gp_win32_trigger_afterburner_profile(snap->afterburner_path, snap->afterburner_idle_profile)) {
                printf("[%s] Restored MSI Afterburner profile %u.\n", tag, snap->afterburner_idle_profile);
            } else {
                ab_ok = false;
                rem->afterburner_idle_profile = snap->afterburner_idle_profile;
                snprintf(rem->afterburner_path, sizeof(rem->afterburner_path), "%s", snap->afterburner_path);
                fflush(stdout);
                fprintf(stderr, "[%s][WARN] Failed to trigger MSI Afterburner profile %u; keeping state.ini.\n",
                        tag, snap->afterburner_idle_profile);
            }
        }
        if (!ab_ok) power_ok = false;
    }

    if (power_ok && failed == 0) {
        gp_win32_state_file_clear();
    } else {
        if (!gp_win32_state_file_save(rem)) {
            fflush(stdout);
            fprintf(stderr, "[%s][WARN] Failed to update pending state.ini snapshot.\n", tag);
        }
    }
    free(rem);
    return power_ok && failed == 0;
}

static void apply_throttle_single_locked(app_ctx_t *ctx, uint32_t pid, const char *name) {
    uint32_t orig_prio = 0;
    uint32_t orig_mem = 0;
    uint32_t orig_io = GP_IO_PRIO_NORMAL;
    bool ecoqos_applied = false;
    bool pinned = false;
    bool io_applied = false;
    const uint32_t *bg_ids = (ctx->cfg.enable_cpu_sets && ctx->topo.bg_count > 0) ? ctx->topo.bg_ids : NULL;
    size_t bg_cnt = (bg_ids != NULL) ? ctx->topo.bg_count : 0;

    if (gp_state_is_throttled(&ctx->state, pid)) return;
    if (ctx->dry_run) {
        printf("  [DryRun][Throttle] PID %-6u (%s) [EcoQoS=%s, MemPrio=%u, IoPrio=%s, CpuSets=%zu]\n",
               pid, name, ctx->cfg.enable_ecoqos ? "ON" : "OFF",
               ctx->cfg.enable_mem_priority ? ctx->cfg.throttle_mem_priority : 0u,
               (ctx->cfg.enable_io_priority && ctx->cfg.throttle_io_priority <= GP_IO_PRIO_LOW)
                   ? (gp_win32_can_throttle_io_prio() ? "ON" : "OFF (Requires Admin)")
                   : "OFF",
               bg_cnt);
        return;
    }
    if (gp_win32_throttle_pid(pid, ctx->cfg.enable_ecoqos, ctx->cfg.throttle_priority,
                              ctx->cfg.enable_mem_priority, ctx->cfg.throttle_mem_priority,
                              ctx->cfg.enable_io_priority, ctx->cfg.throttle_io_priority,
                              bg_ids, bg_cnt, &orig_prio, &orig_mem, &orig_io,
                              &ecoqos_applied, &pinned, &io_applied)) {
        gp_state_record_throttled(&ctx->state, pid, orig_prio, orig_mem, orig_io,
                                  ecoqos_applied, pinned, io_applied, name);
    }
}

static void throttle_existing_cb(uint32_t pid, const char *name, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    if (pid == ctx->self_pid) return;
    if (gp_is_throttle_target(&ctx->cfg, name)) {
        apply_throttle_single_locked(ctx, pid, name);
    }
}

typedef struct {
    gp_session_stats_t *ss;
    bool save_json;
    bool save_html;
} pending_report_t;

static void capture_pending_report_locked(const app_ctx_t *ctx, pending_report_t *out_pr) {
    if (!ctx || !out_pr || ctx->dry_run) return;
    if (out_pr->ss) {
        free(out_pr->ss);
        out_pr->ss = NULL;
    }
    out_pr->ss = (gp_session_stats_t *)malloc(sizeof(gp_session_stats_t));
    if (!out_pr->ss) return;
    *out_pr->ss = ctx->session;
    out_pr->save_json = ctx->cfg.save_session_reports;
    out_pr->save_html = ctx->cfg.save_html_reports;
}

static void print_and_save_session_report(const gp_session_stats_t *ss, bool save_json, bool save_html) {
    uint64_t dur_sec = (ss->end_ms > ss->start_ms) ? ((ss->end_ms - ss->start_ms) / 1000ULL) : 0ULL;
    unsigned long mins = (unsigned long)(dur_sec / 60ULL);
    unsigned long secs = (unsigned long)(dur_sec % 60ULL);
    gp_frametime_summary_t fts;
    size_t i;

    if (dur_sec < 5ULL && ss->gpu_samples == 0 && ss->ft.total_frames == 0 && ss->hog_count == 0) {
        printf("  [Report] Session too short (%llu s, no telemetry sampled); report skipped.\n",
               (unsigned long long)dur_sec);
        return;
    }

    printf("  -------------------- Session Telemetry Report --------------------\n");
    printf("  Game / Duration : %s (%lu m %02lu s) | Peak Throttled PIDs: %zu\n",
           ss->game_name[0] ? ss->game_name : "Unknown", mins, secs, ss->peak_throttled_count);
    printf("  RAM Available   : Start %u MB | Min %u MB\n",
           ss->start_free_ram_mb, ss->min_free_ram_mb);

    if (gp_ft_compute_summary(&ss->ft, &fts)) {
        printf("  Frametime / FPS : Avg %.1f FPS (%.2f ms) | 1%% Low %.1f | 0.1%% Low %.1f | P99 %.1f ms\n",
               fts.avg_fps, fts.avg_ms, fts.low_1_fps, fts.low_01_fps, fts.p99_ms);
        if (ss->ft.stutter_count > 0) {
            printf("  Stutter Spikes  : %u total (GPU Thermal %u | PowerCap %u | PageFault %u | RAM Low %u | CPU Hog %u)\n",
                   ss->ft.stutter_count, ss->ft.stutter_gpu_thermal, ss->ft.stutter_gpu_power,
                   ss->ft.stutter_page_faults, ss->ft.stutter_ram_low, ss->ft.stutter_cpu_hog);
        }
    }

    if (ss->gpu_samples > 0) {
        uint32_t denom    = (ss->active_gpu_samples > 0) ? ss->active_gpu_samples : ss->gpu_samples;
        uint32_t avg_temp = (uint32_t)(ss->sum_temp_c / ss->gpu_samples);
        uint32_t avg_clk  = (ss->active_gpu_samples > 0) ? (uint32_t)(ss->sum_core_mhz / ss->active_gpu_samples) : 0u;
        double avg_w      = (double)(ss->sum_power_mw / ss->gpu_samples) / 1000.0;
        double max_w      = (double)ss->max_power_mw / 1000.0;
        double lim_w      = (double)ss->power_limit_mw / 1000.0;
        double pwr_pct    = (100.0 * (double)ss->power_cap_hits) / (double)denom;
        double thm_pct    = (100.0 * (double)ss->thermal_hits) / (double)denom;

        printf("  GPU Temp / Clock: Avg %u C (Peak %u C) | Active Core Avg %u MHz (Min %u / Max %u)\n",
               avg_temp, ss->max_temp_c, avg_clk, ss->min_core_mhz, ss->max_core_mhz);
        if (ss->max_power_mw > 0u || ss->power_limit_mw > 0u) {
            printf("  GPU Power       : Avg %.1f W / Peak %.1f W (Limit %.1f W)\n", avg_w, max_w, lim_w);
        }
        printf("  Throttle Hits   : PowerCap %.1f%% | Thermal %.1f%% | HW Slowdown %u/%u active samples\n",
               pwr_pct, thm_pct, ss->hw_slowdown_hits, denom);
    }

    if (ss->hog_count > 0) {
        printf("  Suspect BG Hogs : ");
        for (i = 0; i < ss->hog_count; i++) {
            printf("%s%s (%.1f%% CPU%s)",
                   (i > 0) ? ", " : "",
                   ss->hogs[i].name, ss->hogs[i].peak_cpu_pct,
                   ss->hogs[i].during_stutter ? " @stutter" : "");
        }
        printf("\n");
    }

    printf("  Verdict         : %s\n", gp_session_verdict(ss));

    if ((save_json || save_html) && dur_sec >= 5ULL) {
        char json_buf[4096];
        char *html_buf = NULL;
        char gpu_name[96] = "Unavailable";
        char saved_json[GP_MAX_PATH_UTF8] = "";
        char saved_html[GP_MAX_PATH_UTF8] = "";
        const char *jptr = NULL;
        const char *hptr = NULL;

        gp_nvml_get_gpu_name(gpu_name, sizeof(gpu_name));
        if (save_json &&
            gp_session_format_json(ss, gpu_name, json_buf, sizeof(json_buf)) > 0) {
            jptr = json_buf;
        }
        if (save_html) {
            html_buf = (char *)malloc(131072);
            if (html_buf && gp_session_format_html(ss, gpu_name, html_buf, 131072) > 0) {
                hptr = html_buf;
            }
        }
        if (gp_win32_save_session_report(ss->game_name, jptr, hptr,
                                         saved_json, sizeof(saved_json),
                                         saved_html, sizeof(saved_html))) {
            if (saved_json[0]) printf("  Report (JSON)   : %s\n", saved_json);
            if (saved_html[0]) printf("  Report (HTML)   : %s\n", saved_html);
        }
        free(html_buf);
    }
    printf("  ------------------------------------------------------------------\n");
    fflush(stdout);
}

static void flush_pending_report(pending_report_t *pr) {
    if (!pr || !pr->ss) return;
    print_and_save_session_report(pr->ss, pr->save_json, pr->save_html);
    free(pr->ss);
    pr->ss = NULL;
}

static void enter_boost_locked(app_ctx_t *ctx, const char *trigger_game, uint32_t trigger_pid) {
    uint32_t free_ram = gp_win32_get_free_ram_mb(NULL);
    uint64_t now_ms = gp_win32_now_ms();
    bool on_ac = gp_win32_is_on_ac_power();

    gp_config_resolve_for_game(&ctx->bundle, trigger_game, &ctx->cfg);
    gp_session_reset(&ctx->session, trigger_game, now_ms, free_ram);
    memset(&ctx->last_gpu, 0, sizeof(ctx->last_gpu));
    ctx->last_free_ram_mb = free_ram;
    {
        gp_game_entry_t *ge = gp_state_find_game(&ctx->state, trigger_pid);
        if (ge) ge->last_page_faults = gp_win32_query_page_faults(trigger_pid);
    }
    ctx->last_fg_pid = 0u;
    ctx->last_tl_frames = 0;
    ctx->last_tl_stutters = 0;
    ctx->last_tl_ms = now_ms;
    InterlockedExchange(&ctx->stutter_probe_pending, 0);

    printf("[+] Game detected: %s (PID %u) -> Entering Boost Mode (%s Power)\n",
           trigger_game, trigger_pid, on_ac ? "AC" : "Battery");
    log_event_locked(ctx, GP_LOG_BOOST, "检测到游戏 %s (PID %u)，进入游戏加速模式", trigger_game, trigger_pid);

    if (!ctx->dry_run && ctx->cfg.enable_high_res_timer) {
        uint32_t period_100ns = 0u;
        if (gp_win32_set_high_res_timer(true, &period_100ns)) {
            ctx->timer_res_boosted = true;
            printf("  [Timer] High-resolution timer active (%.2f ms tick).\n",
                   (double)period_100ns / 10000.0);
            log_event_locked(ctx, GP_LOG_INFO, "已开启高精度系统时钟 (%.2f ms)", (double)period_100ns / 10000.0);
        }
    }

    if (ctx->cfg.switch_power_plan) {
        if (ctx->cfg.only_boost_power_on_ac && !on_ac) {
            printf("  [Power] On battery -> skipping High Performance power switch (only_boost_power_on_ac=true).\n");
        } else if (ctx->dry_run) {
            printf("  [DryRun][Power] Would switch to %s (extreme=%s)\n",
                   ctx->cfg.power_plan_name, ctx->cfg.extreme_power_tweaks ? "true" : "false");
        } else {
            char prev_guid[GP_MAX_GUID_STR] = "";
            if (gp_win32_activate_game_power(&ctx->cfg, prev_guid, sizeof(prev_guid))) {
                char active_name[128] = "";
                if (ctx->saved_power_guid[0] == '\0' && prev_guid[0] != '\0') {
                    snprintf(ctx->saved_power_guid, sizeof(ctx->saved_power_guid), "%s", prev_guid);
                    persist_state_snapshot_locked(ctx);
                }
                ctx->active_power_extreme = ctx->cfg.extreme_power_tweaks;
                gp_win32_get_active_power_name(active_name, sizeof(active_name));
                printf("  [Power] Switched to: %s (rollback GUID: %s)\n",
                       active_name, ctx->saved_power_guid);
                log_event_locked(ctx, GP_LOG_INFO, "电源方案已切换至 %s", active_name);
            } else {
                printf("  [Power] Warning: failed to switch power plan.\n");
            }
        }
    }

    if (!ctx->dry_run && ctx->cfg.afterburner_game_profile >= 1u && ctx->cfg.afterburner_game_profile <= 5u) {
        if (gp_win32_trigger_afterburner_profile(ctx->cfg.afterburner_path, ctx->cfg.afterburner_game_profile)) {
            ctx->afterburner_switched = true;
            ctx->active_ab_game_profile = ctx->cfg.afterburner_game_profile;
            ctx->saved_ab_idle_profile = ctx->cfg.afterburner_idle_profile;
            snprintf(ctx->saved_ab_path, sizeof(ctx->saved_ab_path), "%s", ctx->cfg.afterburner_path);
            printf("  [Afterburner] Triggered game profile %u.\n", ctx->cfg.afterburner_game_profile);
            log_event_locked(ctx, GP_LOG_INFO, "小飞机已切换至游戏档位 %u", ctx->cfg.afterburner_game_profile);
        } else {
            printf("  [Afterburner] Warning: could not invoke %s (profile %u).\n",
                   ctx->cfg.afterburner_path, ctx->cfg.afterburner_game_profile);
        }
    }

    gp_win32_enum_processes(throttle_existing_cb, ctx);
    ctx->session.peak_throttled_count = ctx->state.throttled_count;
    if (!ctx->dry_run) {
        persist_state_snapshot_locked(ctx);
        log_event_locked(ctx, GP_LOG_BOOST, "已无损压制 %zu 个后台进程 (EcoQoS=%s | 内存=%s | 磁盘=%s)",
                         ctx->state.throttled_count,
                         ctx->cfg.enable_ecoqos ? "开" : "关",
                         ctx->cfg.enable_mem_priority ? "开" : "关",
                         (ctx->cfg.enable_io_priority && gp_win32_can_throttle_io_prio()) ? "开" : "关");
        printf("  [Throttle] Applied to %zu background PID(s) [EcoQoS=%s | MemPrio=%s | IoPrio=%s | CpuSets=%s]\n",
               ctx->state.throttled_count,
               ctx->cfg.enable_ecoqos ? "ON" : "OFF",
               ctx->cfg.enable_mem_priority ? "ON" : "OFF",
               (ctx->cfg.enable_io_priority && ctx->cfg.throttle_io_priority <= GP_IO_PRIO_LOW)
                   ? (gp_win32_can_throttle_io_prio() ? "ON" : "OFF (Requires Admin)")
                   : "OFF",
               (ctx->cfg.enable_cpu_sets && ctx->topo.bg_count > 0) ? "Pinned" : "Auto");
        if (ctx->cfg.enable_frametime_etw) {
            if (gp_win32_set_dxgi_trace(true)) {
                printf("  [ETW/DXGI] Zero-injection frametime capture armed.\n");
            }
        }
    }
    sync_boost_flag_locked(ctx);
    update_tray_tip_locked(ctx);
    if (ctx->wake_worker_event) SetEvent(ctx->wake_worker_event);
    fflush(stdout);
}

static void exit_boost_locked(app_ctx_t *ctx, bool print_report, pending_report_t *out_pr) {
    size_t i;
    size_t restored = 0;
    size_t gone = 0;
    size_t failed = 0;

    ctx->session.end_ms = gp_win32_now_ms();
    if (!ctx->dry_run) {
        gp_win32_set_dxgi_trace(false);
        if (ctx->timer_res_boosted) {
            if (gp_win32_set_high_res_timer(false, NULL)) {
                printf("  [Timer] Restored default system timer resolution.\n");
                log_event_locked(ctx, GP_LOG_INFO, "系统时钟精度已恢复默认");
            }
            ctx->timer_res_boosted = false;
        }
    }
    printf("[-] Restoring Daily Mode...\n");

    {
        gp_state_snapshot_t *rem = ctx->dry_run ? NULL : (gp_state_snapshot_t *)calloc(1, sizeof(gp_state_snapshot_t));
        for (i = 0; i < ctx->state.throttled_count; i++) {
            if (!ctx->dry_run) {
                if (ctx->state.throttled[i].focus_lifted) {
                    restored++;
                    continue;
                }
                gp_restore_res_t rr = gp_win32_restore_pid(
                    ctx->state.throttled[i].pid,
                    ctx->state.throttled[i].orig_priority,
                    ctx->state.throttled[i].orig_mem_priority,
                    ctx->state.throttled[i].orig_io_priority,
                    ctx->state.throttled[i].ecoqos_applied,
                    ctx->state.throttled[i].cpu_sets_pinned,
                    ctx->state.throttled[i].io_prio_applied,
                    ctx->state.throttled[i].name);
                if (rr == GP_RESTORE_OK) {
                    restored++;
                } else if (rr == GP_RESTORE_GONE) {
                    gone++;
                } else {
                    failed++;
                    if (rem && rem->throttled_count < GP_MAX_THROTTLED) {
                        rem->throttled[rem->throttled_count++] = ctx->state.throttled[i];
                    }
                    fflush(stdout);
                    fprintf(stderr, "  [Throttle][WARN] Failed to fully restore PID %u (%s)\n",
                            ctx->state.throttled[i].pid, ctx->state.throttled[i].name);
                }
            }
        }
        if (!ctx->dry_run) {
            printf("  [Throttle] Restored %zu, Exited %zu, Failed %zu (of %zu tracked PID(s)).\n",
                   restored, gone, failed, ctx->state.throttled_count);
            log_event_locked(ctx, (failed > 0) ? GP_LOG_WARN : GP_LOG_INFO,
                             "游戏退出，已还原 %zu 个后台进程 (已自行退出 %zu，失败 %zu)",
                             restored, gone, failed);
        }
        gp_state_clear_throttled(&ctx->state);

        if (!ctx->dry_run && ctx->saved_power_guid[0] != '\0') {
            if (gp_win32_set_power_guid(ctx->saved_power_guid)) {
                char name[128] = "";
                gp_win32_get_active_power_name(name, sizeof(name));
                printf("  [Power] Restored to: %s\n", name);
                log_event_locked(ctx, GP_LOG_INFO, "电源方案已恢复为 %s", name);
                ctx->saved_power_guid[0] = '\0';
            } else {
                if (rem) snprintf(rem->prev_power_guid, sizeof(rem->prev_power_guid), "%s", ctx->saved_power_guid);
                fflush(stdout);
                fprintf(stderr, "  [Power][ERROR] Failed to restore power GUID %s; keeping state.ini for --restore.\n",
                        ctx->saved_power_guid);
            }
        }

        if (!ctx->dry_run && ctx->afterburner_switched) {
            if (ctx->saved_ab_idle_profile >= 1u && ctx->saved_ab_idle_profile <= 5u) {
                if (gp_win32_trigger_afterburner_profile(ctx->saved_ab_path, ctx->saved_ab_idle_profile)) {
                    printf("  [Afterburner] Restored idle profile %u.\n", ctx->saved_ab_idle_profile);
                    log_event_locked(ctx, GP_LOG_INFO, "小飞机已恢复至日常档位 %u", ctx->saved_ab_idle_profile);
                } else {
                    if (rem) {
                        rem->afterburner_idle_profile = ctx->saved_ab_idle_profile;
                        snprintf(rem->afterburner_path, sizeof(rem->afterburner_path), "%s", ctx->saved_ab_path);
                    }
                    fflush(stdout);
                    fprintf(stderr, "  [Afterburner][WARN] Failed to restore idle profile %u; keeping state.ini.\n",
                            ctx->saved_ab_idle_profile);
                }
            }
            ctx->afterburner_switched = false;
            ctx->active_ab_game_profile = 0;
            ctx->saved_ab_idle_profile = 0;
        }

        if (!ctx->dry_run) {
            if (rem && (rem->prev_power_guid[0] != '\0' || rem->throttled_count > 0 ||
                        rem->afterburner_idle_profile != 0u)) {
                if (!gp_win32_state_file_save(rem)) {
                    fflush(stdout);
                    fprintf(stderr, "  [State][WARN] Failed to persist pending state.ini snapshot.\n");
                }
            } else {
                gp_win32_state_file_clear();
            }
        }
        free(rem);
    }

    if (!ctx->dry_run && print_report && out_pr) {
        capture_pending_report_locked(ctx, out_pr);
    }
    ctx->cfg = ctx->bundle.base_cfg;
    sync_boost_flag_locked(ctx);
    update_tray_tip_locked(ctx);
    if (ctx->wake_worker_event) SetEvent(ctx->wake_worker_event);
    fflush(stdout);
}

static void scan_games_locked_cb(uint32_t pid, const char *name, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    gp_action_t act;
    if (ctx->paused || pid == ctx->self_pid) return;
    if (!gp_is_watched_game(&ctx->cfg, name)) return;
    act = gp_state_on_proc_start(&ctx->state, &ctx->cfg, pid, ctx->self_pid, name);
    if (act == GP_ACT_ENTER_BOOST) {
        enter_boost_locked(ctx, name, pid);
    } else if (ctx->state.boost_active && gp_state_is_active_game_pid(&ctx->state, pid)) {
        sync_boost_flag_locked(ctx);
    }
}

static void sync_active_game_session_locked(app_ctx_t *ctx, const char *reason, pending_report_t *out_pr) {
    const char *cur_game;
    if (!ctx || !ctx->state.boost_active || ctx->state.active_game_count == 0u) return;
    cur_game = ctx->state.active_games[0].name;
    if (!gp_str_ieq(ctx->session.game_name, cur_game)) {
        uint64_t now_ms = gp_win32_now_ms();
        uint32_t free_ram = gp_win32_get_free_ram_mb(NULL);
        printf("  [%s] Active game switched: %s -> %s (PID %u) [splitting session]\n",
               reason ? reason : "Session",
               ctx->session.game_name[0] ? ctx->session.game_name : "none",
               cur_game, ctx->state.active_games[0].pid);
        log_event_locked(ctx, GP_LOG_BOOST, "主游戏切换：%s -> %s，已自动拆分战报并重载独立配置",
                         ctx->session.game_name[0] ? ctx->session.game_name : "旧游戏", cur_game);
        ctx->session.end_ms = now_ms;
        if (out_pr) capture_pending_report_locked(ctx, out_pr);
        gp_session_reset(&ctx->session, cur_game, now_ms, free_ram);
        ctx->session.peak_throttled_count = ctx->state.throttled_count;
        ctx->last_tl_frames = 0;
        ctx->last_tl_stutters = 0;
        ctx->last_tl_ms = now_ms;
        ctx->state.active_games[0].last_page_faults = gp_win32_query_page_faults(ctx->state.active_games[0].pid);
        ctx->state.active_games[0].primary_swapchain = 0ULL;
        ctx->state.active_games[0].last_present_qpc = 0ULL;
        ctx->state.active_games[0].recent_pf_delta = 0u;
    }
    gp_config_resolve_for_game(&ctx->bundle, cur_game, &ctx->cfg);
    sync_boost_flag_locked(ctx);
    update_tray_tip_locked(ctx);
}

static void reconcile_after_hot_reload_locked(app_ctx_t *ctx, pending_report_t *out_pr) {
    size_t i = 0;
    const uint32_t *bg_ids;
    size_t bg_cnt;
    if (ctx->paused || ctx->dry_run) return;

    /* 1. Sync active_games[] with updated [games] list:
          scan newly added running games BEFORE pruning removed ones so switching
          [games] between two running games keeps Boost active without bounce. */
    gp_win32_enum_processes(scan_games_locked_cb, ctx);
    if (gp_state_prune_unwatched_games(&ctx->state, &ctx->cfg) == GP_ACT_EXIT_BOOST) {
        printf("  [Config] Active game removed from [games] -> exiting Boost Mode.\n");
        exit_boost_locked(ctx, false, NULL);
        ctx->cfg = ctx->bundle.base_cfg;
    } else if (ctx->state.boost_active && ctx->state.active_game_count > 0) {
        sync_active_game_session_locked(ctx, "Config", out_pr);
    }

    if (!ctx->state.boost_active) {
        update_tray_tip_locked(ctx);
        return;
    }

    bg_ids = (ctx->cfg.enable_cpu_sets && ctx->topo.bg_count > 0) ? ctx->topo.bg_ids : NULL;
    bg_cnt = (bg_ids != NULL) ? ctx->topo.bg_count : 0;
    gp_win32_set_dxgi_trace(ctx->cfg.enable_frametime_etw);

    if (ctx->cfg.enable_high_res_timer && !ctx->timer_res_boosted) {
        uint32_t period_100ns = 0u;
        if (gp_win32_set_high_res_timer(true, &period_100ns)) {
            ctx->timer_res_boosted = true;
            printf("  [Config] High-resolution timer enabled (%.2f ms tick).\n",
                   (double)period_100ns / 10000.0);
        }
    } else if (!ctx->cfg.enable_high_res_timer && ctx->timer_res_boosted) {
        if (gp_win32_set_high_res_timer(false, NULL)) {
            printf("  [Config] High-resolution timer restored to default.\n");
        }
        ctx->timer_res_boosted = false;
    }

    {
        bool want_power_boost = ctx->cfg.switch_power_plan &&
                                (!ctx->cfg.only_boost_power_on_ac || gp_win32_is_on_ac_power());
        if (!want_power_boost && ctx->saved_power_guid[0] != '\0') {
            if (gp_win32_set_power_guid(ctx->saved_power_guid)) {
                char pname[128] = "";
                gp_win32_get_active_power_name(pname, sizeof(pname));
                printf("  [Config] Immediately restored power plan to: %s\n", pname);
                ctx->saved_power_guid[0] = '\0';
            } else {
                fflush(stdout);
                fprintf(stderr, "  [Config][WARN] Failed to restore power GUID %s; will retry on exit.\n",
                        ctx->saved_power_guid);
            }
        } else if (want_power_boost && ctx->saved_power_guid[0] == '\0') {
            char prev_guid[GP_MAX_GUID_STR] = "";
            if (gp_win32_activate_game_power(&ctx->cfg, prev_guid, sizeof(prev_guid))) {
                char pname[128] = "";
                if (prev_guid[0] != '\0') {
                    snprintf(ctx->saved_power_guid, sizeof(ctx->saved_power_guid), "%s", prev_guid);
                }
                ctx->active_power_extreme = ctx->cfg.extreme_power_tweaks;
                gp_win32_get_active_power_name(pname, sizeof(pname));
                printf("  [Config] Switched power plan to: %s (rollback GUID: %s)\n",
                       pname, ctx->saved_power_guid);
                log_event_locked(ctx, GP_LOG_INFO, "电源方案已切换至 %s", pname);
            }
        } else if (want_power_boost && ctx->saved_power_guid[0] != '\0' &&
                   ctx->active_power_extreme != ctx->cfg.extreme_power_tweaks) {
            if (gp_win32_activate_game_power(&ctx->cfg, NULL, 0)) {
                char pname[128] = "";
                ctx->active_power_extreme = ctx->cfg.extreme_power_tweaks;
                gp_win32_get_active_power_name(pname, sizeof(pname));
                printf("  [Config] Re-applied power plan (%s, extreme=%s)\n",
                       pname, ctx->cfg.extreme_power_tweaks ? "true" : "false");
                log_event_locked(ctx, GP_LOG_INFO, "电源策略已即时更新为 %s (%s)",
                                 pname, ctx->cfg.extreme_power_tweaks ? "极限模式" : "标准高性能");
            }
        }
    }

    /* Hot-reload MSI Afterburner game profile changes */
    if (ctx->cfg.afterburner_game_profile >= 1u && ctx->cfg.afterburner_game_profile <= 5u) {
        if (ctx->cfg.afterburner_game_profile != ctx->active_ab_game_profile) {
            if (gp_win32_trigger_afterburner_profile(ctx->cfg.afterburner_path, ctx->cfg.afterburner_game_profile)) {
                if (!ctx->afterburner_switched) {
                    ctx->saved_ab_idle_profile = ctx->cfg.afterburner_idle_profile;
                    snprintf(ctx->saved_ab_path, sizeof(ctx->saved_ab_path), "%s", ctx->cfg.afterburner_path);
                } else if (ctx->cfg.afterburner_idle_profile >= 1u && ctx->cfg.afterburner_idle_profile <= 5u) {
                    /* Keep previous idle profile if hot-reload sets idle=0 so exit still restores cleanly */
                    ctx->saved_ab_idle_profile = ctx->cfg.afterburner_idle_profile;
                    snprintf(ctx->saved_ab_path, sizeof(ctx->saved_ab_path), "%s", ctx->cfg.afterburner_path);
                }
                ctx->afterburner_switched = true;
                ctx->active_ab_game_profile = ctx->cfg.afterburner_game_profile;
                printf("  [Config] Triggered MSI Afterburner game profile %u.\n", ctx->cfg.afterburner_game_profile);
                log_event_locked(ctx, GP_LOG_INFO, "小飞机已切换至游戏档位 %u", ctx->cfg.afterburner_game_profile);
            } else {
                fflush(stdout);
                fprintf(stderr, "  [Config][WARN] Failed to invoke MSI Afterburner (%s, profile %u).\n",
                        ctx->cfg.afterburner_path, ctx->cfg.afterburner_game_profile);
                log_event_locked(ctx, GP_LOG_WARN, "小飞机档位 %u 切换失败，请检查路径配置",
                                 ctx->cfg.afterburner_game_profile);
            }
        }
    } else if (ctx->afterburner_switched && ctx->active_ab_game_profile != 0u) {
        bool ab_restored = true;
        if (ctx->saved_ab_idle_profile >= 1u && ctx->saved_ab_idle_profile <= 5u) {
            if (gp_win32_trigger_afterburner_profile(ctx->saved_ab_path, ctx->saved_ab_idle_profile)) {
                printf("  [Config] Restored MSI Afterburner idle profile %u.\n", ctx->saved_ab_idle_profile);
                log_event_locked(ctx, GP_LOG_INFO, "小飞机已恢复至日常档位 %u", ctx->saved_ab_idle_profile);
            } else {
                ab_restored = false;
                fflush(stdout);
                fprintf(stderr, "  [Config][WARN] Failed to restore MSI Afterburner idle profile %u; will retry on exit.\n",
                        ctx->saved_ab_idle_profile);
                log_event_locked(ctx, GP_LOG_WARN, "小飞机日常档位 %u 恢复失败，退出游戏时将重试", ctx->saved_ab_idle_profile);
            }
        }
        ctx->active_ab_game_profile = 0u;
        if (ab_restored) {
            ctx->afterburner_switched = false;
            ctx->saved_ab_idle_profile = 0u;
        }
    }

    while (i < ctx->state.throttled_count) {
        gp_throttled_entry_t *e = &ctx->state.throttled[i];
        if (!gp_is_throttle_target(&ctx->cfg, e->name)) {
            gp_restore_res_t rr = gp_win32_restore_pid(
                e->pid, e->orig_priority, e->orig_mem_priority, e->orig_io_priority,
                e->ecoqos_applied, e->cpu_sets_pinned, e->io_prio_applied, e->name);
            if (rr == GP_RESTORE_FAIL) {
                fflush(stdout);
                fprintf(stderr, "  [Config][WARN] Failed to restore PID %u (%s) per updated rules.\n", e->pid, e->name);
            } else {
                printf("  [Config] Immediately restored PID %u (%s) per updated rules.\n", e->pid, e->name);
            }
            gp_state_remove_throttled(&ctx->state, e->pid);
        } else {
            uint32_t new_orig_prio = 0, new_orig_mem = 0, new_orig_io = GP_IO_PRIO_NORMAL;
            bool eco_ok = false, pinned = false, io_ok = false;
            gp_restore_res_t rr = GP_RESTORE_OK;
            if (!e->focus_lifted) {
                rr = gp_win32_restore_pid(
                    e->pid, e->orig_priority, e->orig_mem_priority, e->orig_io_priority,
                    e->ecoqos_applied, e->cpu_sets_pinned, e->io_prio_applied, e->name);
                if (rr == GP_RESTORE_GONE) {
                    gp_state_remove_throttled(&ctx->state, e->pid);
                    continue;
                }
            }
            if (gp_win32_throttle_pid(e->pid, ctx->cfg.enable_ecoqos, ctx->cfg.throttle_priority,
                                      ctx->cfg.enable_mem_priority, ctx->cfg.throttle_mem_priority,
                                      ctx->cfg.enable_io_priority, ctx->cfg.throttle_io_priority,
                                      bg_ids, bg_cnt, &new_orig_prio, &new_orig_mem, &new_orig_io,
                                      &eco_ok, &pinned, &io_ok)) {
                if (rr == GP_RESTORE_OK || !e->orig_captured) {
                    e->orig_priority = new_orig_prio;
                    e->orig_mem_priority = new_orig_mem;
                    e->orig_io_priority = new_orig_io;
                    e->orig_captured = true;
                }
                e->ecoqos_applied = eco_ok;
                e->cpu_sets_pinned = pinned;
                e->io_prio_applied = io_ok;
                e->focus_lifted = false;
                i++;
            } else {
                bool any_enabled = ctx->cfg.enable_ecoqos ||
                                   ctx->cfg.throttle_priority != GP_PRIO_KEEP ||
                                   (ctx->cfg.enable_mem_priority && ctx->cfg.throttle_mem_priority != GP_MEM_PRIO_KEEP) ||
                                   (ctx->cfg.enable_io_priority && ctx->cfg.throttle_io_priority <= GP_IO_PRIO_LOW) ||
                                   (bg_ids != NULL && bg_cnt > 0);
                if (any_enabled) {
                    fflush(stdout);
                    fprintf(stderr, "  [Config][WARN] Failed to re-throttle PID %u (%s); dropping from tracking.\n",
                            e->pid, e->name);
                }
                gp_state_remove_throttled(&ctx->state, e->pid);
            }
        }
    }

    gp_win32_enum_processes(throttle_existing_cb, ctx);
    ctx->last_fg_pid = 0u;
    persist_state_snapshot_locked(ctx);
    update_tray_tip_locked(ctx);
}

static void on_proc_start(uint32_t pid, const char *name, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    gp_action_t act;

    EnterCriticalSection(&ctx->lock);
    if (ctx->paused) {
        LeaveCriticalSection(&ctx->lock);
        return;
    }
    act = gp_state_on_proc_start(&ctx->state, &ctx->cfg, pid, ctx->self_pid, name);
    if (act == GP_ACT_ENTER_BOOST) {
        enter_boost_locked(ctx, name, pid);
    } else if (act == GP_ACT_THROTTLE_PID) {
        if (!ctx->dry_run && ctx->cfg.enable_focus_aware && is_app_focus_lifted_locked(ctx, name)) {
            /* App is currently in foreground: track with focus_lifted=true so it gets
               throttled automatically when user switches back to the game. */
            if (gp_state_record_throttled(&ctx->state, pid, 0u,
                                          GP_MEM_PRIO_KEEP, GP_IO_PRIO_NORMAL,
                                          false, false, false, name)) {
                gp_throttled_entry_t *ne = &ctx->state.throttled[ctx->state.throttled_count - 1u];
                ne->focus_lifted = true;
                ne->orig_captured = false;
            }
        } else {
            apply_throttle_single_locked(ctx, pid, name);
            if (ctx->state.throttled_count > ctx->session.peak_throttled_count) {
                ctx->session.peak_throttled_count = ctx->state.throttled_count;
            }
            persist_state_snapshot_locked(ctx);
            update_tray_tip_locked(ctx);
            if (!ctx->dry_run) {
                printf("  [Throttle] Newly spawned background PID %u (%s)\n", pid, name);
                log_event_locked(ctx, GP_LOG_INFO, "压制新启动的后台进程 %s (PID %u)", name, pid);
                fflush(stdout);
            }
        }
    } else if (ctx->state.boost_active && gp_state_is_active_game_pid(&ctx->state, pid)) {
        sync_boost_flag_locked(ctx);
    }
    LeaveCriticalSection(&ctx->lock);
}

static void on_proc_stop(uint32_t pid, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    gp_action_t act;
    size_t prev_throttled;
    size_t prev_games;
    pending_report_t pr;

    memset(&pr, 0, sizeof(pr));
    EnterCriticalSection(&ctx->lock);
    prev_throttled = ctx->state.throttled_count;
    prev_games = ctx->state.active_game_count;
    act = gp_state_on_proc_stop(&ctx->state, pid);
    if (act == GP_ACT_EXIT_BOOST) {
        exit_boost_locked(ctx, true, &pr);
    } else if (ctx->state.boost_active) {
        if (ctx->state.active_game_count != prev_games) {
            sync_active_game_session_locked(ctx, "Session", &pr);
        }
        if (ctx->state.throttled_count != prev_throttled) {
            persist_state_snapshot_locked(ctx);
            update_tray_tip_locked(ctx);
        }
    }
    LeaveCriticalSection(&ctx->lock);
    flush_pending_report(&pr);
}

static void on_dxgi_present(uint32_t pid, uint64_t swapchain_ptr, uint64_t qpc_ts, uint64_t qpc_freq, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    gp_game_entry_t *ge;
    double dt_ms = 0.0;
    bool wake_for_hog = false;

    if (InterlockedCompareExchange(&ctx->boost_active_flag, 0, 0) == 0) return;
    EnterCriticalSection(&ctx->lock);
    if (!ctx->state.boost_active || ctx->paused || !ctx->cfg.enable_frametime_etw) {
        LeaveCriticalSection(&ctx->lock);
        return;
    }
    ge = gp_state_find_game(&ctx->state, pid);
    if (!ge) {
        LeaveCriticalSection(&ctx->lock);
        return;
    }

    if (gp_game_accept_present(ge, swapchain_ptr, qpc_ts, qpc_freq, &dt_ms)) {
        if (gp_ft_record_ms(&ctx->session.ft, dt_ms, ctx->cfg.stutter_threshold_ms)) {
            gp_ft_attribute_stutter_ex(&ctx->session.ft, &ctx->last_gpu, ctx->last_free_ram_mb, ge->recent_pf_delta);
            if (ctx->cfg.enable_hog_detector) {
                InterlockedExchange(&ctx->stutter_probe_pending, 1);
                wake_for_hog = true;
            }
        }
    }
    LeaveCriticalSection(&ctx->lock);

    if (wake_for_hog && ctx->wake_worker_event) {
        SetEvent(ctx->wake_worker_event);
    }
}


static void on_foreground_pid(uint32_t fg_pid, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    size_t i;
    const uint32_t *bg_ids;
    size_t bg_cnt;

    if (!ctx || fg_pid == 0u || fg_pid == ctx->self_pid) return;
    if (InterlockedCompareExchange(&ctx->boost_active_flag, 0, 0) == 0) return;

    EnterCriticalSection(&ctx->lock);
    if (!ctx->state.boost_active || ctx->paused || ctx->dry_run || !ctx->cfg.enable_focus_aware ||
        fg_pid == ctx->last_fg_pid) {
        LeaveCriticalSection(&ctx->lock);
        return;
    }
    ctx->last_fg_pid = fg_pid;

    bg_ids = (ctx->cfg.enable_cpu_sets && ctx->topo.bg_count > 0) ? ctx->topo.bg_ids : NULL;
    bg_cnt = (bg_ids != NULL) ? ctx->topo.bg_count : 0;

    {
        char fg_app[GP_MAX_NAME_LEN] = "";
        size_t lifted_cnt = 0;
        size_t reapplied_cnt = 0;
        char last_reapplied[GP_MAX_NAME_LEN] = "";

        for (i = 0; i < ctx->state.throttled_count; i++) {
            if (ctx->state.throttled[i].pid == fg_pid) {
                snprintf(fg_app, sizeof(fg_app), "%s", ctx->state.throttled[i].name);
                break;
            }
        }
        if (fg_app[0] == '\0') {
            char qname[GP_MAX_NAME_LEN];
            if (gp_win32_query_proc_name(fg_pid, qname, sizeof(qname)) &&
                gp_is_throttle_target(&ctx->cfg, qname)) {
                snprintf(fg_app, sizeof(fg_app), "%s", qname);
            }
        }

        i = 0;
        while (i < ctx->state.throttled_count) {
            gp_throttled_entry_t *e = &ctx->state.throttled[i];
            bool match = (e->pid == fg_pid) || (fg_app[0] != '\0' && gp_str_ieq(e->name, fg_app));
            if (match) {
                if (!e->focus_lifted) {
                    (void)gp_win32_restore_pid(e->pid, e->orig_priority, e->orig_mem_priority,
                                               e->orig_io_priority, e->ecoqos_applied,
                                               e->cpu_sets_pinned, e->io_prio_applied, e->name);
                    e->focus_lifted = true;
                    lifted_cnt++;
                }
                i++;
            } else if (e->focus_lifted) {
                uint32_t np = 0, nm = 0, ni = GP_IO_PRIO_NORMAL;
                bool eo = false, pi = false, io = false;
                if (gp_win32_throttle_pid(e->pid, ctx->cfg.enable_ecoqos, ctx->cfg.throttle_priority,
                                          ctx->cfg.enable_mem_priority, ctx->cfg.throttle_mem_priority,
                                          ctx->cfg.enable_io_priority, ctx->cfg.throttle_io_priority,
                                          bg_ids, bg_cnt, &np, &nm, &ni, &eo, &pi, &io)) {
                    if (!e->orig_captured) {
                        e->orig_priority     = np;
                        e->orig_mem_priority = nm;
                        e->orig_io_priority  = ni;
                        e->orig_captured     = true;
                    }
                    e->ecoqos_applied = eo;
                    e->cpu_sets_pinned = pi;
                    e->io_prio_applied = io;
                    e->focus_lifted = false;
                    snprintf(last_reapplied, sizeof(last_reapplied), "%s", e->name);
                    reapplied_cnt++;
                    i++;
                } else {
                    char check_name[GP_MAX_NAME_LEN];
                    SetLastError(ERROR_SUCCESS);
                    if (!gp_win32_query_proc_name(e->pid, check_name, sizeof(check_name)) &&
                        GetLastError() != ERROR_ACCESS_DENIED) {
                        gp_state_remove_throttled(&ctx->state, e->pid);
                        continue;
                    }
                    e->focus_lifted = false;
                    i++;
                }
            } else {
                i++;
            }
        }

        if (lifted_cnt > 0 || reapplied_cnt > 0) {
            persist_state_snapshot_locked(ctx);
        }
        if (lifted_cnt > 0) {
            log_event_locked(ctx, GP_LOG_INFO, "Alt-Tab 切至 %s，临时恢复 %zu 个进程",
                             fg_app[0] ? fg_app : "前台软件", lifted_cnt);
        }
        if (reapplied_cnt > 0) {
            log_event_locked(ctx, GP_LOG_INFO, "切离 %s，已重新压制 %zu 个进程",
                             last_reapplied[0] ? last_reapplied : "后台软件", reapplied_cnt);
        }
        if (!ctx->tray_mode) {
            if (lifted_cnt > 0) {
                printf("  [Focus] Lifted throttle for %s (%zu PID(s))\n",
                       fg_app[0] ? fg_app : "focused app", lifted_cnt);
                fflush(stdout);
            }
            if (reapplied_cnt > 0) {
                printf("  [Focus] Re-applied throttle for %s (%zu PID(s))\n",
                       last_reapplied[0] ? last_reapplied : "unfocused app", reapplied_cnt);
                fflush(stdout);
            }
        }
    }
    LeaveCriticalSection(&ctx->lock);
}

static void initial_scan_cb(uint32_t pid, const char *name, void *user) {
    on_proc_start(pid, name, user);
}

static void on_monitor_ready(bool etw_active, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    EnterCriticalSection(&ctx->lock);
    log_event_locked(ctx, GP_LOG_INFO, etw_active
                     ? "监控引擎就绪：管理员 ETW 内核事件模式 (空闲 0%% CPU)"
                     : "监控引擎就绪：标准用户轻量轮询模式");
    LeaveCriticalSection(&ctx->lock);
    /* Scan running processes AFTER ETW / fallback baseline is armed to close the startup TOCTOU window */
    gp_win32_enum_processes(initial_scan_cb, ctx);
    EnterCriticalSection(&ctx->lock);
    update_tray_tip_locked(ctx);
    LeaveCriticalSection(&ctx->lock);
}

/* ==================== BACKGROUND CPU HOG SCANNER ==================== */
static void collect_cpu_snap_cb(uint32_t pid, const char *name, uint64_t cpu_100ns, void *user) {
    cpu_snap_t *snap = (cpu_snap_t *)user;
    if (snap->count >= GP_MAX_CPU_SNAP) return;
    snap->items[snap->count].pid = pid;
    snap->items[snap->count].cpu_100ns = cpu_100ns;
    snprintf(snap->items[snap->count].name, GP_MAX_NAME_LEN, "%s", name);
    snap->count++;
}

static const cpu_snap_item_t *find_snap_item(const cpu_snap_t *snap, uint32_t pid) {
    size_t i;
    for (i = 0; i < snap->count; i++) {
        if (snap->items[i].pid == pid) return &snap->items[i];
    }
    return NULL;
}

static void scan_for_bg_hogs(app_ctx_t *ctx, cpu_snap_t *prev, cpu_snap_t *curr, bool during_stutter) {
    uint64_t now_100ns = gp_win32_system_time_100ns();
    uint64_t wall_delta;
    size_t i;
    bool counted_stutter_hog = false;

    if (prev->wall_100ns == 0) {
        prev->count = 0;
        prev->wall_100ns = now_100ns;
        gp_win32_scan_cpu_times(collect_cpu_snap_cb, prev);
        return;
    }

    wall_delta = (now_100ns > prev->wall_100ns) ? (now_100ns - prev->wall_100ns) : 0ULL;
    if (wall_delta < 1500000ULL) {
        if (!during_stutter) return;
        Sleep((DWORD)((1500000ULL - wall_delta) / 10000ULL) + 1u);
        if (gp_win32_is_stop_requested()) return;
        now_100ns = gp_win32_system_time_100ns();
        wall_delta = (now_100ns > prev->wall_100ns) ? (now_100ns - prev->wall_100ns) : 0ULL;
        if (wall_delta < 1000000ULL) return;
    } else if (!during_stutter && wall_delta < 3000000ULL) {
        return;
    }

    curr->count = 0;
    curr->wall_100ns = now_100ns;
    gp_win32_scan_cpu_times(collect_cpu_snap_cb, curr);

    EnterCriticalSection(&ctx->lock);
    if (ctx->state.boost_active && !ctx->paused) {
        for (i = 0; i < curr->count; i++) {
            const cpu_snap_item_t *cur = &curr->items[i];
            const cpu_snap_item_t *old;
            uint64_t proc_delta;
            double cpu_pct;

            if (cur->pid == ctx->self_pid) continue;
            if (gp_state_is_active_game_pid(&ctx->state, cur->pid)) continue;
            if (gp_is_protected(&ctx->cfg, cur->name)) continue;
            if (gp_is_throttle_target(&ctx->cfg, cur->name)) continue;

            old = find_snap_item(prev, cur->pid);
            if (!old || !gp_str_ieq(old->name, cur->name) || cur->cpu_100ns <= old->cpu_100ns) continue;

            proc_delta = cur->cpu_100ns - old->cpu_100ns;
            cpu_pct = (100.0 * (double)proc_delta) / ((double)wall_delta * (double)ctx->logical_cpus);
            if (cpu_pct >= 5.0) {
                gp_session_record_hog(&ctx->session, cur->name, cpu_pct, during_stutter);
                if (during_stutter && !counted_stutter_hog) {
                    ctx->session.ft.stutter_cpu_hog++;
                    counted_stutter_hog = true;
                }
            }
        }
    }
    LeaveCriticalSection(&ctx->lock);

    memcpy(prev, curr, sizeof(*prev));
}

/* ==================== UI & TRAY CALLBACKS ==================== */
static void ui_get_live_status_cb(gp_ui_live_status_t *out_st, bool sample_gpu, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    bool want_gpu = false;
    gp_ui_live_status_t prev_gpu;
    if (!out_st || !ctx) return;
    prev_gpu = *out_st;
    memset(out_st, 0, sizeof(*out_st));

    EnterCriticalSection(&ctx->lock);
    out_st->boost_active    = ctx->state.boost_active;
    out_st->paused          = ctx->paused;
    out_st->throttled_count = ctx->state.throttled_count;
    out_st->watched_game_count = ctx->bundle.base_cfg.game_count;
    want_gpu                = ctx->cfg.enable_gpu_telemetry;
    snprintf(out_st->active_game, sizeof(out_st->active_game), "%s", ctx->session.game_name);
    snprintf(out_st->cpu_topo, sizeof(out_st->cpu_topo), "%s", ctx->topo.summary);
    out_st->topo_kind    = ctx->topo.kind;
    out_st->topo_total   = ctx->topo.total_logical;
    out_st->topo_primary = ctx->topo.primary_count;
    out_st->topo_bg      = ctx->topo.bg_count;
    {
        size_t ti, k;
        for (ti = 0; ti < ctx->state.throttled_count && out_st->throttled_name_count < GP_UI_MAX_THROTTLED_NAMES; ti++) {
            const char *tn = ctx->state.throttled[ti].name;
            bool dup = false;
            if (ctx->state.throttled[ti].focus_lifted || tn[0] == '\0') continue;
            for (k = 0; k < out_st->throttled_name_count; k++) {
                if (gp_str_ieq(out_st->throttled_names[k], tn)) { dup = true; break; }
            }
            if (!dup) {
                snprintf(out_st->throttled_names[out_st->throttled_name_count++], GP_MAX_NAME_LEN, "%s", tn);
            }
        }
    }
    snprintf(out_st->cfg_path, sizeof(out_st->cfg_path), "%s", ctx->cfg_path);
    LeaveCriticalSection(&ctx->lock);

    out_st->etw_active     = gp_win32_is_etw_active();
    out_st->is_admin       = gp_win32_is_admin();
    out_st->on_ac          = gp_win32_is_on_ac_power();
    out_st->free_ram_mb    = gp_win32_get_free_ram_mb(&out_st->total_ram_mb);
    gp_win32_get_active_power_name(out_st->power_name, sizeof(out_st->power_name));

    if (want_gpu && gp_nvml_is_available()) {
        out_st->gpu_available = true;
        gp_nvml_get_gpu_name(out_st->gpu_name, sizeof(out_st->gpu_name));
        if (sample_gpu) {
            gp_gpu_sample_t g;
            if (gp_nvml_sample(&g)) {
                out_st->gpu_sample_valid  = true;
                out_st->gpu_temp_c        = g.temp_c;
                out_st->gpu_core_mhz      = g.core_mhz;
                out_st->gpu_power_w       = (double)g.power_mw / 1000.0;
                out_st->gpu_power_limit_w = (double)g.power_limit_mw / 1000.0;
                out_st->gpu_throttle_mask = g.throttle_mask;
                gp_format_throttle_mask(g.throttle_mask, out_st->gpu_throttle_str, sizeof(out_st->gpu_throttle_str));
            }
        } else if (prev_gpu.gpu_available && prev_gpu.gpu_sample_valid) {
            out_st->gpu_sample_valid  = true;
            out_st->gpu_temp_c        = prev_gpu.gpu_temp_c;
            out_st->gpu_core_mhz      = prev_gpu.gpu_core_mhz;
            out_st->gpu_power_w       = prev_gpu.gpu_power_w;
            out_st->gpu_power_limit_w = prev_gpu.gpu_power_limit_w;
            out_st->gpu_throttle_mask = prev_gpu.gpu_throttle_mask;
            snprintf(out_st->gpu_throttle_str, sizeof(out_st->gpu_throttle_str), "%s", prev_gpu.gpu_throttle_str);
        }
    }
}

static void ui_get_bundle_cb(gp_config_bundle_t *out_bundle, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    if (!out_bundle || !ctx) return;
    EnterCriticalSection(&ctx->lock);
    *out_bundle = ctx->bundle;
    LeaveCriticalSection(&ctx->lock);
}

static bool ui_save_apply_bundle_cb(const gp_config_bundle_t *new_bundle, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    uint64_t mt = 0;
    pending_report_t pr;
    if (!new_bundle || !ctx) return false;
    memset(&pr, 0, sizeof(pr));

    EnterCriticalSection(&ctx->cfg_io_lock);
    if (!gp_config_bundle_save_file(new_bundle, ctx->cfg_path)) {
        LeaveCriticalSection(&ctx->cfg_io_lock);
        return false;
    }
    gp_win32_get_file_mtime(ctx->cfg_path, &mt);

    EnterCriticalSection(&ctx->lock);
    ctx->bundle = *new_bundle;
    ctx->cfg = new_bundle->base_cfg;
    ctx->cfg_loaded_from_file = true;
    ctx->cfg_mtime = mt;
    log_event_locked(ctx, GP_LOG_INFO, "配置已保存并热重载 (%zu 款游戏 / %zu 个后台目标 / %zu 个独立档)",
                     ctx->cfg.game_count, ctx->cfg.throttle_count, ctx->bundle.profile_count);
    reconcile_after_hot_reload_locked(ctx, &pr);
    if (ctx->wake_worker_event) SetEvent(ctx->wake_worker_event);
    LeaveCriticalSection(&ctx->lock);
    LeaveCriticalSection(&ctx->cfg_io_lock);
    flush_pending_report(&pr);

    if (new_bundle->base_cfg.enable_gpu_telemetry && !gp_nvml_is_available()) {
        gp_nvml_init();
    }
    return true;
}

static size_t ui_get_logs_cb(gp_log_entry_t *out_logs, size_t max_items, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    size_t n;
    if (!out_logs || max_items == 0 || !ctx) return 0;
    EnterCriticalSection(&ctx->lock);
    n = gp_log_copy_recent(&ctx->log_ring, out_logs, max_items);
    LeaveCriticalSection(&ctx->lock);
    return n;
}

static void ui_clear_logs_cb(void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    if (!ctx) return;
    EnterCriticalSection(&ctx->lock);
    gp_log_clear(&ctx->log_ring);
    LeaveCriticalSection(&ctx->lock);
}

static void standalone_get_bundle_cb(gp_config_bundle_t *out_bundle, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    if (out_bundle && ctx) *out_bundle = ctx->bundle;
}

static bool standalone_save_bundle_cb(const gp_config_bundle_t *new_bundle, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    if (!new_bundle || !ctx) return false;
    if (!gp_config_bundle_save_file(new_bundle, ctx->cfg_path)) return false;
    ctx->bundle = *new_bundle;
    ctx->cfg = new_bundle->base_cfg;
    return true;
}

static void tray_toggle_pause_cb(void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    EnterCriticalSection(&ctx->lock);
    ctx->paused = !ctx->paused;
    log_event_locked(ctx, ctx->paused ? GP_LOG_WARN : GP_LOG_INFO,
                     ctx->paused ? "用户已暂停自动监控与调度" : "用户已恢复自动监控与调度");
    sync_boost_flag_locked(ctx);
    if (ctx->paused) {
        if (ctx->state.boost_active) {
            ctx->state.boost_active = false;
            ctx->state.active_game_count = 0;
            exit_boost_locked(ctx, false, NULL);
        }
        update_tray_tip_locked(ctx);
        LeaveCriticalSection(&ctx->lock);
    } else {
        update_tray_tip_locked(ctx);
        LeaveCriticalSection(&ctx->lock);
        gp_win32_enum_processes(initial_scan_cb, ctx);
    }
}

static void tray_open_config_cb(void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    uint64_t mt = 0;
    EnterCriticalSection(&ctx->cfg_io_lock);
    if (!gp_win32_get_file_mtime(ctx->cfg_path, &mt)) {
        gp_config_bundle_t *tmp_b = (gp_config_bundle_t *)calloc(1, sizeof(gp_config_bundle_t));
        if (tmp_b) {
            EnterCriticalSection(&ctx->lock);
            *tmp_b = ctx->bundle;
            LeaveCriticalSection(&ctx->lock);
            if (gp_config_bundle_save_file(tmp_b, ctx->cfg_path)) {
                gp_win32_get_file_mtime(ctx->cfg_path, &mt);
                EnterCriticalSection(&ctx->lock);
                ctx->cfg_loaded_from_file = true;
                ctx->cfg_mtime = mt;
                LeaveCriticalSection(&ctx->lock);
            }
            free(tmp_b);
        }
    }
    LeaveCriticalSection(&ctx->cfg_io_lock);
    gp_win32_open_file_in_editor(ctx->cfg_path);
}

static void tray_open_latest_html_cb(void *user) {
    (void)user;
    gp_win32_open_latest_html_report();
}

static void tray_open_reports_cb(void *user) {
    (void)user;
    gp_win32_open_reports_folder();
}

static void tray_exit_cb(void *user) {
    (void)user;
    gp_win32_request_stop();
}

static void tray_get_status_cb(char *out_buf, int cap, bool *out_paused, void *user) {
    app_ctx_t *ctx = (app_ctx_t *)user;
    if (!out_buf || cap <= 0) return;
    EnterCriticalSection(&ctx->lock);
    if (out_paused) *out_paused = ctx->paused;
    if (ctx->paused) {
        snprintf(out_buf, (size_t)cap, "GamePulse v%s [已暂停]", GP_VERSION);
    } else if (ctx->state.boost_active) {
        snprintf(out_buf, (size_t)cap, "加速中: %s (已压制 %zu 个后台)",
                 ctx->session.game_name[0] ? ctx->session.game_name : "游戏",
                 ctx->state.throttled_count);
    } else {
        snprintf(out_buf, (size_t)cap, "GamePulse v%s [待机 - %s]",
                 GP_VERSION, gp_win32_is_etw_active() ? "ETW 0%% CPU" : "轮询模式");
    }
    LeaveCriticalSection(&ctx->lock);
}

static void try_hot_reload_config(app_ctx_t *ctx) {
    uint64_t mt = 0;
    uint64_t prev_mt = 0;
    pending_report_t pr;
    memset(&pr, 0, sizeof(pr));
    EnterCriticalSection(&ctx->cfg_io_lock);
    if (!gp_win32_get_file_mtime(ctx->cfg_path, &mt)) {
        LeaveCriticalSection(&ctx->cfg_io_lock);
        return;
    }
    EnterCriticalSection(&ctx->lock);
    prev_mt = ctx->cfg_mtime;
    LeaveCriticalSection(&ctx->lock);
    if (mt == prev_mt) {
        LeaveCriticalSection(&ctx->cfg_io_lock);
        return;
    }
    {
        gp_config_bundle_t *fresh_b = (gp_config_bundle_t *)calloc(1, sizeof(gp_config_bundle_t));
        if (fresh_b) {
            gp_config_bundle_init(fresh_b);
            if (gp_config_bundle_load_file(fresh_b, ctx->cfg_path)) {
                if (fresh_b->base_cfg.game_count > 0) {
                    EnterCriticalSection(&ctx->lock);
                    ctx->bundle = *fresh_b;
                    ctx->cfg = ctx->bundle.base_cfg;
                    ctx->cfg_loaded_from_file = true;
                    ctx->cfg_mtime = mt;
                    printf("[Config] Hot-reloaded %s (%zu games, %zu throttle targets, %zu profiles)\n",
                           ctx->cfg_path, ctx->cfg.game_count, ctx->cfg.throttle_count, ctx->bundle.profile_count);
                    log_event_locked(ctx, GP_LOG_INFO, "检测到外部修改，已自动热重载 gamepulse.ini");
                    reconcile_after_hot_reload_locked(ctx, &pr);
                    fflush(stdout);
                    LeaveCriticalSection(&ctx->lock);
            } else {
                EnterCriticalSection(&ctx->lock);
                ctx->cfg_mtime = mt;
                LeaveCriticalSection(&ctx->lock);
                fflush(stdout);
                fprintf(stderr, "[Config][WARN] Ignored reload of %s: 0 watched games (keeping previous config).\n",
                        ctx->cfg_path);
            }
            }
            free(fresh_b);
        }
    }
    LeaveCriticalSection(&ctx->cfg_io_lock);
    flush_pending_report(&pr);
}

static DWORD WINAPI worker_thread_proc(LPVOID param) {
    app_ctx_t *ctx = (app_ctx_t *)param;
    void *dir_watch = NULL;
    cpu_snap_t *hog_prev = (cpu_snap_t *)calloc(1, sizeof(cpu_snap_t));
    cpu_snap_t *hog_curr = (cpu_snap_t *)calloc(1, sizeof(cpu_snap_t));
    bool boost_primed = false;
    uint64_t next_sample_ms = 0ULL;

    while (!gp_win32_is_stop_requested()) {
        bool boosted;
        bool want_gpu;
        bool want_hogs;
        bool want_reload;
        uint32_t interval_ms;
        DWORD wait_ms;
        HANDLE handles[2];
        DWORD count = 1;
        DWORD wr;

        EnterCriticalSection(&ctx->lock);
        boosted     = ctx->state.boost_active && !ctx->paused;
        want_gpu    = ctx->cfg.enable_gpu_telemetry && gp_nvml_is_available();
        want_hogs   = ctx->cfg.enable_hog_detector;
        want_reload = ctx->cfg.hot_reload_config;
        interval_ms = ctx->cfg.telemetry_interval_ms;
        LeaveCriticalSection(&ctx->lock);

        if (interval_ms < 500u) interval_ms = 500u;

        /* Lazily manage directory watch when hot-reload is toggled in Settings UI */
        if (want_reload && !dir_watch) {
            dir_watch = gp_win32_dir_watch_open(ctx->cfg_path);
        } else if (!want_reload && dir_watch) {
            gp_win32_dir_watch_close(dir_watch);
            dir_watch = NULL;
        }

        if (!boosted) {
            boost_primed = false;
            next_sample_ms = 0ULL;
            if (hog_prev) hog_prev->wall_100ns = 0;
        } else if (!boost_primed) {
            /* Prime CPU hog baseline & initial GPU sample ONCE on boost entry */
            boost_primed = true;
            next_sample_ms = gp_win32_now_ms() + (uint64_t)interval_ms;
            if (want_hogs && hog_prev && hog_curr) {
                scan_for_bg_hogs(ctx, hog_prev, hog_curr, false);
            }
            if (want_gpu) {
                gp_gpu_sample_t init_gpu;
                memset(&init_gpu, 0, sizeof(init_gpu));
                if (gp_nvml_sample(&init_gpu)) {
                    EnterCriticalSection(&ctx->lock);
                    if (ctx->state.boost_active && !ctx->paused) ctx->last_gpu = init_gpu;
                    LeaveCriticalSection(&ctx->lock);
                }
            }
        }

        if (!boosted) {
            wait_ms = INFINITE;
        } else {
            uint64_t now = gp_win32_now_ms();
            wait_ms = (now >= next_sample_ms) ? 0u : (DWORD)(next_sample_ms - now);
        }

        handles[0] = ctx->wake_worker_event;
        if (want_reload && dir_watch) {
            handles[count++] = (HANDLE)dir_watch;
        }

        wr = WaitForMultipleObjects(count, handles, FALSE, wait_ms);
        if (gp_win32_is_stop_requested()) break;

        if (count == 2 && wr == WAIT_OBJECT_0 + 1) {
            Sleep(100);
            gp_win32_dir_watch_next(dir_watch);
            try_hot_reload_config(ctx);
            if (!boosted || gp_win32_now_ms() < next_sample_ms) {
                continue;
            }
        }

        if (boosted) {
            bool stutter_probe = (InterlockedExchange(&ctx->stutter_probe_pending, 0) != 0);
            uint64_t tick_now = gp_win32_now_ms();
            bool sample_due = (wr == WAIT_TIMEOUT) || (next_sample_ms > 0ULL && tick_now >= next_sample_ms);
            if (sample_due) {
                next_sample_ms = tick_now + (uint64_t)interval_ms;
                gp_gpu_sample_t gpu;
                uint32_t free_ram = gp_win32_get_free_ram_mb(NULL);
                memset(&gpu, 0, sizeof(gpu));
                if (want_gpu) {
                    gp_nvml_sample(&gpu);
                }
                EnterCriticalSection(&ctx->lock);
                if (ctx->state.boost_active && !ctx->paused) {
                    uint64_t now_ms = gp_win32_now_ms();
                    uint64_t df = (ctx->session.ft.total_frames >= ctx->last_tl_frames)
                                      ? (ctx->session.ft.total_frames - ctx->last_tl_frames) : 0ULL;
                    uint32_t ds = (ctx->session.ft.stutter_count >= ctx->last_tl_stutters)
                                      ? (ctx->session.ft.stutter_count - ctx->last_tl_stutters) : 0u;
                    double dt_s = (now_ms > ctx->last_tl_ms)
                                      ? ((double)(now_ms - ctx->last_tl_ms) / 1000.0) : 1.0;
                    uint32_t fps_x10 = (dt_s > 0.05 && df > 0)
                                           ? (uint32_t)(((double)df * 10.0) / dt_s + 0.5) : 0u;
                    uint32_t elapsed = (now_ms > ctx->session.start_ms)
                                           ? (uint32_t)((now_ms - ctx->session.start_ms) / 1000ULL) : 0u;
                    ctx->last_gpu = gpu;
                    ctx->last_free_ram_mb = free_ram;
                    ctx->last_tl_frames = ctx->session.ft.total_frames;
                    ctx->last_tl_stutters = ctx->session.ft.stutter_count;
                    ctx->last_tl_ms = now_ms;
                    gp_session_record_sample(&ctx->session, &gpu, free_ram, ctx->state.throttled_count);
                    gp_session_record_timeline(&ctx->session, elapsed, fps_x10, &gpu, ds);
                }
                {
                    uint32_t g_pids[GP_MAX_ACTIVE_GAMES];
                    size_t g_cnt = 0;
                    if (ctx->state.boost_active && !ctx->paused) {
                        size_t gi;
                        g_cnt = ctx->state.active_game_count;
                        if (g_cnt > GP_MAX_ACTIVE_GAMES) g_cnt = GP_MAX_ACTIVE_GAMES;
                        for (gi = 0; gi < g_cnt; gi++) g_pids[gi] = ctx->state.active_games[gi].pid;
                    }
                    LeaveCriticalSection(&ctx->lock);
                    if (g_cnt > 0) {
                        uint32_t g_pfs[GP_MAX_ACTIVE_GAMES];
                        size_t gi;
                        for (gi = 0; gi < g_cnt; gi++) g_pfs[gi] = gp_win32_query_page_faults(g_pids[gi]);
                        EnterCriticalSection(&ctx->lock);
                        for (gi = 0; gi < g_cnt; gi++) {
                            gp_game_entry_t *ge = gp_state_find_game(&ctx->state, g_pids[gi]);
                            if (ge) {
                                ge->recent_pf_delta = (g_pfs[gi] >= ge->last_page_faults && ge->last_page_faults > 0u)
                                                          ? (g_pfs[gi] - ge->last_page_faults) : 0u;
                                ge->last_page_faults = g_pfs[gi];
                            }
                        }
                        LeaveCriticalSection(&ctx->lock);
                    }
                }
            }
            if (want_hogs && hog_prev && hog_curr && (sample_due || stutter_probe)) {
                scan_for_bg_hogs(ctx, hog_prev, hog_curr, stutter_probe);
            }
        }
    }

    free(hog_prev);
    free(hog_curr);
    gp_win32_dir_watch_close(dir_watch);
    return 0;
}

typedef struct {
    const gp_config_t *cfg;
    const gp_cpu_topology_t *topo;
    size_t matched_games;
    size_t matched_throttle;
    size_t matched_protected;
    size_t printed_protected;
} dryrun_summary_t;

static bool is_notable_protected_name(const gp_config_t *cfg, const char *name) {
    if (!gp_is_hard_protected(name) && gp_is_protected(cfg, name)) return true; /* user [protect] */
    return gp_str_ieq(name, "MSIAfterburner.exe") || gp_str_ieq(name, "RTSS.exe") ||
           gp_wildcard_imatch("nv*.exe", name) || gp_wildcard_imatch("NVIDIA*.exe", name) ||
           gp_str_ieq(name, "steam.exe") || gp_str_ieq(name, "steamservice.exe") ||
           gp_wildcard_imatch("EasyAntiCheat*.exe", name) || gp_wildcard_imatch("BEService*.exe", name) ||
           gp_wildcard_imatch("BEDaisy*.exe", name) || gp_wildcard_imatch("vgc*.exe", name) ||
           gp_wildcard_imatch("PnkBstr*.exe", name);
}

static void dryrun_scan_cb(uint32_t pid, const char *name, void *user) {
    dryrun_summary_t *sum = (dryrun_summary_t *)user;
    if (gp_is_watched_game(sum->cfg, name)) {
        printf("  [Game]      PID %-6u %s\n", pid, name);
        sum->matched_games++;
    } else if (gp_is_throttle_target(sum->cfg, name)) {
        bool cs_active = sum->cfg->enable_cpu_sets && sum->topo && sum->topo->bg_count > 0;
        printf("  [Throttle]  PID %-6u %s ->", pid, name);
        if (sum->cfg->enable_ecoqos) printf(" EcoQoS");
        if (sum->cfg->enable_mem_priority) printf(" + MemPrio");
        if (sum->cfg->enable_io_priority && sum->cfg->throttle_io_priority <= GP_IO_PRIO_LOW && gp_win32_can_throttle_io_prio()) printf(" + IoPrio");
        if (cs_active) printf(" + CpuSets");
        printf("\n");
        sum->matched_throttle++;
    } else if (gp_is_protected(sum->cfg, name)) {
        sum->matched_protected++;
        if (is_notable_protected_name(sum->cfg, name)) {
            printf("  [Protected] PID %-6u %s (%s)\n", pid, name,
                   gp_is_hard_protected(name) ? "hard-excluded" : "user-whitelist");
            sum->printed_protected++;
        }
    }
}

static void print_usage(void) {
    printf("GamePulse v%s - Native Event-Driven Windows Gaming Scheduler (C11/Win32)\n\n", GP_VERSION);
    printf("Usage:\n");
    printf("  gamepulse.exe [options]\n\n");
    printf("Options:\n");
    printf("  (no arguments)    Launch Desktop App GUI + System Tray (double-click default)\n");
    printf("  --gui             Launch Desktop App GUI + System Tray explicitly\n");
    printf("  --tray            Start silently in Windows System Tray (double-click to open UI)\n");
    printf("  --console         Run in foreground console CLI mode (no GUI window)\n");
    printf("  --settings        Open standalone Settings window and exit when closed\n");
    printf("  --config <path>   Use custom INI config file (default: gamepulse.ini next to exe)\n");
    printf("  --dry-run         Scan running processes and preview actions without modifying anything\n");
    printf("  --gpu             Print live NVIDIA NVML read-only GPU clock/power/throttle snapshot\n");
    printf("  --status          Show CPU topology, power scheme, privileges, NVML, and config\n");
    printf("  --selftest        Run read-only safety guardrail & Win32 API self-test\n");
    printf("  --compare [a b]   Compare two JSON reports (or the 2 latest reports if omitted)\n");
    printf("  --install-autostart   Register UAC-free Task Scheduler tray auto-start at logon\n");
    printf("  --uninstall-autostart Remove Task Scheduler auto-start entry\n");
    printf("  --restore         Restore saved power plan & PIDs from crash-safe state.ini\n");
    printf("  --version         Show version\n");
    printf("  --help            Show this help message\n");
}

static int run_gpu_snapshot(void) {
    char gpu_name[96] = "";
    gp_gpu_sample_t s;
    char reason_str[128] = "";

    printf("=== GamePulse v%s NVIDIA NVML Telemetry (Read-Only) ===\n", GP_VERSION);
    if (!gp_nvml_is_available()) {
        printf("  [INFO] NVML unavailable (no NVIDIA driver/GPU detected on this host).\n");
        return 0;
    }
    gp_nvml_get_gpu_name(gpu_name, sizeof(gpu_name));
    if (!gp_nvml_sample(&s)) {
        printf("  [WARN] GPU is currently sleeping (Optimus D3cold) or NVML sample failed.\n");
        return 0;
    }
    gp_format_throttle_mask(s.throttle_mask, reason_str, sizeof(reason_str));
    printf("  GPU             : %s\n", gpu_name);
    printf("  Temp / Util     : %u C | GPU %u%% / Mem %u%%\n", s.temp_c, s.gpu_util_pct, s.mem_util_pct);
    printf("  Clocks          : Core %u MHz | Mem %u MHz\n", s.core_mhz, s.mem_mhz);
    if (s.power_mw > 0u || s.power_limit_mw > 0u) {
        printf("  Power           : %.1f W / %.1f W limit\n",
               (double)s.power_mw / 1000.0, (double)s.power_limit_mw / 1000.0);
    } else {
        printf("  Power           : N/A (GPU power sensor unavailable)\n");
    }
    printf("  Throttle Reason : %s (0x%llx)\n", reason_str, (unsigned long long)s.throttle_mask);
    return 0;
}

static int run_selftest(const gp_config_t *cfg, const gp_cpu_topology_t *topo,
                        const char *cfg_path, bool cfg_loaded) {
    char guid[GP_MAX_GUID_STR] = "";
    char name[128] = "";
    char gpu_name[96] = "";
    int fails = 0;

    printf("=== GamePulse v%s Self-Test (Read-Only) ===\n", GP_VERSION);
    if (cfg_loaded && cfg->game_count > 0) {
        printf("  [PASS] Config loaded from %s (%zu watched games, %zu throttle targets)\n",
               cfg_path, cfg->game_count, cfg->throttle_count);
    } else if (!cfg_loaded) {
        printf("  [WARN] Config file not found (%s) -> using built-in defaults (%zu games, %zu throttle targets)\n",
               cfg_path, cfg->game_count, cfg->throttle_count);
    } else {
        printf("  [FAIL] Config has 0 watched games\n");
        fails++;
    }

    if (gp_is_hard_protected("nvcontainer.exe") &&
        gp_is_hard_protected("MSIAfterburner.exe") &&
        gp_is_hard_protected("RTSS.exe") &&
        gp_is_hard_protected("steam.exe") &&
        gp_is_hard_protected("EasyAntiCheat_EOS.exe")) {
        printf("  [PASS] Hard guardrails armed (NVIDIA / Afterburner / RTSS / Steam / AntiCheat)\n");
    } else {
        printf("  [FAIL] Hard guardrail check failed\n");
        fails++;
    }

    if (gp_win32_get_active_power_guid(guid, sizeof(guid)) && gp_is_valid_guid_str(guid)) {
        gp_win32_get_active_power_name(name, sizeof(name));
        printf("  [PASS] PowrProf active scheme: %s (%s)\n", name, guid);
    } else {
        printf("  [FAIL] PowrProf could not read active power scheme\n");
        fails++;
    }

    printf("  [PASS] CPU Topology: %s\n", topo->summary);
    if (gp_nvml_is_available() && gp_nvml_get_gpu_name(gpu_name, sizeof(gpu_name))) {
        printf("  [INFO] NVML GPU telemetry: Ready (%s)\n", gpu_name);
    } else {
        printf("  [INFO] NVML GPU telemetry: Unavailable (optional, non-NVIDIA host)\n");
    }
    printf("  [INFO] Admin privileges: %s\n", gp_win32_is_admin() ? "Yes (ETW + DXGI ready)" : "No (Fallback mode)");
    return fails == 0 ? 0 : 1;
}

static int run_status(const gp_config_t *cfg, const gp_cpu_topology_t *topo,
                      const char *cfg_path, bool cfg_loaded) {
    char p_name[128] = "";
    char p_guid[GP_MAX_GUID_STR] = "";
    char gpu_name[96] = "";
    uint32_t total_mb = 0;
    uint32_t free_mb = gp_win32_get_free_ram_mb(&total_mb);
    const char *cs_state = "OFF";

    if (cfg->enable_cpu_sets) {
        cs_state = (topo->bg_count > 0) ? "ON (Active)" : "ON (Inactive: Homogeneous CPU)";
    }

    gp_win32_get_active_power_name(p_name, sizeof(p_name));
    gp_win32_get_active_power_guid(p_guid, sizeof(p_guid));

    printf("=== GamePulse v%s Status ===\n", GP_VERSION);
    printf("  Config file   : %s %s(Hot-Reload: %s | Reports: %s)\n",
           cfg_path,
           cfg_loaded ? "" : "[NOT FOUND - built-in defaults] ",
           cfg->hot_reload_config ? (cfg_loaded ? "ON" : "Waiting for file") : "OFF",
           cfg->save_session_reports ? "ON" : "OFF");
    printf("  Privileges    : %s\n", gp_win32_is_admin() ? "Administrator (ETW + DXGI)" : "Standard User (Fallback)");
    printf("  CPU Topology  : %s\n", topo->summary);
    printf("  Memory        : %u MB free / %u MB total\n", free_mb, total_mb);
    printf("  Power Source  : %s (AC-Only Power Boost: %s) | Scheme: %s (%s)\n",
           gp_win32_is_on_ac_power() ? "AC Plugged-In" : "Battery",
           cfg->only_boost_power_on_ac ? "ON" : "OFF", p_name, p_guid);
    printf("  Throttling    : EcoQoS=%s | MemPrio=%s(%u) | IoPrio=%s | CpuSets=%s\n",
           cfg->enable_ecoqos ? "ON" : "OFF",
           cfg->enable_mem_priority ? "ON" : "OFF", cfg->throttle_mem_priority,
           (cfg->enable_io_priority && cfg->throttle_io_priority <= GP_IO_PRIO_LOW)
               ? (gp_win32_can_throttle_io_prio() ? "ON" : "OFF (Requires Admin)")
               : "OFF",
           cs_state);
    {
        int asm_mode = gp_win32_autostart_mode();
        const char *asm_str = (asm_mode == 1) ? "Installed (Task Scheduler)"
                            : ((asm_mode == 2) ? "Installed (HKCU Run)" : "Not Installed");
        printf("  Auto-Start    : %s | HTML Reports: %s | Afterburner Profile: Game=%u Idle=%u\n",
               asm_str,
           cfg->save_html_reports ? "ON" : "OFF",
           cfg->afterburner_game_profile, cfg->afterburner_idle_profile);
    }
    printf("  Focus / Timer : FocusAware=%s | HighResTimer=%s\n",
           cfg->enable_focus_aware ? "ON" : "OFF",
           cfg->enable_high_res_timer ? "ON (0.5ms target)" : "OFF");
    printf("  Diagnostics   : NVML=%s | DXGI Frametime=%s | HogDetector=%s\n",
           (gp_nvml_is_available() && gp_nvml_get_gpu_name(gpu_name, sizeof(gpu_name))) ? gpu_name : "N/A",
           cfg->enable_frametime_etw ? "ON" : "OFF",
           cfg->enable_hog_detector ? "ON" : "OFF");
    printf("  Watched Games : %zu | Throttle Targets : %zu | User Protected : %zu\n",
           cfg->game_count, cfg->throttle_count, cfg->user_protect_count);
    {
        gp_state_snapshot_t *snap = (gp_state_snapshot_t *)calloc(1, sizeof(gp_state_snapshot_t));
        gp_snap_load_res_t sr = snap ? gp_win32_state_file_load(snap) : GP_SNAP_NONE;
        if (sr == GP_SNAP_OK) {
            printf("  Pending State : Unrestored snapshot (power=%s, PIDs=%zu, AB=P%u -> run --restore)\n",
                   snap->prev_power_guid[0] ? snap->prev_power_guid : "none",
                   snap->throttled_count, snap->afterburner_idle_profile);
        } else if (sr == GP_SNAP_CORRUPT) {
            printf("  Pending State : Corrupted state.ini detected (run --restore to clean)\n");
        } else {
            printf("  Pending State : Clean (Daily)\n");
        }
        free(snap);
    }
    return 0;
}


static int run_compare(const char *path_a, const char *path_b) {
    char auto_a[GP_MAX_PATH_UTF8] = "";
    char auto_b[GP_MAX_PATH_UTF8] = "";
    char *txt_a = NULL;
    char *txt_b = NULL;
    gp_report_summary_t sa, sb;
    char out[4096];

    if (!path_a || !path_b) {
        if (!gp_win32_find_latest_json_reports(auto_a, sizeof(auto_a), auto_b, sizeof(auto_b))) {
            fprintf(stderr, "[Compare] Need at least 2 JSON reports in %%LOCALAPPDATA%%\\GamePulse\\reports\\ "
                            "(or pass: gamepulse.exe --compare <a.json> <b.json>).\n");
            return 1;
        }
        path_a = auto_a;
        path_b = auto_b;
    }

    if (!gp_win32_read_text_file(path_a, &txt_a)) {
        fprintf(stderr, "[Compare] Failed to read report A: %s\n", path_a);
        return 1;
    }
    if (!gp_win32_read_text_file(path_b, &txt_b)) {
        fprintf(stderr, "[Compare] Failed to read report B: %s\n", path_b);
        free(txt_a);
        return 1;
    }

    if (!gp_report_parse_json(txt_a, &sa) || !gp_report_parse_json(txt_b, &sb)) {
        fprintf(stderr, "[Compare] Failed to parse one or both JSON report files.\n");
        free(txt_a);
        free(txt_b);
        return 1;
    }

    gp_report_format_compare(&sa, path_a, &sb, path_b, out, sizeof(out));
    printf("%s", out);
    free(txt_a);
    free(txt_b);
    return 0;
}

int main(int argc, char **argv) {
    app_ctx_t ctx;
    char default_cfg_path[GP_MAX_PATH_UTF8] = "gamepulse.ini";
    const char *cfg_path = default_cfg_path;
    bool mode_dry = false;
    bool mode_gpu = false;
    bool mode_status = false;
    bool mode_selftest = false;
    bool mode_restore = false;
    bool mode_settings = false;
    bool mode_compare = false;
    bool mode_install_as = false;
    bool mode_uninstall_as = false;
    bool mode_console = false;
    bool mode_gui = false;
    const char *cmp_a = NULL;
    const char *cmp_b = NULL;
    HANDLE h_worker = NULL;
    int i;

    gp_win32_init_console();
    memset(&ctx, 0, sizeof(ctx));
    gp_config_init_defaults(&ctx.cfg);
    gp_state_init(&ctx.state);
    gp_log_init(&ctx.log_ring);
    ctx.self_pid = gp_win32_self_pid();
    ctx.logical_cpus = gp_win32_logical_cpu_count();
    gp_win32_detect_cpu_topology(&ctx.topo);

    {
        char exe_dir[GP_MAX_PATH_UTF8];
        if (gp_win32_get_exe_dir(exe_dir, sizeof(exe_dir))) {
            size_t dlen = strlen(exe_dir);
            const char *suffix = (dlen > 0 && (exe_dir[dlen - 1] == '\\' || exe_dir[dlen - 1] == '/'))
                                     ? "gamepulse.ini"
                                     : "\\gamepulse.ini";
            size_t slen = strlen(suffix);
            if (dlen + slen < sizeof(default_cfg_path)) {
                memcpy(default_cfg_path, exe_dir, dlen);
                memcpy(default_cfg_path + dlen, suffix, slen + 1);
            }
        }
    }

    for (i = 1; i < argc; i++) {
        if (gp_str_ieq(argv[i], "--help") || gp_str_ieq(argv[i], "-h")) {
            print_usage();
            return 0;
        } else if (gp_str_ieq(argv[i], "--version") || gp_str_ieq(argv[i], "-v")) {
            printf("GamePulse v%s\n", GP_VERSION);
            return 0;
        } else if (gp_str_ieq(argv[i], "--tray")) {
            ctx.tray_mode = true;
        } else if (gp_str_ieq(argv[i], "--gui")) {
            mode_gui = true;
        } else if (gp_str_ieq(argv[i], "--console") || gp_str_ieq(argv[i], "--cli")) {
            mode_console = true;
        } else if (gp_str_ieq(argv[i], "--dry-run")) {
            mode_dry = true;
        } else if (gp_str_ieq(argv[i], "--gpu")) {
            mode_gpu = true;
        } else if (gp_str_ieq(argv[i], "--status")) {
            mode_status = true;
        } else if (gp_str_ieq(argv[i], "--selftest")) {
            mode_selftest = true;
        } else if (gp_str_ieq(argv[i], "--restore")) {
            mode_restore = true;
        } else if (gp_str_ieq(argv[i], "--settings")) {
            mode_settings = true;
        } else if (gp_str_ieq(argv[i], "--install-autostart")) {
            mode_install_as = true;
        } else if (gp_str_ieq(argv[i], "--uninstall-autostart")) {
            mode_uninstall_as = true;
        } else if (gp_str_ieq(argv[i], "--compare")) {
            mode_compare = true;
            if (i + 2 < argc && argv[i + 1][0] != '-' && argv[i + 2][0] != '-') {
                cmp_a = argv[++i];
                cmp_b = argv[++i];
            } else if (i + 1 < argc && argv[i + 1][0] != '-') {
                fprintf(stderr, "[Compare] Please provide 2 report paths (or omit both to compare the 2 latest).\n");
                return 1;
            }
        } else if (gp_str_ieq(argv[i], "--config") && i + 1 < argc) {
            cfg_path = argv[++i];
        } else {
            fprintf(stderr, "[Error] Unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    /* Hide dedicated Explorer/TaskScheduler console immediately before NVML/config init
       to eliminate startup black-window flash (shared CMD/PowerShell is never hidden). */
    if (!mode_console && !mode_dry && !mode_gpu && !mode_status && !mode_selftest &&
        !mode_restore && !mode_compare && !mode_install_as && !mode_uninstall_as &&
        (argc == 1 || mode_gui || ctx.tray_mode || mode_settings)) {
        gp_win32_hide_console();
    }

    if (mode_compare) {
        return run_compare(cmp_a, cmp_b);
    }
    if (mode_install_as) {
        bool admin = gp_win32_is_admin();
        if (gp_win32_install_autostart(admin)) {
            int m = gp_win32_autostart_mode();
            if (m == 1) {
                printf("[AutoStart] Installed Task Scheduler entry 'GamePulse_AutoStart' (%s).\n",
                       admin ? "HighestAvailable / UAC-free ETW" : "Standard User");
            } else {
                printf("[AutoStart] Installed HKCU\\Run user logon entry 'GamePulse' (Standard User fallback).\n");
            }
            return 0;
        }
        fprintf(stderr, "[AutoStart] Failed to register auto-start entry.\n");
        return 1;
    }
    if (mode_uninstall_as) {
        if (!gp_win32_is_autostart_installed()) {
            printf("[AutoStart] Auto-start is not installed.\n");
            return 0;
        }
        if (gp_win32_uninstall_autostart()) {
            printf("[AutoStart] Removed auto-start entry.\n");
            return 0;
        }
        fprintf(stderr, "[AutoStart] Failed to remove auto-start entry (try running as Administrator).\n");
        return 1;
    }

    gp_config_bundle_init(&ctx.bundle);
    snprintf(ctx.cfg_path, sizeof(ctx.cfg_path), "%s", cfg_path);
    if (gp_config_bundle_load_file(&ctx.bundle, ctx.cfg_path)) {
        ctx.cfg = ctx.bundle.base_cfg;
        ctx.cfg_loaded_from_file = true;
        gp_win32_get_file_mtime(ctx.cfg_path, &ctx.cfg_mtime);
    } else if (cfg_path != default_cfg_path) {
        fprintf(stderr, "[Error] Failed to load config file: %s\n", ctx.cfg_path);
        return 1;
    } else {
        fprintf(stderr, "[Warn] Config file not found (%s); using built-in defaults.\n", ctx.cfg_path);
    }

    if (!mode_settings && !mode_restore && !mode_dry &&
        (ctx.cfg.enable_gpu_telemetry || mode_gpu || mode_status || mode_selftest)) {
        gp_nvml_init();
    }

    if (mode_settings) {
        gp_ui_callbacks_t ucbs;
        InitializeCriticalSection(&ctx.lock);
        InitializeCriticalSection(&ctx.cfg_io_lock);
        memset(&ucbs, 0, sizeof(ucbs));
        ucbs.get_bundle            = standalone_get_bundle_cb;
        ucbs.save_and_apply_bundle = standalone_save_bundle_cb;
        ucbs.on_open_config      = tray_open_config_cb;
        ucbs.on_open_latest_html = tray_open_latest_html_cb;
        ucbs.on_open_reports     = tray_open_reports_cb;
        ucbs.user                = &ctx;
        gp_win32_hide_console();
        {
            int rc = gp_ui_run_standalone(&ucbs, 3);
            DeleteCriticalSection(&ctx.cfg_io_lock);
            DeleteCriticalSection(&ctx.lock);
            return rc;
        }
    }

    if (mode_gpu) {
        int rc = run_gpu_snapshot();
        gp_nvml_shutdown();
        return rc;
    }
    if (mode_selftest) {
        int rc = run_selftest(&ctx.cfg, &ctx.topo, ctx.cfg_path, ctx.cfg_loaded_from_file);
        gp_nvml_shutdown();
        return rc;
    }
    if (mode_status) {
        int rc = run_status(&ctx.cfg, &ctx.topo, ctx.cfg_path, ctx.cfg_loaded_from_file);
        gp_nvml_shutdown();
        return rc;
    }
    if (mode_restore) {
        gp_state_snapshot_t *snap = (gp_state_snapshot_t *)calloc(1, sizeof(gp_state_snapshot_t));
        gp_snap_load_res_t sr = snap ? gp_win32_state_file_load(snap) : GP_SNAP_NONE;
        int rc = 0;
        if (sr == GP_SNAP_OK) {
            if (!restore_from_snapshot(snap, "Restore")) {
                rc = 1;
            }
        } else if (sr == GP_SNAP_CORRUPT) {
            fprintf(stderr, "[Restore][WARN] Corrupted or unparseable state.ini detected; removing broken snapshot.\n");
            gp_win32_state_file_clear();
            rc = 1;
        } else {
            printf("[Restore] No pending state snapshot found. System is already clean.\n");
        }
        free(snap);
        gp_nvml_shutdown();
        return rc;
    }
    if (mode_dry) {
        dryrun_summary_t sum;
        memset(&sum, 0, sizeof(sum));
        sum.cfg = &ctx.cfg;
        sum.topo = &ctx.topo;
        printf("=== GamePulse v%s Dry-Run Preview ===\n", GP_VERSION);
        printf("  CPU Topology: %s\n", ctx.topo.summary);
        gp_win32_enum_processes(dryrun_scan_cb, &sum);
        printf("Summary: %zu watched game(s), %zu throttle target(s), %zu total protected process(es) "
               "(%zu GPU/OC/Steam/AntiCheat/Whitelist shown; Windows core also hard-excluded).\n",
               sum.matched_games, sum.matched_throttle, sum.matched_protected, sum.printed_protected);
        printf("Dry-Run complete. No system settings or processes were modified.\n");
        gp_nvml_shutdown();
        return 0;
    }

    if (!gp_win32_acquire_single_instance()) {
        if ((argc == 1 || mode_gui) && !mode_console && gp_tray_activate_existing()) {
            gp_nvml_shutdown();
            return 0;
        }
        fprintf(stderr, "[GamePulse] Another instance is already running.\n");
        gp_nvml_shutdown();
        return 1;
    }

    {
        gp_state_snapshot_t *snap = (gp_state_snapshot_t *)calloc(1, sizeof(gp_state_snapshot_t));
        gp_snap_load_res_t sr = snap ? gp_win32_state_file_load(snap) : GP_SNAP_NONE;
        if (sr == GP_SNAP_OK) {
            printf("[Recovery] Found leftover state.ini (power=%s, PIDs=%zu) -> restoring...\n",
                   snap->prev_power_guid[0] ? snap->prev_power_guid : "none",
                   snap->throttled_count);
            fflush(stdout);
            restore_from_snapshot(snap, "Recovery");
            fflush(stdout);
        } else if (sr == GP_SNAP_CORRUPT) {
            fflush(stdout);
            fprintf(stderr, "[Recovery][WARN] Corrupted state.ini detected -> removing stale file.\n");
            gp_win32_state_file_clear();
        }
        free(snap);
    }

    InitializeCriticalSection(&ctx.lock);
    InitializeCriticalSection(&ctx.cfg_io_lock);
    ctx.wake_worker_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    if ((argc == 1 || mode_gui) && !mode_console && !ctx.tray_mode) {
        ctx.tray_mode = true;
        ctx.gui_visible = true;
    }

    if (ctx.tray_mode) {
        gp_tray_callbacks_t tcbs;
        memset(&tcbs, 0, sizeof(tcbs));
        tcbs.on_toggle_pause = tray_toggle_pause_cb;
        tcbs.on_open_config  = tray_open_config_cb;
        tcbs.on_open_latest_html = tray_open_latest_html_cb;
        tcbs.on_open_reports     = tray_open_reports_cb;
        tcbs.on_exit         = tray_exit_cb;
        tcbs.get_status_text = tray_get_status_cb;
        tcbs.ui_cbs.get_bundle            = ui_get_bundle_cb;
        tcbs.ui_cbs.save_and_apply_bundle = ui_save_apply_bundle_cb;
        tcbs.ui_cbs.get_live_status       = ui_get_live_status_cb;
        tcbs.ui_cbs.get_logs              = ui_get_logs_cb;
        tcbs.ui_cbs.clear_logs            = ui_clear_logs_cb;
        tcbs.ui_cbs.on_toggle_pause     = tray_toggle_pause_cb;
        tcbs.ui_cbs.on_open_config      = tray_open_config_cb;
        tcbs.ui_cbs.on_open_latest_html = tray_open_latest_html_cb;
        tcbs.ui_cbs.on_open_reports     = tray_open_reports_cb;
        tcbs.ui_cbs.on_exit             = tray_exit_cb;
        tcbs.ui_cbs.user                = &ctx;
        tcbs.start_visible   = ctx.gui_visible;
        tcbs.user            = &ctx;
        if (gp_tray_start(&tcbs)) {
            gp_win32_hide_console();
            EnterCriticalSection(&ctx.lock);
            update_tray_tip_locked(&ctx);
            LeaveCriticalSection(&ctx.lock);
        }
    } else {
        char gpu_name[96] = "Unavailable";
        gp_nvml_get_gpu_name(gpu_name, sizeof(gpu_name));
        printf("==================================================================\n");
        printf("  GamePulse v%s  |  Event-Driven Native Gaming Scheduler\n", GP_VERSION);
        printf("==================================================================\n");
        printf("  CPU Topology : %s\n", ctx.topo.summary);
        printf("  Games / BG   : %zu watched | %zu throttle | DXGI ETW: %s | Hogs: %s\n",
               ctx.cfg.game_count, ctx.cfg.throttle_count,
               ctx.cfg.enable_frametime_etw ? "ON" : "OFF",
               ctx.cfg.enable_hog_detector ? "ON" : "OFF");
        printf("  GPU Telemetry: %s | Protected: NVIDIA/Afterburner/Steam/DNS\n", gpu_name);
        fflush(stdout);
    }

    gp_win32_enum_processes(initial_scan_cb, &ctx);
    h_worker = CreateThread(NULL, 0, worker_thread_proc, &ctx, 0, NULL);

    {
        gp_monitor_callbacks_t cbs;
        cbs.on_start         = on_proc_start;
        cbs.on_stop          = on_proc_stop;
        cbs.on_present       = on_dxgi_present;
        cbs.on_monitor_ready  = on_monitor_ready;
        cbs.on_foreground_pid = on_foreground_pid;
        cbs.user             = &ctx;
        gp_win32_run_monitor(&ctx.cfg, &cbs);
    }

    /* Stop worker & restore all system state BEFORE stopping tray thread to prevent
       WM_ENDSESSION deadlock (tray thread waits on cleanup_done_event during OS shutdown). */
    if (ctx.wake_worker_event) SetEvent(ctx.wake_worker_event);
    if (h_worker) {
        WaitForSingleObject(h_worker, 3000);
        CloseHandle(h_worker);
    }

    {
        pending_report_t pr;
        memset(&pr, 0, sizeof(pr));
        EnterCriticalSection(&ctx.lock);
        if (ctx.state.boost_active) {
            exit_boost_locked(&ctx, true, &pr);
        }
        LeaveCriticalSection(&ctx.lock);
        flush_pending_report(&pr);
    }

    gp_nvml_shutdown();
    gp_win32_cleanup_sys_buffers();
    gp_win32_release_single_instance();
    gp_win32_signal_cleanup_done();

    if (ctx.tray_mode) {
        gp_tray_stop();
    }

    if (ctx.wake_worker_event) CloseHandle(ctx.wake_worker_event);
    DeleteCriticalSection(&ctx.cfg_io_lock);
    DeleteCriticalSection(&ctx.lock);
    printf("[GamePulse] Exited cleanly.\n");
    return 0;
}
