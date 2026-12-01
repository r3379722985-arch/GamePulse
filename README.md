# GamePulse

零依赖、纯 C11 编写的 **事件驱动 Windows 游戏性能调度器 + DXGI 帧时间 / NVML 显卡限频诊断器**（单文件极简无依赖，管理员 ETW 模式下空闲 0% CPU、0 唤醒；非管理员自动降级为轻量轮询）。

## 核心能力（v0.5.7）

1. **ETW DXGI 零注入帧时间引擎 + 卡顿根因归因**：仅在游戏运行期间按需开启 `Microsoft-Windows-DXGI` ETW 会话（日常空闲 0 事件），O(1) 直方图统计 **Avg FPS / 1% Low / 0.1% Low / P99**，捕获卡顿尖峰时自动对齐 NVML 限频掩码、可用内存与后台 CPU 抢占。
2. **CPU 异构拓扑识别 + CPU Sets 后台精准钉核**：动态调用 `GetSystemCpuSetInformation` 自动识别 Intel 大小核（`EfficiencyClass`）或 AMD 双 CCD（`LastLevelCacheIndex`），游戏期间用 `SetProcessDefaultCpuSets` 将后台锁在 E-Core / 副 CCD，把 P-Core 与大缓存留给游戏；退出无损解除。
3. **隐形“幕后抢核进程”捕获器**：对局与卡顿窗口内差分采样非游戏进程 CPU 时间（`GetProcessTimes`），自动揪出未在 `[throttle]` 名单里却在偷跑的高占用后台并写入战报。
4. **EcoQoS + 后台低内存优先级 + 原生 Win32 设置面板 (`--tray` / `--settings`)**：不杀窗口、不丢文档、不碰游戏进程，双击托盘即开高 DPI 适配设置面板并即时热生效；电源方案与受节流后台 PID 均持久化至崩溃恢复快照 `state.ini`，异常强杀后重启或 `--restore` 均可自动兜底还原。
5. **硬编码安全红线**：始终排除 NVIDIA 驱动、MSI Afterburner / RTSS、Steam、反作弊与 Windows 核心进程；零网络/DNS 干预、零 DLL 注入。

## 快速使用

```cmd
:: 托盘后台常驻（管理员运行可启用 ETW 0% CPU + DXGI 帧时间采样；双击托盘打开设置）
gamepulse.exe --tray

:: 打开原生设置面板 / 只读自检 / 预览 / 显卡快照 / 状态 / 恢复电源
gamepulse.exe --settings
gamepulse.exe --selftest
gamepulse.exe --dry-run
gamepulse.exe --gpu
gamepulse.exe --status
gamepulse.exe --restore
```

## 已知设计约定与退出码

* **多游戏并行**：同时运行多个 `[games]` 列表中的游戏时，逐进程帧间隔独立计算，汇总直方图与会话战报共用同一份会话统计。
* **`--restore` 退出码**：`0` 表示系统本就干净或全部快照已成功恢复；`1` 表示存在未能恢复的电源/进程项（快照保留）或检测并清理了损坏的 `state.ini`。

## License

[MIT](LICENSE)
