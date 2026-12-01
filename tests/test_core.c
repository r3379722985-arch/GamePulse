#define _CRT_SECURE_NO_WARNINGS
#include "../src/core.h"
#include <assert.h>
#include <stdio.h>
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
    assert(gp_state_record_throttled(&st, 300, 0x20, GP_MEM_PRIO_NORMAL, true, true, "msedge.exe"));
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
    assert(gp_state_record_throttled(&st, 1001, 0x20, GP_MEM_PRIO_NORMAL, true, true, "chrome.exe"));
    assert(gp_state_record_throttled(&st, 1002, 0x20, GP_MEM_PRIO_BELOW_NORMAL, false, false, "Discord.exe"));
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
    assert(strstr(buf, "pid=4242,32,5,1,1,chrome.exe") != NULL);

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
    printf("[PASS] All GamePulse v%s core & telemetry unit tests passed.\n", GP_VERSION);
    return 0;
}
