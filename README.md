# GamePulse

零依赖、纯 C11 编写的 **事件驱动 Windows 游戏性能调度器 + DXGI 帧时间 / NVML 显卡限频诊断器**（单文件极简无依赖，管理员 ETW 模式下空闲 0% CPU、0 唤醒；非管理员自动降级为轻量轮询）。

## 核心能力（v0.8.0）

1. **四维无损后台抑制 + Alt-Tab 焦点感知 + 高精度时钟（0.5ms）**：游戏启动瞬间将浏览器、网盘、索引器等后台移入 EcoQoS、低内存优先级、低磁盘 I/O 优先级（动态调用 `NtSetInformationProcess(ProcessIoPriority)` 消除读盘卡顿）与 E-Core / 副 CCD；不杀窗口、不丢文档、不碰游戏进程，退出无损还原。
2. **离线 HTML + SVG 可视化战报 & `--compare` A/B 对比**：对局结束后自动生成单文件、零 JS 依赖的暗色 HTML 仪表盘（含 **Frametime 分布直方图 SVG** + **FPS / GPU 频率 / 温度 / 卡顿尖峰时间轴 SVG** + 抢核后台建议清单），配合 `--compare` 一键横向对比两次对局的 1% Low / P99 / 频率 / PowerCap 差异（调校小飞机降压曲线神器）。
3. **笔记本电池保护 & 可选 MSI Afterburner 档位联动**：内置 `only_boost_power_on_ac = true` 电源检测，用电池时自动跳过高性能电源切换同时保留省电的后台节流；支持在配置中按需开启 `afterburner_game_profile` / `afterburner_idle_profile`（`1..5`），通过官方命令行无侵入切换小飞机档位并在崩溃恢复时同步回滚。
4. **免 UAC 管理员开机托盘自启 + 崩溃恢复快照**：`--install-autostart` 通过 Task Scheduler XML 注册开机托盘自启（禁用电池阻断与 72 小时超时强杀；安装需管理员权限或允许创建任务的策略，执行一次后每次开机登录即可免 UAC 自动启用 ETW 0% CPU + DXGI）；电源方案、受节流后台 PID 与小飞机回滚档位全部持久化到原子快照 `state.ini`。
5. **硬编码安全红线**：始终排除 NVIDIA 驱动、MSI Afterburner / RTSS、Steam、反作弊与 Windows 核心进程；零网络/DNS 干预、零 DLL 注入；支持 `[profile:game.exe]` 分游戏独立配置档与缺页/限频/抢核多维卡顿归因。

## 快速使用

```cmd
:: 托盘后台常驻（管理员运行可启用 ETW 0% CPU + DXGI 帧时间采样；双击托盘打开设置）
gamepulse.exe --tray

:: 注册/卸载免 UAC 开机托盘自启（管理员运行一次即可）
gamepulse.exe --install-autostart
gamepulse.exe --uninstall-autostart

:: A/B 对比最近两次对局报告（或指定两个 JSON 文件）
gamepulse.exe --compare
gamepulse.exe --compare before.json after.json

:: 其他常用命令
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
