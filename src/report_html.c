#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "report_html.h"

#include <stdio.h>
#include <string.h>

static void html_escape(const char *src, char *dst, size_t cap) {
    size_t j = 0;
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    for (; *src && j + 1 < cap; src++) {
        const char *rep = NULL;
        switch (*src) {
        case '&':  rep = "&amp;";  break;
        case '<':  rep = "&lt;";   break;
        case '>':  rep = "&gt;";   break;
        case '"':  rep = "&quot;"; break;
        case '\'': rep = "&#39;";  break;
        default: break;
        }
        if (rep) {
            size_t rlen = strlen(rep);
            if (j + rlen >= cap) break;
            memcpy(dst + j, rep, rlen);
            j += rlen;
        } else if ((unsigned char)*src >= 0x20u) {
            dst[j++] = *src;
        }
    }
    dst[j] = '\0';
}

static size_t buf_append(char *out, size_t cap, size_t pos, const char *s) {
    size_t len;
    if (!out || cap == 0 || pos + 1 >= cap || !s) return pos;
    len = strlen(s);
    if (pos + len >= cap) len = cap - 1 - pos;
    memcpy(out + pos, s, len);
    pos += len;
    out[pos] = '\0';
    return pos;
}

static size_t append_histogram_svg(const gp_session_stats_t *ss, const gp_frametime_summary_t *fts,
                                   char *out, size_t cap, size_t pos) {
    uint32_t bins[61];
    uint32_t max_bin = 1;
    char tmp[512];
    int b;
    int svg_w = 760, svg_h = 180;
    int pad_l = 44, pad_r = 16, pad_t = 16, pad_b = 28;
    int plot_w = svg_w - pad_l - pad_r;
    int plot_h = svg_h - pad_t - pad_b;

    memset(bins, 0, sizeof(bins));
    for (b = 0; b < GP_FT_HIST_BUCKETS; b++) {
        uint32_t c = ss->ft.hist[b];
        int idx;
        if (c == 0) continue;
        idx = b / 10;
        if (idx > 60) idx = 60;
        bins[idx] += c;
    }
    for (b = 0; b < 61; b++) {
        if (bins[b] > max_bin) max_bin = bins[b];
    }

    snprintf(tmp, sizeof(tmp),
        "<div class=\"card\"><h2>Frametime Distribution (0 - 60+ ms)</h2>"
        "<svg viewBox=\"0 0 %d %d\" class=\"chart\">"
        "<line x1=\"%d\" y1=\"%d\" x2=\"%d\" y2=\"%d\" stroke=\"#334155\" stroke-width=\"1\"/>",
        svg_w, svg_h, pad_l, pad_t + plot_h, svg_w - pad_r, pad_t + plot_h);
    pos = buf_append(out, cap, pos, tmp);

    for (b = 0; b < 61; b++) {
        if (bins[b] == 0) continue;
        {
            double bar_w = (double)plot_w / 61.0;
            double x = (double)pad_l + (double)b * bar_w;
            double h = ((double)bins[b] / (double)max_bin) * (double)plot_h;
            if (h < 2.0) h = 2.0;
            {
                double y = (double)(pad_t + plot_h) - h;
                const char *col = (b >= 25) ? "#ef4444" : ((b >= 16) ? "#f59e0b" : "#38bdf8");
                snprintf(tmp, sizeof(tmp),
                    "<rect x=\"%.1f\" y=\"%.1f\" width=\"%.1f\" height=\"%.1f\" fill=\"%s\" rx=\"1\">"
                    "<title>%d%s ms: %u frames</title></rect>",
                    x + 0.5, y, (bar_w > 1.5) ? (bar_w - 1.0) : 1.0, h, col,
                    b, (b == 60) ? "+" : "", bins[b]);
                pos = buf_append(out, cap, pos, tmp);
            }
        }
    }

    if (fts->valid && fts->p99_ms > 0.0) {
        double p_clamped = (fts->p99_ms > 60.0) ? 60.0 : fts->p99_ms;
        double px = (double)pad_l + (p_clamped / 61.0) * (double)plot_w;
        snprintf(tmp, sizeof(tmp),
            "<line x1=\"%.1f\" y1=\"%d\" x2=\"%.1f\" y2=\"%d\" stroke=\"#f43f5e\" stroke-dasharray=\"4,3\" stroke-width=\"1.5\"/>"
            "<text x=\"%.1f\" y=\"%d\" fill=\"#fda4af\" font-size=\"10\">P99 %.1fms</text>",
            px, pad_t, px, pad_t + plot_h,
            (px + 65.0 > (double)(svg_w - pad_r)) ? (px - 68.0) : (px + 4.0),
            pad_t + 12, fts->p99_ms);
        pos = buf_append(out, cap, pos, tmp);
    }

    for (b = 0; b <= 60; b += 10) {
        double x = (double)pad_l + ((double)b / 61.0) * (double)plot_w;
        snprintf(tmp, sizeof(tmp),
            "<text x=\"%.1f\" y=\"%d\" fill=\"#94a3b8\" font-size=\"10\" text-anchor=\"middle\">%d%s</text>",
            x + 4.0, svg_h - 8, b, (b == 60) ? "+ms" : "ms");
        pos = buf_append(out, cap, pos, tmp);
    }
    pos = buf_append(out, cap, pos, "</svg></div>\n");
    return pos;
}

static size_t append_timeline_svg(const gp_session_stats_t *ss, char *out, size_t cap, size_t pos) {
    size_t n = ss->timeline_count;
    size_t i;
    uint32_t max_sec = 1;
    uint32_t max_fps = 60;
    uint32_t max_clk = 1000;
    uint32_t max_tmp = 100;
    bool has_fps = false;
    bool has_gpu = false;
    int svg_w = 760, svg_h = 220;
    int pad_l = 48, pad_r = 48, pad_t = 22, pad_b = 30;
    int plot_w = svg_w - pad_l - pad_r;
    int plot_h = svg_h - pad_t - pad_b;
    char tmp[512];

    if (n < 2) return pos;

    for (i = 0; i < n; i++) {
        const gp_timeline_point_t *pt = &ss->timeline[i];
        if (pt->elapsed_sec > max_sec) max_sec = pt->elapsed_sec;
        if (pt->fps_x10 > 0) {
            uint32_t fps_i = (pt->fps_x10 + 9u) / 10u;
            has_fps = true;
            if (fps_i > max_fps) max_fps = fps_i;
        }
        if (pt->gpu_core_mhz > 0 || pt->gpu_temp_c > 0) {
            has_gpu = true;
            if (pt->gpu_core_mhz > max_clk) max_clk = pt->gpu_core_mhz;
            if (pt->gpu_temp_c > max_tmp) max_tmp = pt->gpu_temp_c;
        }
    }
    max_fps = ((max_fps + 49u) / 50u) * 50u;
    max_clk = ((max_clk + 249u) / 250u) * 250u;

    snprintf(tmp, sizeof(tmp),
        "<div class=\"card\"><h2>Session Timeline "
        "<span class=\"legend\">"
        "<span style=\"color:#38bdf8\">&#9632; FPS</span> "
        "<span style=\"color:#34d399\">&#9632; GPU MHz</span> "
        "<span style=\"color:#fb923c\">&#9632; Temp C</span> "
        "<span style=\"color:#ef4444\">&#9679; Stutter</span>"
        "</span></h2>"
        "<svg viewBox=\"0 0 %d %d\" class=\"chart\">",
        svg_w, svg_h);
    pos = buf_append(out, cap, pos, tmp);

    for (i = 0; i <= 4; i++) {
        double y = (double)pad_t + ((double)i / 4.0) * (double)plot_h;
        snprintf(tmp, sizeof(tmp),
            "<line x1=\"%d\" y1=\"%.1f\" x2=\"%d\" y2=\"%.1f\" stroke=\"#1e293b\" stroke-width=\"1\"/>",
            pad_l, y, svg_w - pad_r, y);
        pos = buf_append(out, cap, pos, tmp);
    }

    for (i = 0; i < n; i++) {
        const gp_timeline_point_t *pt = &ss->timeline[i];
        if (pt->throttle_flags != 0) {
            double x = (double)pad_l + ((double)pt->elapsed_sec / (double)max_sec) * (double)plot_w;
            const char *col = (pt->throttle_flags & 2u) ? "rgba(239,68,68,0.18)" : "rgba(245,158,11,0.14)";
            snprintf(tmp, sizeof(tmp),
                "<rect x=\"%.1f\" y=\"%d\" width=\"4\" height=\"%d\" fill=\"%s\"/>",
                x - 2.0, pad_t, plot_h, col);
            pos = buf_append(out, cap, pos, tmp);
        }
    }

    if (has_gpu) {
        pos = buf_append(out, cap, pos, "<polyline fill=\"none\" stroke=\"#34d399\" stroke-width=\"1.6\" points=\"");
        for (i = 0; i < n; i++) {
            double x = (double)pad_l + ((double)ss->timeline[i].elapsed_sec / (double)max_sec) * (double)plot_w;
            double y = (double)(pad_t + plot_h) - ((double)ss->timeline[i].gpu_core_mhz / (double)max_clk) * (double)plot_h;
            snprintf(tmp, sizeof(tmp), "%.1f,%.1f ", x, y);
            pos = buf_append(out, cap, pos, tmp);
        }
        pos = buf_append(out, cap, pos, "\"/>");

        pos = buf_append(out, cap, pos, "<polyline fill=\"none\" stroke=\"#fb923c\" stroke-width=\"1.5\" points=\"");
        for (i = 0; i < n; i++) {
            double x = (double)pad_l + ((double)ss->timeline[i].elapsed_sec / (double)max_sec) * (double)plot_w;
            double y = (double)(pad_t + plot_h) - ((double)ss->timeline[i].gpu_temp_c / (double)max_tmp) * (double)plot_h;
            snprintf(tmp, sizeof(tmp), "%.1f,%.1f ", x, y);
            pos = buf_append(out, cap, pos, tmp);
        }
        pos = buf_append(out, cap, pos, "\"/>");
    }

    if (has_fps) {
        pos = buf_append(out, cap, pos, "<polyline fill=\"none\" stroke=\"#38bdf8\" stroke-width=\"2\" points=\"");
        for (i = 0; i < n; i++) {
            double fps_v = (double)ss->timeline[i].fps_x10 / 10.0;
            double x = (double)pad_l + ((double)ss->timeline[i].elapsed_sec / (double)max_sec) * (double)plot_w;
            double y = (double)(pad_t + plot_h) - (fps_v / (double)max_fps) * (double)plot_h;
            snprintf(tmp, sizeof(tmp), "%.1f,%.1f ", x, y);
            pos = buf_append(out, cap, pos, tmp);
        }
        pos = buf_append(out, cap, pos, "\"/>");
    }

    for (i = 0; i < n; i++) {
        if (ss->timeline[i].stutters > 0) {
            double x = (double)pad_l + ((double)ss->timeline[i].elapsed_sec / (double)max_sec) * (double)plot_w;
            snprintf(tmp, sizeof(tmp),
                "<circle cx=\"%.1f\" cy=\"%d\" r=\"3.5\" fill=\"#ef4444\">"
                "<title>t=%us: %u stutter spike(s), GPU %u MHz / %u C</title></circle>",
                x, pad_t + 8, ss->timeline[i].elapsed_sec,
                ss->timeline[i].stutters, ss->timeline[i].gpu_core_mhz, ss->timeline[i].gpu_temp_c);
            pos = buf_append(out, cap, pos, tmp);
        }
    }

    snprintf(tmp, sizeof(tmp),
        "<text x=\"%d\" y=\"%d\" fill=\"#38bdf8\" font-size=\"10\" text-anchor=\"end\">%u FPS</text>"
        "<text x=\"%d\" y=\"%d\" fill=\"#34d399\" font-size=\"10\">%u MHz</text>"
        "<text x=\"%d\" y=\"%d\" fill=\"#94a3b8\" font-size=\"10\">0s</text>"
        "<text x=\"%d\" y=\"%d\" fill=\"#94a3b8\" font-size=\"10\" text-anchor=\"end\">%us</text>"
        "</svg></div>\n",
        pad_l - 6, pad_t + 4, max_fps,
        svg_w - pad_r + 6, pad_t + 4, max_clk,
        pad_l, svg_h - 8,
        svg_w - pad_r, svg_h - 8, max_sec);
    pos = buf_append(out, cap, pos, tmp);
    return pos;
}

size_t gp_session_format_html(const gp_session_stats_t *ss, const char *gpu_name,
                              char *out, size_t cap) {
    char esc_game[GP_MAX_NAME_LEN * 6];
    char esc_gpu[512];
    char esc_verdict[512];
    char tmp[4096];
    gp_frametime_summary_t fts;
    uint64_t dur_sec;
    uint32_t avg_temp = 0, avg_clk = 0;
    double avg_w = 0.0, max_w = 0.0, lim_w = 0.0, pwr_pct = 0.0, thm_pct = 0.0;
    size_t pos = 0;
    size_t i;

    if (!ss || !out || cap == 0) return 0;
    out[0] = '\0';

    html_escape(ss->game_name[0] ? ss->game_name : "Unknown", esc_game, sizeof(esc_game));
    html_escape((gpu_name && gpu_name[0]) ? gpu_name : "Unavailable", esc_gpu, sizeof(esc_gpu));
    html_escape(gp_session_verdict(ss), esc_verdict, sizeof(esc_verdict));

    dur_sec = (ss->end_ms > ss->start_ms) ? ((ss->end_ms - ss->start_ms) / 1000ULL) : 0ULL;
    memset(&fts, 0, sizeof(fts));
    gp_ft_compute_summary(&ss->ft, &fts);

    if (ss->gpu_samples > 0) {
        uint32_t denom = (ss->active_gpu_samples > 0) ? ss->active_gpu_samples : ss->gpu_samples;
        avg_temp = (uint32_t)(ss->sum_temp_c / ss->gpu_samples);
        avg_clk  = (ss->active_gpu_samples > 0) ? (uint32_t)(ss->sum_core_mhz / ss->active_gpu_samples) : 0u;
        avg_w    = (double)(ss->sum_power_mw / ss->gpu_samples) / 1000.0;
        max_w    = (double)ss->max_power_mw / 1000.0;
        lim_w    = (double)ss->power_limit_mw / 1000.0;
        pwr_pct  = (100.0 * (double)ss->power_cap_hits) / (double)denom;
        thm_pct  = (100.0 * (double)ss->thermal_hits) / (double)denom;
    }

    snprintf(tmp, sizeof(tmp),
        "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<title>GamePulse v%s Report - %s</title>"
        "<style>"
        "body{margin:0;padding:24px;background:#0f172a;color:#e2e8f0;font:14px/1.5 -apple-system,Segoe UI,sans-serif}"
        ".wrap{max-width:860px;margin:0 auto}"
        "h1{margin:0 0 4px;font-size:22px;color:#f8fafc}"
        "h2{margin:0 0 12px;font-size:15px;color:#cbd5e1;display:flex;justify-content:space-between;align-items:center}"
        ".sub{color:#94a3b8;font-size:13px;margin-bottom:18px}"
        ".verdict{background:#1e293b;border-left:4px solid #38bdf8;padding:12px 16px;border-radius:6px;margin-bottom:18px;font-weight:500}"
        ".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:12px;margin-bottom:18px}"
        ".kpi{background:#1e293b;border:1px solid #334155;border-radius:8px;padding:12px 14px}"
        ".kpi .lbl{font-size:11px;text-transform:uppercase;color:#94a3b8;letter-spacing:.04em}"
        ".kpi .val{font-size:20px;font-weight:700;color:#f8fafc;margin-top:2px}"
        ".kpi .hint{font-size:11px;color:#64748b;margin-top:2px}"
        ".card{background:#1e293b;border:1px solid #334155;border-radius:8px;padding:16px;margin-bottom:16px}"
        ".chart{width:100%%;height:auto;display:block;background:#0b1220;border-radius:6px}"
        ".legend{font-size:11px;font-weight:400;display:flex;gap:10px}"
        "table{width:100%%;border-collapse:collapse;font-size:13px}"
        "th,td{text-align:left;padding:8px 10px;border-bottom:1px solid #334155}"
        "th{color:#94a3b8;font-weight:600}"
        "pre{background:#0b1220;padding:10px 12px;border-radius:6px;overflow:auto;font-size:12px;color:#cbd5e1}"
        "</style></head><body><div class=\"wrap\">",
        GP_VERSION, esc_game);
    pos = buf_append(out, cap, pos, tmp);

    snprintf(tmp, sizeof(tmp),
        "<h1>GamePulse Session Report &mdash; %s</h1>"
        "<div class=\"sub\">v%s &middot; Duration %lu m %02lu s &middot; GPU: %s &middot; Peak Throttled BG PIDs: %zu</div>"
        "<div class=\"verdict\">Verdict: %s</div>",
        esc_game, GP_VERSION,
        (unsigned long)(dur_sec / 60ULL), (unsigned long)(dur_sec % 60ULL),
        esc_gpu, ss->peak_throttled_count, esc_verdict);
    pos = buf_append(out, cap, pos, tmp);

    pos = buf_append(out, cap, pos, "<div class=\"grid\">");
    if (fts.valid) {
        snprintf(tmp, sizeof(tmp),
            "<div class=\"kpi\"><div class=\"lbl\">Avg FPS</div><div class=\"val\">%.1f</div>"
            "<div class=\"hint\">%.2f ms avg (%llu frames)</div></div>"
            "<div class=\"kpi\"><div class=\"lbl\">1%% / 0.1%% Low</div><div class=\"val\">%.1f / %.1f</div>"
            "<div class=\"hint\">P99 %.1f ms &middot; Max %.1f ms</div></div>"
            "<div class=\"kpi\"><div class=\"lbl\">Stutter Spikes</div><div class=\"val\">%u</div>"
            "<div class=\"hint\">Thm %u &middot; Pwr %u &middot; PF %u &middot; RAM %u &middot; Hog %u</div></div>",
            fts.avg_fps, fts.avg_ms, (unsigned long long)ss->ft.total_frames,
            fts.low_1_fps, fts.low_01_fps, fts.p99_ms, fts.max_ms,
            ss->ft.stutter_count,
            ss->ft.stutter_gpu_thermal, ss->ft.stutter_gpu_power,
            ss->ft.stutter_page_faults, ss->ft.stutter_ram_low, ss->ft.stutter_cpu_hog);
        pos = buf_append(out, cap, pos, tmp);
    }
    if (ss->gpu_samples > 0) {
        if (avg_clk > 0u) {
            snprintf(tmp, sizeof(tmp),
                "<div class=\"kpi\"><div class=\"lbl\">GPU Active Clock</div><div class=\"val\">%u MHz</div>"
                "<div class=\"hint\">Min %u / Max %u MHz</div></div>",
                avg_clk, ss->min_core_mhz, ss->max_core_mhz);
        } else {
            snprintf(tmp, sizeof(tmp),
                "<div class=\"kpi\"><div class=\"lbl\">GPU Active Clock</div><div class=\"val\">Idle</div>"
                "<div class=\"hint\">No active clock samples</div></div>");
        }
        pos = buf_append(out, cap, pos, tmp);

        if (ss->max_power_mw > 0u || ss->power_limit_mw > 0u) {
            snprintf(tmp, sizeof(tmp),
                "<div class=\"kpi\"><div class=\"lbl\">GPU Temp / Power</div><div class=\"val\">%u&deg;C / %.1fW</div>"
                "<div class=\"hint\">Peak %u&deg;C &middot; Peak %.1fW (Lim %.1fW)</div></div>"
                "<div class=\"kpi\"><div class=\"lbl\">GPU PowerCap / Thm</div><div class=\"val\">%.1f%% / %.1f%%</div>"
                "<div class=\"hint\">HW Slowdown %u hits</div></div>",
                avg_temp, avg_w, ss->max_temp_c, max_w, lim_w,
                pwr_pct, thm_pct, ss->hw_slowdown_hits);
        } else {
            snprintf(tmp, sizeof(tmp),
                "<div class=\"kpi\"><div class=\"lbl\">GPU Temp</div><div class=\"val\">%u&deg;C</div>"
                "<div class=\"hint\">Peak %u&deg;C &middot; Power sensor N/A</div></div>"
                "<div class=\"kpi\"><div class=\"lbl\">GPU PowerCap / Thm</div><div class=\"val\">%.1f%% / %.1f%%</div>"
                "<div class=\"hint\">HW Slowdown %u hits</div></div>",
                avg_temp, ss->max_temp_c,
                pwr_pct, thm_pct, ss->hw_slowdown_hits);
        }
        pos = buf_append(out, cap, pos, tmp);
    }
    snprintf(tmp, sizeof(tmp),
        "<div class=\"kpi\"><div class=\"lbl\">Min Free RAM</div><div class=\"val\">%u MB</div>"
        "<div class=\"hint\">Start %u MB</div></div></div>\n",
        ss->min_free_ram_mb, ss->start_free_ram_mb);
    pos = buf_append(out, cap, pos, tmp);

    if (fts.valid) {
        pos = append_histogram_svg(ss, &fts, out, cap, pos);
    }
    if (ss->timeline_count >= 2) {
        pos = append_timeline_svg(ss, out, cap, pos);
    }

    if (ss->hog_count > 0) {
        pos = buf_append(out, cap, pos,
            "<div class=\"card\"><h2>Suspect Unthrottled Background CPU Hogs</h2>"
            "<table><thead><tr><th>Process</th><th>Peak CPU</th><th>Samples</th><th>During Stutter</th></tr></thead><tbody>");
        for (i = 0; i < ss->hog_count; i++) {
            char esc_hog[GP_MAX_NAME_LEN * 6];
            html_escape(ss->hogs[i].name, esc_hog, sizeof(esc_hog));
            snprintf(tmp, sizeof(tmp),
                "<tr><td>%s</td><td>%.1f%%</td><td>%u</td><td>%s</td></tr>",
                esc_hog, ss->hogs[i].peak_cpu_pct, ss->hogs[i].hits,
                ss->hogs[i].during_stutter ? "Yes" : "No");
            pos = buf_append(out, cap, pos, tmp);
        }
        pos = buf_append(out, cap, pos,
            "</tbody></table><p style=\"color:#94a3b8;font-size:12px;margin:10px 0 4px\">"
            "Suggested addition to <code>[throttle]</code> in <code>gamepulse.ini</code>:</p><pre>");
        for (i = 0; i < ss->hog_count; i++) {
            char esc_hog[GP_MAX_NAME_LEN * 6];
            html_escape(ss->hogs[i].name, esc_hog, sizeof(esc_hog));
            pos = buf_append(out, cap, pos, esc_hog);
            pos = buf_append(out, cap, pos, "\n");
        }
        pos = buf_append(out, cap, pos, "</pre></div>\n");
    }

    pos = buf_append(out, cap, pos, "</div></body></html>\n");
    return pos;
}
