#include "../src/core.h"
#include "../src/report_html.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_guardrails(void) {
    gp_config_t cfg;
    gp_config_init_defaults(&cfg);

    assert(gp_is_hard_protected("nvcontainer.exe"));
    assert(gp_is_hard_protected("NVIDIA Web Helper.exe"));
    assert(gp_is_hard_protected("MSIAfterburner.exe"));
    assert(gp_is_hard_protected("RTSS.exe"));
    assert(gp_is_hard_protected("RivaTunerStatisticsServer.exe"));
    assert(gp_is_hard_protected("steam.exe"));
    assert(gp_is_hard_protected("steamservice.exe"));
    assert(gp_is_hard_protected("EasyAntiCheat_EOS.exe"));
    assert(gp_is_hard_protected("vgc.exe"));
    assert(gp_is_hard_protected("C:\\Windows\\explorer.exe"));
    assert(gp_is_hard_protected("gamepulse.exe"));

    assert(gp_config_parse_text(&cfg,
        "[throttle]\n"
        "MSIAfterburner.exe\n"
        "nvcontainer.exe\n"
        "RTSS.exe\n"
        "steam.exe\n"
        "chrome.exe\n"
        "*.exe\n"
    ));
    assert(!gp_is_throttle_target(&cfg, "MSIAfterburner.exe"));
    assert(!gp_is_throttle_target(&cfg, "nvcontainer.exe"));
    assert(!gp_is_throttle_target(&cfg, "RTSS.exe"));
    assert(!gp_is_throttle_target(&cfg, "steam.exe"));
    assert(gp_is_throttle_target(&cfg, "chrome.exe"));
    assert(gp_is_throttle_target(&cfg, "C:\\Program Files\\Google\\Chrome\\Application\\CHROME.EXE"));
    assert(!gp_is_throttle_target(&cfg, "notepad.exe"));
}

static void test_ini_parser(void) {
    gp_config_t cfg;
    const char *ini =
        "\xEF\xBB\xBF"
        "# Comment\n"
        "[general]\n"
        "enable_ecoqos = true\n"
        "switch_power_plan = yes\n"
        "extreme_power_tweaks = true\n"
        "enable_gpu_telemetry = false\n"
        "hot_reload_config = false\n"
        "throttle_priority = idle ; inline comment\n"
        "power_plan_name = Plan#1 ; inline comment\n"
        "fallback_poll_ms = 500\n"
        "telemetry_interval_ms = 2000\n"
        "\n"
        "[games]\n"
        "cs2\n"
        "dota2.exe\n"
        "\n"
        "[throttle]\n"
        "chrome\n"
        "Discord.exe\n"
        "\n"
        "[protect]\n"
        "C:\\Program Files\\Discord\\Discord.exe\n";

    gp_config_init_defaults(&cfg);
    assert(gp_config_parse_text(&cfg, ini));
    assert(cfg.enable_ecoqos == true);
    assert(cfg.switch_power_plan == true);
    assert(cfg.extreme_power_tweaks == true);
    assert(cfg.enable_gpu_telemetry == false);
    assert(cfg.hot_reload_config == false);
    assert(cfg.throttle_priority == GP_PRIO_IDLE);
    assert(strcmp(cfg.power_plan_name, "Plan#1") == 0);
    assert(cfg.fallback_poll_ms == 500);
    assert(cfg.telemetry_interval_ms == 2000);
    assert(cfg.game_count == 2);
    assert(gp_is_watched_game(&cfg, "cs2.exe"));
    assert(gp_is_watched_game(&cfg, "DOTA2.EXE"));
    assert(!gp_is_watched_game(&cfg, "r5apex.exe"));
    assert(gp_is_throttle_target(&cfg, "chrome.exe"));
    assert(!gp_is_throttle_target(&cfg, "Discord.exe"));
}

static void test_state_machine(void) {
    gp_config_t cfg;
    gp_state_t st;

    gp_config_init_defaults(&cfg);
    gp_state_init(&st);

    assert(gp_state_on_proc_start(&st, &cfg, 100, 9999, "chrome.exe") == GP_ACT_NONE);
    assert(gp_state_on_proc_start(&st, &cfg, 200, 9999, "cs2.exe") == GP_ACT_ENTER_BOOST);
    assert(st.boost_active == true);
    assert(st.active_game_count == 1);
    assert(gp_state_on_proc_start(&st, &cfg, 200, 9999, "cs2.exe") == GP_ACT_NONE);
    assert(gp_state_on_proc_start(&st, &cfg, 201, 9999, "r5apex.exe") == GP_ACT_NONE);
    assert(st.active_game_count == 2);

    assert(gp_state_on_proc_start(&st, &cfg, 300, 9999, "msedge.exe") == GP_ACT_THROTTLE_PID);
    assert(gp_state_record_throttled(&st, 300, 0x20, GP_MEM_PRIO_NORMAL, GP_IO_PRIO_NORMAL, true, true, true, "msedge.exe"));
    assert(gp_state_is_throttled(&st, 300));
    assert(gp_state_on_proc_start(&st, &cfg, 300, 9999, "msedge.exe") == GP_ACT_NONE);
    assert(gp_state_on_proc_start(&st, &cfg, 301, 9999, "MSIAfterburner.exe") == GP_ACT_NONE);
    assert(gp_state_on_proc_start(&st, &cfg, 302, 9999, "nvcontainer.exe") == GP_ACT_NONE);

    assert(gp_state_on_proc_stop(&st, 300) == GP_ACT_NONE);
    assert(!gp_state_is_throttled(&st, 300));
    assert(gp_state_on_proc_stop(&st, 200) == GP_ACT_NONE);
    assert(st.boost_active == true);
    assert(gp_state_on_proc_stop(&st, 201) == GP_ACT_EXIT_BOOST);
    assert(st.boost_active == false);
}

static void test_telemetry_and_idle_filtering(void) {
    gp_session_stats_t ss;
    gp_gpu_sample_t g;
    char buf[128];

    gp_format_throttle_mask(0ULL, buf, sizeof(buf));
    assert(strstr(buf, "None") != NULL);

    gp_format_throttle_mask(GP_THROTTLE_SW_POWER_CAP | GP_THROTTLE_SW_THERMAL, buf, sizeof(buf));
    assert(strstr(buf, "PowerCap") != NULL);
    assert(strstr(buf, "SwThermal") != NULL);

    gp_session_reset(&ss, "C:\\Games\\cs2.exe", 1000, 8192);
    assert(strcmp(ss.game_name, "cs2.exe") == 0);

    /* Invalid Optimus D3cold sample must be ignored */
    memset(&g, 0, sizeof(g));
    g.valid = false;
    gp_session_record_sample(&ss, &g, 7000, 4);
    assert(ss.gpu_samples == 0);
    assert(ss.min_free_ram_mb == 7000);

    /* Idle alt-tab sample must not drag down active min_core_mhz */
    g.valid = true;
    g.temp_c = 45; g.core_mhz = 210; g.gpu_util_pct = 2; g.power_mw = 12000;
    g.power_limit_mw = 140000; g.throttle_mask = GP_THROTTLE_GPU_IDLE;
    gp_session_record_sample(&ss, &g, 6500, 5);
    assert(ss.gpu_samples == 1);
    assert(ss.active_gpu_samples == 0);
    assert(ss.min_core_mhz == 0);

    /* Active gameplay samples */
    g.temp_c = 68; g.core_mhz = 1950; g.gpu_util_pct = 92; g.power_mw = 95000; g.throttle_mask = 0;
    gp_session_record_sample(&ss, &g, 6000, 6);
    g.temp_c = 72; g.core_mhz = 1980; g.gpu_util_pct = 96; g.power_mw = 105000; g.throttle_mask = 0;
    gp_session_record_sample(&ss, &g, 5800, 7);
    assert(ss.gpu_samples == 3);
    assert(ss.active_gpu_samples == 2);
    assert(ss.min_core_mhz == 1950 && ss.max_core_mhz == 1980);
    assert(strstr(gp_session_verdict(&ss), "Healthy") != NULL);

    /* PowerCap ratio uses active_gpu_samples denominator */
    gp_session_reset(&ss, "cs2.exe", 1000, 8192);
    g.core_mhz = 210; g.gpu_util_pct = 1; g.throttle_mask = GP_THROTTLE_GPU_IDLE;
    gp_session_record_sample(&ss, &g, 6000, 2);
    gp_session_record_sample(&ss, &g, 6000, 2);
    gp_session_record_sample(&ss, &g, 6000, 2);
    g.core_mhz = 1850; g.gpu_util_pct = 99; g.throttle_mask = GP_THROTTLE_SW_POWER_CAP;
    gp_session_record_sample(&ss, &g, 6000, 2);
    assert(ss.active_gpu_samples == 1);
    assert(strstr(gp_session_verdict(&ss), "PowerCap") != NULL);

    /* Thermal slowdown */
    gp_session_reset(&ss, "cs2.exe", 1000, 8192);
    g.gpu_util_pct = 98; g.throttle_mask = GP_THROTTLE_SW_THERMAL;
    gp_session_record_sample(&ss, &g, 6000, 3);
    assert(strstr(gp_session_verdict(&ss), "Thermal") != NULL);
}

static void test_guid_validation(void) {
    assert(gp_is_valid_guid_str("381b4222-f694-41f0-9685-ff5bb260df2e"));
    assert(gp_is_valid_guid_str("E9A42B02-D5DF-448D-AA00-03F14749EB61"));
    assert(!gp_is_valid_guid_str("381b4222-f694-41f0-9685-ff5bb260df2"));
    assert(!gp_is_valid_guid_str("zzzzzzzz-f694-41f0-9685-ff5bb260df2e"));
    assert(!gp_is_valid_guid_str(""));
}


static void test_json_and_remove(void) {
    gp_state_t st;
    gp_session_stats_t ss;
    gp_gpu_sample_t g;
    char json[2048];

    gp_state_init(&st);
    assert(gp_state_record_throttled(&st, 1001, 0x20, GP_MEM_PRIO_NORMAL, GP_IO_PRIO_NORMAL, true, true, true, "chrome.exe"));
    assert(gp_state_record_throttled(&st, 1002, 0x20, GP_MEM_PRIO_BELOW_NORMAL, GP_IO_PRIO_LOW, false, false, true, "Discord.exe"));
    assert(gp_state_remove_throttled(&st, 1001));
    assert(!gp_state_is_throttled(&st, 1001));
    assert(gp_state_is_throttled(&st, 1002));

    gp_session_reset(&ss, "cs2.exe", 1000, 8192);
    ss.end_ms = 61000;
    memset(&g, 0, sizeof(g));
    g.valid = true; g.temp_c = 70; g.core_mhz = 1950; g.gpu_util_pct = 95;
    g.power_mw = 100000; g.power_limit_mw = 140000; g.throttle_mask = 0;
    gp_session_record_sample(&ss, &g, 6000, 4);
    assert(gp_session_format_json(&ss, "RTX \"4060\" \\ Laptop", json, sizeof(json)) > 0);
    assert(strstr(json, "RTX \\\"4060\\\" \\\\ Laptop") != NULL);
    assert(strstr(json, "\"game\": \"cs2.exe\"") != NULL);
    assert(strstr(json, "\"duration_sec\": 60") != NULL);
    assert(strstr(json, "\"avg_core_mhz\": 1950") != NULL);
}


static void test_mem_prio_and_ini_roundtrip(void) {
    gp_config_t a, b;
    char buf[8192];
    size_t n;

    gp_config_init_defaults(&a);
    assert(a.enable_mem_priority == true);
    assert(a.throttle_mem_priority == GP_MEM_PRIO_VERY_LOW);

    a.enable_mem_priority = true;
    a.throttle_mem_priority = GP_MEM_PRIO_LOW;
    a.extreme_power_tweaks = true;
    a.throttle_priority = GP_PRIO_IDLE;
    assert(gp_config_parse_text(&a, "[protect]\nobs64.exe\n"));

    n = gp_config_format_ini(&a, buf, sizeof(buf));
    assert(n > 0 && strstr(buf, "enable_mem_priority = true") != NULL);
    assert(strstr(buf, "throttle_mem_priority = low") != NULL);
    assert(strstr(buf, "obs64.exe") != NULL);

    gp_config_init_defaults(&b);
    assert(gp_config_parse_text(&b, buf));
    assert(b.enable_mem_priority == true);
    assert(b.throttle_mem_priority == GP_MEM_PRIO_LOW);
    assert(b.extreme_power_tweaks == true);
    assert(b.throttle_priority == GP_PRIO_IDLE);
    assert(gp_is_protected(&b, "obs64.exe"));
    assert(b.game_count == a.game_count);
    assert(b.throttle_count == a.throttle_count);

    /* Atomic file save + reload round-trip */
    assert(gp_config_save_file(&a, "test_atomic_roundtrip.ini"));
    gp_config_init_defaults(&b);
    assert(gp_config_load_file(&b, "test_atomic_roundtrip.ini"));
    assert(b.throttle_mem_priority == GP_MEM_PRIO_LOW);
    assert(b.enable_cpu_sets == true);
    assert(b.enable_frametime_etw == true);
    assert(b.enable_hog_detector == true);
    remove("test_atomic_roundtrip.ini");
}


static void test_cpu_topology_classifier(void) {
    gp_cpu_topology_t topo;

    /* 1. Intel Hybrid: 4 P-Threads (eff=1) + 4 E-Cores (eff=0) */
    gp_cpu_set_entry_t hybrid[] = {
        {256, 1, 0, 0}, {257, 1, 0, 0}, {258, 1, 0, 1}, {259, 1, 0, 1},
        {260, 0, 0, 2}, {261, 0, 0, 3}, {262, 0, 0, 4}, {263, 0, 0, 5}
    };
    gp_topology_analyze(hybrid, 8, &topo);
    assert(topo.kind == GP_TOPO_HYBRID_ECORE);
    assert(topo.primary_count == 4);
    assert(topo.bg_count == 4);
    assert(topo.bg_ids[0] == 260 && topo.bg_ids[3] == 263);


    /* 1b. Intel 3-tier Hybrid (Core Ultra: P=2, E=1, LP-E=0) -> pins BG to ALL non-P cores (E + LP-E) */
    {
        gp_cpu_set_entry_t three_tier[] = {
            {100, 2, 0, 0}, {101, 2, 0, 0},
            {102, 1, 0, 1}, {103, 1, 0, 2},
            {104, 0, 1, 3}, {105, 0, 1, 4}
        };
        gp_topology_analyze(three_tier, 6, &topo);
        assert(topo.kind == GP_TOPO_HYBRID_ECORE);
        assert(topo.primary_count == 2);
        assert(topo.bg_count == 4);
        assert(topo.bg_ids[0] == 102 && topo.bg_ids[3] == 105);
    }

    /* 2. AMD Multi-CCD (e.g., 7950X3D): same eff=0, two LLC domains (0 and 1) */
    gp_cpu_set_entry_t dual_ccd[] = {
        {256, 0, 0, 0}, {257, 0, 0, 0}, {258, 0, 0, 1}, {259, 0, 0, 1},
        {260, 0, 1, 2}, {261, 0, 1, 2}, {262, 0, 1, 3}, {263, 0, 1, 3}
    };
    gp_topology_analyze(dual_ccd, 8, &topo);
    assert(topo.kind == GP_TOPO_MULTI_CCD);
    assert(topo.primary_count == 4);
    assert(topo.bg_count == 4);
    assert(topo.bg_ids[0] == 260 && topo.bg_ids[3] == 263);

    /* 3. Homogeneous single-LLC CPU */
    gp_cpu_set_entry_t homo[] = {
        {256, 0, 0, 0}, {257, 0, 0, 0}, {258, 0, 0, 1}, {259, 0, 0, 1}
    };
    gp_topology_analyze(homo, 4, &topo);
    assert(topo.kind == GP_TOPO_HOMOGENEOUS);
    assert(topo.bg_count == 0);
}

static void test_frametime_and_hogs(void) {
    gp_session_stats_t ss;
    gp_frametime_summary_t sum;
    gp_gpu_sample_t g;
    char json[4096];
    int i;

    gp_session_reset(&ss, "cs2.exe", 1000, 8192);
    ss.end_ms = 61000;

    /* 990 steady frames @ 5.0 ms (200 FPS) + 10 stutter spikes @ 40.0 ms (25 FPS) */
    for (i = 0; i < 990; i++) {
        assert(!gp_ft_record_ms(&ss.ft, 5.0, 25u));
    }
    /* Duplicate / loading noise must be ignored */
    assert(!gp_ft_record_ms(&ss.ft, 0.05, 25u));
    assert(!gp_ft_record_ms(&ss.ft, 900.0, 25u));

    memset(&g, 0, sizeof(g));
    g.valid = true; g.throttle_mask = GP_THROTTLE_SW_POWER_CAP;
    for (i = 0; i < 10; i++) {
        assert(gp_ft_record_ms(&ss.ft, 40.0, 25u));
        gp_ft_attribute_stutter(&ss.ft, &g, 6000);
    }

    assert(ss.ft.total_frames == 1000ULL);
    assert(ss.ft.stutter_count == 10u);
    assert(ss.ft.stutter_gpu_power == 10u);

    assert(gp_ft_compute_summary(&ss.ft, &sum));
    assert(sum.valid);
    /* Avg ms = (990*5 + 10*40)/1000 = 5.35ms -> ~186.9 FPS */
    assert(sum.avg_fps > 185.0 && sum.avg_fps < 189.0);
    /* Worst 1% (10 frames) are all 40.0ms -> 1% Low = 25.0 FPS */
    assert(sum.low_1_fps > 24.5 && sum.low_1_fps < 25.5);
    assert(sum.low_01_fps > 24.5 && sum.low_01_fps < 25.5);

    /* Record suspect background CPU hog */
    gp_session_record_hog(&ss, "C:\\Apps\\updater.exe", 14.5, true);
    gp_session_record_hog(&ss, "updater.exe", 18.2, true);
    ss.ft.stutter_cpu_hog = 2u;
    assert(ss.hog_count == 1);
    assert(ss.hogs[0].hits == 2u);
    assert(ss.hogs[0].peak_cpu_pct > 18.0);
    assert(strstr(gp_session_verdict(&ss), "CPU hog") != NULL);

    assert(gp_session_format_json(&ss, "RTX 4060", json, sizeof(json)) > 0);
    assert(strstr(json, "\"low_1_fps\": 25.0") != NULL);
    assert(strstr(json, "\"stutter_spikes\": 10") != NULL);
    assert(strstr(json, "\"name\": \"updater.exe\"") != NULL);
}


static void test_crash_snapshot_roundtrip(void) {
    gp_state_snapshot_t a, b;
    char buf[4096];
    size_t n;

    memset(&a, 0, sizeof(a));
    strcpy(a.prev_power_guid, "381b4222-f694-41f0-9685-ff5bb260df2e");
    a.throttled[0].pid = 4242;
    a.throttled[0].orig_priority = 0x20;
    a.throttled[0].orig_mem_priority = GP_MEM_PRIO_NORMAL;
    a.throttled[0].ecoqos_applied = true;
    a.throttled[0].cpu_sets_pinned = true;
    strcpy(a.throttled[0].name, "chrome.exe");
    a.throttled[1].pid = 8080;
    a.throttled[1].orig_priority = 0x20;
    a.throttled[1].orig_mem_priority = GP_MEM_PRIO_BELOW_NORMAL;
    a.throttled[1].ecoqos_applied = false;
    a.throttled[1].cpu_sets_pinned = false;
    strcpy(a.throttled[1].name, "Discord.exe");
    a.throttled_count = 2;

    n = gp_snapshot_format(&a, buf, sizeof(buf));
    assert(n > 0);
    assert(strstr(buf, "prev_power_guid=381b4222-f694-41f0-9685-ff5bb260df2e") != NULL);
    assert(strstr(buf, "pid2=4242,32,5,1,1,0,0,chrome.exe") != NULL);

    assert(gp_snapshot_parse(&b, buf));
    assert(strcmp(b.prev_power_guid, a.prev_power_guid) == 0);
    assert(b.throttled_count == 2);
    assert(b.throttled[0].pid == 4242 && b.throttled[0].ecoqos_applied && b.throttled[0].cpu_sets_pinned);
    assert(strcmp(b.throttled[0].name, "chrome.exe") == 0);
    assert(b.throttled[1].pid == 8080 && !b.throttled[1].ecoqos_applied && !b.throttled[1].cpu_sets_pinned);
    assert(strcmp(b.throttled[1].name, "Discord.exe") == 0);

    /* Backward compatibility: power-GUID-only state.ini from <= v0.5.3 */
    assert(gp_snapshot_parse(&b, "prev_power_guid=E9A42B02-D5DF-448D-AA00-03F14749EB61\n"));
    assert(strcmp(b.prev_power_guid, "E9A42B02-D5DF-448D-AA00-03F14749EB61") == 0);
    assert(b.throttled_count == 0);
}


static void test_hotreload_game_pruning_and_per_pid_qpc(void) {
    gp_config_t cfg;
    gp_state_t st;
    gp_game_entry_t *g1, *g2;

    gp_config_init_defaults(&cfg);
    gp_state_init(&st);

    assert(gp_state_on_proc_start(&st, &cfg, 500, 9999, "cs2.exe") == GP_ACT_ENTER_BOOST);
    assert(gp_state_on_proc_start(&st, &cfg, 501, 9999, "r5apex.exe") == GP_ACT_NONE);
    g1 = gp_state_find_game(&st, 500);
    g2 = gp_state_find_game(&st, 501);
    assert(g1 && g2 && g1 != g2);
    g1->last_present_qpc = 123456ULL;
    g2->last_present_qpc = 789012ULL;
    assert(gp_state_find_game(&st, 500)->last_present_qpc == 123456ULL);
    assert(gp_state_find_game(&st, 501)->last_present_qpc == 789012ULL);

    /* Remove r5apex.exe from [games]: cs2.exe remains, stays boosted */
    assert(gp_config_parse_text(&cfg, "[games]\ncs2.exe\n"));
    assert(gp_state_prune_unwatched_games(&st, &cfg) == GP_ACT_NONE);
    assert(st.boost_active && st.active_game_count == 1);
    assert(gp_state_find_game(&st, 500) != NULL);
    assert(gp_state_find_game(&st, 501) == NULL);

    /* Remove cs2.exe too: must exit boost */
    assert(gp_config_parse_text(&cfg, "[games]\ndota2.exe\n"));
    assert(gp_state_prune_unwatched_games(&st, &cfg) == GP_ACT_EXIT_BOOST);
    assert(!st.boost_active && st.active_game_count == 0);
}


static void test_v060_snapshot_v2_and_legacy(void) {
    gp_state_snapshot_t a, b;
    char buf[4096];
    size_t n;

    memset(&a, 0, sizeof(a));
    strcpy(a.prev_power_guid, "381b4222-f694-41f0-9685-ff5bb260df2e");
    a.afterburner_idle_profile = 1u;
    strcpy(a.afterburner_path, "C:\\Program Files (x86)\\MSI Afterburner\\MSIAfterburner.exe");
    a.throttled[0].pid = 4242;
    a.throttled[0].orig_priority = 0x20;
    a.throttled[0].orig_mem_priority = GP_MEM_PRIO_NORMAL;
    a.throttled[0].orig_io_priority = GP_IO_PRIO_NORMAL;
    a.throttled[0].ecoqos_applied = true;
    a.throttled[0].cpu_sets_pinned = true;
    a.throttled[0].io_prio_applied = true;
    strcpy(a.throttled[0].name, "7zFM.exe");
    a.throttled_count = 1;

    n = gp_snapshot_format(&a, buf, sizeof(buf));
    assert(n > 0);
    assert(strstr(buf, "pid2=4242,32,5,1,1,1,2,7zFM.exe") != NULL);
    assert(strstr(buf, "afterburner_idle_profile=1") != NULL);

    assert(gp_snapshot_parse(&b, buf));
    assert(b.afterburner_idle_profile == 1u);
    assert(strstr(b.afterburner_path, "MSIAfterburner.exe") != NULL);
    assert(b.throttled_count == 1);
    assert(b.throttled[0].io_prio_applied && b.throttled[0].orig_io_priority == GP_IO_PRIO_NORMAL);
    assert(strcmp(b.throttled[0].name, "7zFM.exe") == 0);

    /* Afterburner-only snapshot (switch_power_plan=false, 0 PIDs) must parse as valid */
    assert(gp_snapshot_parse(&b, "afterburner_idle_profile=2\nafterburner_path=C:\\AB\\MSIAfterburner.exe\n"));
    assert(b.afterburner_idle_profile == 2u && b.throttled_count == 0);
    /* Broken Afterburner snapshot without path must be rejected */
    assert(!gp_snapshot_parse(&b, "afterburner_idle_profile=2\n"));

    /* Backward compatibility with v0.5.4..v0.5.7 legacy pid= format */
    assert(gp_snapshot_parse(&b, "prev_power_guid=381b4222-f694-41f0-9685-ff5bb260df2e\npid=777,32,5,1,0,chrome.exe\n"));
    assert(b.throttled_count == 1);
    assert(b.throttled[0].pid == 777 && !b.throttled[0].io_prio_applied);
    assert(strcmp(b.throttled[0].name, "chrome.exe") == 0);
}

static void test_timeline_compaction_and_html_svg(void) {
    gp_session_stats_t ss;
    gp_gpu_sample_t g;
    char *html = (char *)malloc(131072);
    size_t n;
    uint32_t t;
    uint32_t total_stutters = 0;

    assert(html != NULL);
    gp_session_reset(&ss, "cs2<script>.exe", 1000, 9000);
    ss.end_ms = 1001000; /* 1000 seconds */

    for (t = 0; t < 200; t++) gp_ft_record_ms(&ss.ft, 4.8, 25u);
    gp_ft_record_ms(&ss.ft, 36.0, 25u);
    gp_session_record_hog(&ss, "bad<hog>.exe", 12.4, true);

    /* Feed 900 points (> GP_MAX_TIMELINE_PTS=360) to trigger multiple 2:1 compactions */
    memset(&g, 0, sizeof(g));
    g.valid = true; g.temp_c = 71; g.core_mhz = 1920; g.power_mw = 95000; g.power_limit_mw = 120000;
    for (t = 1; t <= 900; t++) {
        uint32_t st = (t == 100 || t == 500 || t == 850) ? 1u : 0u;
        g.throttle_mask = (t == 500) ? GP_THROTTLE_SW_POWER_CAP : 0ULL;
        gp_session_record_sample(&ss, &g, 7500, 3);
        gp_session_record_timeline(&ss, t, 2080u, &g, st);
    }
    assert(ss.timeline_count <= GP_MAX_TIMELINE_PTS);
    assert(ss.timeline_count >= GP_MAX_TIMELINE_PTS / 2);
    for (t = 0; t < (uint32_t)ss.timeline_count; t++) total_stutters += ss.timeline[t].stutters;
    assert(total_stutters == 3u); /* Zero stutter spikes lost across compactions! */

    n = gp_session_format_html(&ss, "RTX <4060> & \"Ti\"", html, 131072);
    assert(n > 1000);
    assert(strstr(html, "<!DOCTYPE html>") != NULL);
    assert(strstr(html, "<svg viewBox=") != NULL);
    assert(strstr(html, "<polyline") != NULL);
    /* Verify strict HTML escaping (XSS-safe) */
    assert(strstr(html, "<script>") == NULL);
    assert(strstr(html, "cs2&lt;script&gt;.exe") != NULL);
    assert(strstr(html, "RTX &lt;4060&gt; &amp; &quot;Ti&quot;") != NULL);
    assert(strstr(html, "bad&lt;hog&gt;.exe") != NULL);
    free(html);
}

static void test_json_compare_engine(void) {
    gp_session_stats_t sa, sb;
    gp_gpu_sample_t g;
    char ja[4096], jb[4096], cmp[4096];
    gp_report_summary_t ra, rb;
    int i;

    gp_session_reset(&sa, "cs2.exe", 0, 8000);
    sa.end_ms = 600000;
    for (i = 0; i < 480; i++) gp_ft_record_ms(&sa.ft, 6.0, 25u);
    for (i = 0; i < 20; i++) gp_ft_record_ms(&sa.ft, 35.0, 25u);
    memset(&g, 0, sizeof(g));
    g.valid = true; g.temp_c = 78; g.core_mhz = 1800; g.gpu_util_pct = 95;
    g.power_mw = 115000; g.power_limit_mw = 120000; g.throttle_mask = GP_THROTTLE_SW_POWER_CAP;
    gp_session_record_sample(&sa, &g, 5000, 4);
    assert(gp_session_format_json(&sa, "RTX 4060", ja, sizeof(ja)) > 0);

    gp_session_reset(&sb, "cs2.exe", 0, 8000);
    sb.end_ms = 600000;
    for (i = 0; i < 498; i++) gp_ft_record_ms(&sb.ft, 5.0, 25u);
    for (i = 0; i < 2; i++) gp_ft_record_ms(&sb.ft, 26.0, 25u);
    g.temp_c = 70; g.core_mhz = 1950; g.power_mw = 95000; g.throttle_mask = 0;
    gp_session_record_sample(&sb, &g, 6200, 4);
    assert(gp_session_format_json(&sb, "RTX 4060", jb, sizeof(jb)) > 0);

    assert(gp_report_parse_json(ja, &ra));
    assert(gp_report_parse_json(jb, &rb));
    assert(strcmp(ra.game, "cs2.exe") == 0);
    assert(strcmp(rb.gpu_name, "RTX 4060") == 0);
    assert(rb.avg_fps > ra.avg_fps);
    assert(rb.low_1_fps > ra.low_1_fps);
    assert(rb.stutter_spikes < ra.stutter_spikes);

    assert(gp_report_format_compare(&ra, "before.json", &rb, "after.json", cmp, sizeof(cmp)) > 0);
    assert(strstr(cmp, "1% Low FPS") != NULL);
    assert(strstr(cmp, "[BETTER]") != NULL);
    /* Lower GPU power from undervolting must be neutral (never labeled [WORSE]) */
    assert(strstr(cmp, "[WORSE]") == NULL);
    /* Escaped trailing backslash inside GPU string must not break object span parser */
    assert(gp_session_format_json(&sb, "RTX 4060\\", jb, sizeof(jb)) > 0);
    assert(gp_report_parse_json(jb, &rb) && rb.gpu_samples == 1 && rb.avg_core_mhz == 1950);
}

static void test_autostart_xml_and_v060_config(void) {
    char xml[4096];
    gp_config_t a, b;
    char ini[8192];

    assert(gp_format_autostart_xml("C:\\Apps\\A&B\\gamepulse.exe", "C:\\Apps\\A&B", true, xml, sizeof(xml)) > 0);
    assert(strstr(xml, "encoding=\"UTF-16\"") != NULL);
    assert(strstr(xml, "<RunLevel>HighestAvailable</RunLevel>") != NULL);
    assert(strstr(xml, "<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>") != NULL);
    assert(strstr(xml, "<ExecutionTimeLimit>PT0S</ExecutionTimeLimit>") != NULL);
    assert(strstr(xml, "<Command>&quot;C:\\Apps\\A&amp;B\\gamepulse.exe&quot;</Command>") != NULL);

    gp_config_init_defaults(&a);
    a.enable_io_priority = true;
    a.throttle_io_priority = GP_IO_PRIO_LOW;
    a.only_boost_power_on_ac = false;
    a.save_html_reports = true;
    a.afterburner_game_profile = 2u;
    a.afterburner_idle_profile = 1u;
    assert(gp_config_format_ini(&a, ini, sizeof(ini)) > 0);

    gp_config_init_defaults(&b);
    assert(gp_config_parse_text(&b, ini));
    assert(b.enable_io_priority == true);
    assert(b.throttle_io_priority == GP_IO_PRIO_LOW);
    assert(b.only_boost_power_on_ac == false);
    assert(b.save_html_reports == true);
    assert(b.afterburner_game_profile == 2u);
    assert(b.afterburner_idle_profile == 1u);
}


static void test_v070_profiles_and_page_faults(void) {
    gp_config_bundle_t b;
    gp_config_t resolved;
    gp_frametime_stats_t ft;
    gp_gpu_sample_t g;
    const char *ini =
        "[general]\n"
        "stutter_threshold_ms = 25\n"
        "extreme_power_tweaks = false\n"
        "enable_high_res_timer = false\n"
        "afterburner_game_profile = 1\n"
        "[games]\n"
        "cs2.exe\n"
        "Cyberpunk2077.exe\n"
        "[profile:cs2.exe]\n"
        "stutter_threshold_ms = 12\n"
        "enable_high_res_timer = true\n"
        "afterburner_game_profile = 2\n"
        "7zFM.exe\n";

    gp_config_bundle_init(&b);
    assert(gp_config_bundle_parse_text(&b, ini));

    gp_config_resolve_for_game(&b, "cs2.exe", &resolved);
    assert(resolved.stutter_threshold_ms == 12u);
    assert(resolved.enable_high_res_timer == true);
    assert(resolved.afterburner_game_profile == 2u);
    assert(gp_is_throttle_target(&resolved, "7zFM.exe"));

    gp_config_resolve_for_game(&b, "Cyberpunk2077.exe", &resolved);
    assert(resolved.stutter_threshold_ms == 25u);
    assert(resolved.enable_high_res_timer == false);
    assert(resolved.afterburner_game_profile == 1u);
    assert(!gp_is_throttle_target(&resolved, "7zFM.exe"));
    {
        char bini[8192];
        gp_config_bundle_t b2;
        assert(gp_config_bundle_format_ini(&b, bini, sizeof(bini)) > 0);
        assert(strstr(bini, "[profile:cs2.exe]") != NULL);
        gp_config_bundle_init(&b2);
        assert(gp_config_bundle_parse_text(&b2, bini));
        gp_config_resolve_for_game(&b2, "cs2.exe", &resolved);
        assert(resolved.stutter_threshold_ms == 12u && resolved.enable_high_res_timer == true);
        assert(gp_is_throttle_target(&resolved, "7zFM.exe"));
    }

    gp_ft_reset(&ft);
    memset(&g, 0, sizeof(g));
    g.valid = true;
    gp_ft_attribute_stutter_ex(&ft, &g, 8192u, 600u);
    assert(ft.stutter_page_faults == 1u);
    {
        gp_session_stats_t ss;
        char jbuf[4096];
        char *hbuf = (char *)malloc(65536);
        assert(hbuf != NULL);
        gp_session_reset(&ss, "cs2.exe", 0, 8192);
        ss.end_ms = 60000;
        gp_ft_record_ms(&ss.ft, 5.0, 25u);
        gp_ft_record_ms(&ss.ft, 40.0, 25u);
        gp_ft_attribute_stutter_ex(&ss.ft, &g, 8192u, 600u);
        assert(gp_session_format_json(&ss, "RTX", jbuf, sizeof(jbuf)) > 0);
        assert(strstr(jbuf, "\"page_faults\": 1") != NULL);
        assert(gp_session_format_html(&ss, "RTX", hbuf, 65536) > 0);
        assert(strstr(hbuf, "PF 1") != NULL);
        free(hbuf);
    }
}

static void test_dxgi_swapchain_filtering(void) {
    gp_game_entry_t ge;
    double dt = 0.0;
    const uint64_t freq = 10000000ULL; /* 10 MHz QPC (1 ms = 10000 ticks) */

    memset(&ge, 0, sizeof(ge));
    /* First frame adopts primary swapchain 0x1000 without producing dt */
    assert(!gp_game_accept_present(&ge, 0x1000ULL, 100000ULL, freq, &dt));
    assert(ge.primary_swapchain == 0x1000ULL);

    /* Secondary/overlay swapchain 0x2000 1ms later must be ignored (no fake 1000 FPS) */
    assert(!gp_game_accept_present(&ge, 0x2000ULL, 110000ULL, freq, &dt));
    assert(ge.primary_swapchain == 0x1000ULL);

    /* Real next frame on primary swapchain 0x1000 (5.0 ms later) */
    assert(gp_game_accept_present(&ge, 0x1000ULL, 150000ULL, freq, &dt));
    assert(dt > 4.9 && dt < 5.1);

    /* Primary goes silent > 1.2s (resolution change / swapchain recreate -> 0x3000) */
    assert(!gp_game_accept_present(&ge, 0x3000ULL, 150000ULL + 12000000ULL, freq, &dt));
    assert(ge.primary_swapchain == 0x3000ULL);

    /* Next frame on new primary swapchain 0x3000 (8.0 ms later) works seamlessly */
    assert(gp_game_accept_present(&ge, 0x3000ULL, 150000ULL + 12080000ULL, freq, &dt));
    assert(dt > 7.9 && dt < 8.1);
}

static void test_v110_log_ring_and_theme_and_steam(void) {
    /* 1. Ring buffer ordering & wrap-around */
    gp_log_ring_t ring;
    gp_log_entry_t out[8];
    size_t n;
    int i;

    gp_log_init(&ring);
    for (i = 1; i <= 215; i++) {
        char msg[64];
        snprintf(msg, sizeof(msg), "event-%d", i);
        gp_log_push(&ring, (uint8_t)(i % 3), "21:30:00", msg);
    }
    assert(ring.count == GP_LOG_MAX_ENTRIES);
    n = gp_log_copy_recent(&ring, out, 4);
    assert(n == 4);
    assert(strcmp(out[0].text, "event-215") == 0);
    assert(strcmp(out[1].text, "event-214") == 0);
    assert(strcmp(out[3].text, "event-212") == 0);
    gp_log_clear(&ring);
    assert(gp_log_copy_recent(&ring, out, 4) == 0);

    /* 2. ui_theme INI round-trip */
    {
        gp_config_t a, b;
        char ini[8192];
        gp_config_init_defaults(&a);
        assert(a.ui_theme == GP_THEME_AUTO);
        a.ui_theme = GP_THEME_DARK;
        assert(gp_config_format_ini(&a, ini, sizeof(ini)) > 0);
        assert(strstr(ini, "ui_theme = dark") != NULL);
        gp_config_init_defaults(&b);
        assert(gp_config_parse_text(&b, ini));
        assert(b.ui_theme == GP_THEME_DARK);
    }

    /* 3. Per-game profile upsert & remove */
    {
        gp_config_bundle_t bun;
        gp_game_profile_t p;
        gp_config_t res;
        gp_config_bundle_init(&bun);
        memset(&p, 0, sizeof(p));
        snprintf(p.game_name, sizeof(p.game_name), "cs2");
        p.has_stutter_threshold_ms = true;
        p.stutter_threshold_ms = 14u;
        p.has_high_res_timer = true;
        p.enable_high_res_timer = true;
        p.has_ab_game_profile = true;
        p.afterburner_game_profile = 3u;
        assert(gp_config_bundle_upsert_profile(&bun, &p));
        gp_config_resolve_for_game(&bun, "cs2.exe", &res);
        assert(res.stutter_threshold_ms == 14u && res.enable_high_res_timer && res.afterburner_game_profile == 3u);
        assert(gp_config_bundle_remove_profile(&bun, "CS2.EXE"));
        gp_config_resolve_for_game(&bun, "cs2.exe", &res);
        assert(res.stutter_threshold_ms == 25u && !res.enable_high_res_timer);
    }

    /* 4. Steam libraryfolders.vdf & appmanifest_*.acf pure-C parsers */
    {
        const char *vdf =
            "\"libraryfolders\"\n{\n"
            "  \"0\" {\n    \"path\"  \"C:\\\\Program Files (x86)\\\\Steam\"\n  }\n"
            "  \"1\" {\n    \"path\"  \"D:\\\\SteamLibrary\"\n  }\n"
            "  \"2\" {\n    \"path\"  \"D:\\\\SteamLibrary\"\n  }\n"
            "}\n";
        char paths[4][GP_MAX_PATH_UTF8];
        size_t cnt = gp_parse_steam_library_paths(vdf, paths, 4);
        assert(cnt == 2);
        assert(strcmp(paths[0], "C:\\Program Files (x86)\\Steam") == 0);
        assert(strcmp(paths[1], "D:\\SteamLibrary") == 0);
    }
    {
        const char *acf =
            "\"AppState\"\n{\n"
            "  \"appid\" \"730\"\n"
            "  \"name\" \"Counter-Strike 2\"\n"
            "  \"installdir\" \"Counter-Strike Global Offensive\"\n"
            "}\n";
        char gname[128], idir[128];
        uint32_t appid = 0;
        assert(gp_parse_steam_acf_meta(acf, gname, sizeof(gname), idir, sizeof(idir), &appid));
        assert(appid == 730u);
        assert(strcmp(gname, "Counter-Strike 2") == 0);
        assert(strcmp(idir, "Counter-Strike Global Offensive") == 0);
    }

    /* 5. Non-game helper exe filter */
    assert(gp_is_non_game_helper_exe("UnityCrashHandler64.exe"));
    assert(gp_is_non_game_helper_exe("VC_redist.x64.exe"));
    assert(gp_is_non_game_helper_exe("unins000.exe"));
    assert(gp_is_non_game_helper_exe("EasyAntiCheat_EOS_Setup.exe"));
    assert(!gp_is_non_game_helper_exe("cs2.exe"));
    assert(!gp_is_non_game_helper_exe("Cyberpunk2077.exe"));
    assert(!gp_is_non_game_helper_exe("ELDENRING.exe"));

    /* 6. v1.1.1 regressions: Steam non-game tools, UE CEF helpers, forward-slash VDF paths */
    assert(gp_is_non_game_helper_exe("UnrealCEFSubProcess.exe"));
    assert(gp_is_non_game_helper_exe("wallpaper64.exe"));
    assert(gp_is_non_game_helper_exe("LosslessScaling.exe"));
    assert(gp_is_non_game_helper_exe("QtWebEngineProcess.exe"));
    assert(gp_is_steam_non_game_appid(228980u));  /* Steamworks Redist */
    assert(gp_is_steam_non_game_appid(431960u));  /* Wallpaper Engine */
    assert(gp_is_steam_non_game_appid(993090u));  /* Lossless Scaling */
    assert(!gp_is_steam_non_game_appid(730u));    /* CS2 */
    {
        const char *vdf_slash =
            "\"libraryfolders\"\n{\n"
            "  \"0\" { \"path\" \"D:/Games/SteamLibrary/\" }\n"
            "  \"1\" { \"path\" \"D:\\\\Games\\\\SteamLibrary\" }\n"
            "}\n";
        char paths[4][GP_MAX_PATH_UTF8];
        size_t cnt = gp_parse_steam_library_paths(vdf_slash, paths, 4);
        assert(cnt == 1);
        assert(strcmp(paths[0], "D:\\Games\\SteamLibrary") == 0);
    }

    /* 7. v1.1.2 regressions: orig_captured default & multi-game primary failover */
    {
        gp_config_t c;
        gp_state_t st;
        gp_config_init_defaults(&c);
        gp_state_init(&st);
        assert(gp_state_on_proc_start(&st, &c, 100, 9999, "cs2.exe") == GP_ACT_ENTER_BOOST);
        assert(gp_state_on_proc_start(&st, &c, 200, 9999, "r5apex.exe") == GP_ACT_NONE);
        assert(gp_state_record_throttled(&st, 300, 0x20, GP_MEM_PRIO_NORMAL, GP_IO_PRIO_NORMAL, true, false, false, "chrome.exe"));
        assert(st.throttled[0].orig_captured == true);
        /* Primary cs2.exe exits -> r5apex.exe becomes active_games[0] while boost remains active */
        assert(gp_state_on_proc_stop(&st, 100) == GP_ACT_NONE);
        assert(st.boost_active && st.active_game_count == 1);
        assert(strcmp(st.active_games[0].name, "r5apex.exe") == 0);
        assert(gp_state_on_proc_stop(&st, 200) == GP_ACT_EXIT_BOOST);
        assert(!st.boost_active);
    }

    /* 8. v1.1.4 regressions: non-elevating CPU priority rank, empty afterburner_path round-trip, PF verdict */
    {
        /* IDLE (0x40) must NEVER be elevated to BELOW_NORMAL */
        assert(!gp_win32_prio_should_lower(0x00000040u, GP_PRIO_BELOW_NORMAL));
        assert(!gp_win32_prio_should_lower(0x00000040u, GP_PRIO_IDLE));
        assert(!gp_win32_prio_should_lower(0x00004000u, GP_PRIO_BELOW_NORMAL));
        assert(gp_win32_prio_should_lower(0x00004000u, GP_PRIO_IDLE));
        assert(gp_win32_prio_should_lower(0x00000020u, GP_PRIO_BELOW_NORMAL));
        assert(gp_win32_prio_should_lower(0x00000020u, GP_PRIO_IDLE));
        assert(!gp_win32_prio_should_lower(0x00000020u, GP_PRIO_KEEP));
        assert(!gp_win32_prio_should_lower(0u, GP_PRIO_IDLE));
    }
    {
        gp_config_t a, b;
        char ini[8192];
        gp_config_init_defaults(&a);
        a.afterburner_path[0] = '\0';
        assert(gp_config_format_ini(&a, ini, sizeof(ini)) > 0);
        assert(strstr(ini, "afterburner_path = \n") != NULL);
        gp_config_init_defaults(&b);
        assert(b.afterburner_path[0] != '\0');
        assert(gp_config_parse_text(&b, ini));
        assert(b.afterburner_path[0] == '\0');
    }
    {
        gp_session_stats_t ss;
        gp_session_reset(&ss, "cs2.exe", 0, 8192);
        ss.ft.stutter_page_faults = 4u;
        assert(strstr(gp_session_verdict(&ss), "page-fault") != NULL);
    }

    /* 9. v1.1.5 regressions: focus-lifted crash snapshot filtering & 0 MHz mobile GPU idle guard */
    {
        gp_state_t st;
        gp_state_snapshot_t snap;
        char buf[2048];
        gp_state_init(&st);
        /* PID 1001: actively throttled -> MUST appear in state.ini */
        assert(gp_state_record_throttled(&st, 1001u, 0x20u, GP_MEM_PRIO_NORMAL, GP_IO_PRIO_NORMAL,
                                         true, false, false, "chrome.exe"));
        /* PID 1002: focus-lifted (user Alt-Tabbed to notepad) -> MUST NOT appear in state.ini */
        assert(gp_state_record_throttled(&st, 1002u, 0x20u, GP_MEM_PRIO_NORMAL, GP_IO_PRIO_NORMAL,
                                         true, false, false, "notepad.exe"));
        st.throttled[1].focus_lifted = true;
        /* PID 1003: spawned while focused, never throttled -> MUST NOT appear in state.ini */
        assert(gp_state_record_throttled(&st, 1003u, 0u, GP_MEM_PRIO_KEEP, GP_IO_PRIO_NORMAL,
                                         false, false, false, "notepad.exe"));
        st.throttled[2].focus_lifted = true;
        st.throttled[2].orig_captured = false;

        gp_state_build_snapshot(&st, "381b4222-f694-41f0-9685-ff5bb260df2e", 0u, "", &snap);
        assert(snap.throttled_count == 1u);
        assert(snap.throttled[0].pid == 1001u);
        assert(gp_snapshot_format(&snap, buf, sizeof(buf)) > 0);
        assert(strstr(buf, "chrome.exe") != NULL);
        assert(strstr(buf, "notepad.exe") == NULL);

        /* If ALL processes are focus-lifted and no power/AB state is pending, snapshot is empty */
        st.throttled[0].focus_lifted = true;
        gp_state_build_snapshot(&st, "", 0u, "", &snap);
        assert(snap.throttled_count == 0u);
        assert(gp_snapshot_format(&snap, buf, sizeof(buf)) == 0u);
    }
    {
        gp_session_stats_t ss;
        gp_gpu_sample_t g;
        gp_session_reset(&ss, "cs2.exe", 0, 8192);
        memset(&g, 0, sizeof(g));
        /* MX350 idle sample: util=17%, core_mhz=0 -> must NOT dilute active_gpu_samples */
        g.valid = true; g.temp_c = 50u; g.core_mhz = 0u; g.gpu_util_pct = 17u;
        g.throttle_mask = GP_THROTTLE_GPU_IDLE;
        gp_session_record_sample(&ss, &g, 7000u, 1u);
        assert(ss.gpu_samples == 1u && ss.active_gpu_samples == 0u);
        /* Active gameplay sample */
        g.core_mhz = 1600u; g.gpu_util_pct = 90u; g.throttle_mask = 0ULL;
        gp_session_record_sample(&ss, &g, 6800u, 1u);
        assert(ss.active_gpu_samples == 1u && ss.min_core_mhz == 1600u);
    }

    /* 10. v1.1.6 regressions: empty afterburner_path snapshot guard + no-power/idle HTML KPI rendering */
    {
        gp_state_t st;
        gp_state_snapshot_t snap;
        char buf[1024];
        gp_state_init(&st);

        /* Non-zero profile with empty afterburner_path must NOT emit afterburner fields */
        gp_state_build_snapshot(&st, "", 2u, "", &snap);
        assert(snap.afterburner_idle_profile == 0u);
        assert(snap.afterburner_path[0] == '\0');
        assert(gp_snapshot_format(&snap, buf, sizeof(buf)) == 0u);

        /* Valid profile + path MUST emit afterburner fields */
        gp_state_build_snapshot(&st, "", 2u, "C:\\AB\\MSIAfterburner.exe", &snap);
        assert(snap.afterburner_idle_profile == 2u);
        assert(gp_snapshot_format(&snap, buf, sizeof(buf)) > 0u);
        assert(strstr(buf, "afterburner_idle_profile=2") != NULL);
        assert(strstr(buf, "afterburner_path=C:\\AB\\MSIAfterburner.exe") != NULL);
    }
    {
        gp_session_stats_t ss;
        gp_gpu_sample_t g;
        char *html = (char *)malloc(65536u);
        assert(html != NULL);

        /* No power sensor + idle 0 MHz GPU */
        gp_session_reset(&ss, "cs2.exe", 0, 8192);
        ss.end_ms = 30000;
        memset(&g, 0, sizeof(g));
        g.valid = true; g.temp_c = 48u; g.core_mhz = 0u; g.gpu_util_pct = 10u;
        g.throttle_mask = GP_THROTTLE_GPU_IDLE;
        gp_session_record_sample(&ss, &g, 7500u, 0u);
        assert(gp_session_format_html(&ss, "MX350", html, 65536u) > 0u);
        assert(strstr(html, "Power sensor N/A") != NULL);
        assert(strstr(html, ">Idle<") != NULL);

        /* Active clock + power sensor present */
        g.core_mhz = 1750u; g.power_mw = 15000u; g.power_limit_mw = 18000u;
        g.gpu_util_pct = 95u; g.throttle_mask = 0ULL;
        gp_session_record_sample(&ss, &g, 7400u, 0u);
        assert(gp_session_format_html(&ss, "MX350", html, 65536u) > 0u);
        assert(strstr(html, "GPU Temp / Power") != NULL);
        assert(strstr(html, "1750 MHz") != NULL);
        free(html);
    }

    /* 11. v1.1.8 regressions: --compare 0-baseline percentage shows n/a instead of +0.0% */
    {
        gp_report_summary_t a, b;
        char cmp[4096];
        memset(&a, 0, sizeof(a));
        memset(&b, 0, sizeof(b));
        a.valid = true; snprintf(a.game, sizeof(a.game), "cs2.exe"); a.duration_sec = 60;
        b.valid = true; snprintf(b.game, sizeof(b.game), "cs2.exe"); b.duration_sec = 60;
        a.total_frames = 0; a.avg_fps = 0.0;
        b.total_frames = 6000; b.avg_fps = 120.0; b.low_1_fps = 95.0;
        assert(gp_report_format_compare(&a, "a.json", &b, "b.json", cmp, sizeof(cmp)) > 0);
        assert(strstr(cmp, "+120.0 (   n/a) [BETTER]") != NULL);
        assert(strstr(cmp, "+120.0 ( +0.0%)") == NULL);
        /* Equal 0 vs 0 still shows +0.0% */
        assert(strstr(cmp, "+0.0 ( +0.0%)") != NULL);
    }

    /* 12. v1.1.9 regressions: 4-LLC multi-CCD split, quoted afterburner_path, UTF-8 bundle save/load */
    {
        gp_cpu_set_entry_t quad_ccd[] = {
            {10, 0, 0, 0}, {11, 0, 0, 1},
            {12, 0, 1, 2}, {13, 0, 1, 3},
            {14, 0, 2, 4}, {15, 0, 2, 5},
            {16, 0, 3, 6}, {17, 0, 3, 7}
        };
        gp_cpu_topology_t topo;
        gp_topology_analyze(quad_ccd, 8, &topo);
        assert(topo.kind == GP_TOPO_MULTI_CCD);
        assert(topo.primary_count == 2u);
        assert(topo.bg_count == 6u);
        assert(topo.bg_ids[0] == 12u && topo.bg_ids[5] == 17u);
    }
    {
        gp_config_bundle_t b1, b2;
        const char *utf8_ini = "test_中文配置_v119.ini";
        gp_config_bundle_init(&b1);
        assert(gp_config_bundle_parse_text(&b1,
            "[general]\n"
            "afterburner_path = \"C:\\Program Files (x86)\\MSI Afterburner\\MSIAfterburner.exe\"\n"
            "[games]\ncs2.exe\n"));
        assert(strcmp(b1.base_cfg.afterburner_path,
                      "C:\\Program Files (x86)\\MSI Afterburner\\MSIAfterburner.exe") == 0);
        assert(gp_config_bundle_save_file(&b1, utf8_ini));
        gp_config_bundle_init(&b2);
        assert(gp_config_bundle_load_file(&b2, utf8_ini));
        assert(strcmp(b2.base_cfg.afterburner_path, b1.base_cfg.afterburner_path) == 0);
        remove(utf8_ini);
    }
}

int main(void) {
    test_guardrails();
    test_ini_parser();
    test_state_machine();
    test_telemetry_and_idle_filtering();
    test_guid_validation();
    test_json_and_remove();
    test_mem_prio_and_ini_roundtrip();
    test_cpu_topology_classifier();
    test_frametime_and_hogs();
    test_crash_snapshot_roundtrip();
    test_hotreload_game_pruning_and_per_pid_qpc();
    test_v060_snapshot_v2_and_legacy();
    test_timeline_compaction_and_html_svg();
    test_json_compare_engine();
    test_autostart_xml_and_v060_config();
    test_v070_profiles_and_page_faults();
    test_dxgi_swapchain_filtering();
    test_v110_log_ring_and_theme_and_steam();
    printf("[PASS] All GamePulse v%s core & telemetry unit tests passed.\n", GP_VERSION);
    return 0;
}
