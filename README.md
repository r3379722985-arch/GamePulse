# GamePulse

零依赖、纯 C11 编写的 **Windows 原生桌面游戏性能调度器 + DXGI 帧时间 / NVML 显卡限频诊断器**（单文件可执行程序，内嵌 ComCtl32 v6 清单、GDI+ 抗锯齿圆角与 3 态动态托盘图标；双击即开现代深浅双色桌面界面，缩入托盘零界面占用；管理员 ETW 模式下空闲 0% CPU、0 唤醒，标准用户自动降级为轻量轮询）。

## 核心能力（v1.1.6）

1. **现代原生桌面 UI（GDI+ 抗锯齿 + 深浅双色主题 + 3 态托盘图标）**：左侧导航 + 圆角卡片布局，支持 `跟随系统 / 浅色 / 深色` 实时切换并同步适配 Windows 标题栏与滚动条；设置页采用现代药丸滑动开关；托盘图标随 `待机 / 加速中 / 已暂停` 动态切换。
2. **概览仪表盘（60s 实时迷你曲线）**：实时监测显卡温度/频率/功耗/限频状态（自动兼容无功耗传感器的入门独显）与系统内存占用，内嵌 60 秒抗锯齿走势折线（仅在主窗口展开且停留在概览页时绘制，最小化或缩入托盘立即停绘）。
3. **进程规则（真实程序图标 + 一键扫描 Steam + 分游戏独立配置）**：自动提取运行中 `.exe` 的真实图标并显示彩色状态标签（`游戏中` / `压制中` / `白名单`），支持实时搜索、双击添加、连续 `Delete` 移除、一键扫描本地 Steam 已装游戏（自动跳过 Wallpaper Engine / SteamVR / Lossless Scaling 等工具软件），以及直接在界面内配置 `[profile:game.exe]` 分游戏独立参数。
4. **内置对局战报 & 图形化 A/B 对比**：软件内直接浏览历史对局的均帧、1% Low、P99、显卡频率与诊断结论，双击打开离线 HTML+SVG 图表，任选两局一键生成红绿对比视图。
5. **实时运行日志 + 四维无损后台抑制 + 硬编码安全红线**：内存环形缓冲实时记录每一步调度动作（零磁盘写入，一键复制）；绝不强杀后台、绝不注入游戏、单调降级绝不反向提权；始终排除 NVIDIA 驱动、MSI Afterburner / RTSS、Steam、反作弊与 Windows 核心进程；支持焦点感知过滤的原子崩溃恢复快照。

## 快速使用

* **日常桌面模式（推荐）**：直接双击 `gamepulse.exe` 打开主界面（右键「以管理员身份运行」解锁 ETW 0% CPU、磁盘 I/O 优先级与 DXGI 1% Low 帧时间战报）。
* **双轨开机自启说明**：
  * **管理员权限开启**：通过 Windows 计划任务注册 `GamePulse_AutoStart`（`HighestAvailable`），开机免 UAC 自动静默启动到托盘并启用 ETW + DXGI。
  * **标准用户权限开启**：在无管理员权限或策略限制时自动回退至 `HKCU\...\Run` 登录自启（静默托盘 + 轻量轮询模式）。
* **命令行常用指令**：

```cmd
gamepulse.exe --tray                  :: 后台托盘静默启动
gamepulse.exe --console               :: 前台命令行日志模式
gamepulse.exe --settings              :: 独立打开设置窗口
gamepulse.exe --install-autostart     :: 注册开机托盘自启（管理员走计划任务，标准用户回退 HKCU Run）
gamepulse.exe --uninstall-autostart   :: 卸载开机自启
gamepulse.exe --compare               :: 命令行 A/B 对比最近两局战报
gamepulse.exe --selftest              :: 只读安全红线与 API 自检
gamepulse.exe --dry-run               :: 预览扫描结果，不做任何修改
gamepulse.exe --gpu                   :: 打印 NVIDIA NVML 只读快照
gamepulse.exe --status                :: 查看完整运行状态
gamepulse.exe --restore               :: 从崩溃快照恢复系统状态
```

## 本地构建

直接运行 `build.bat` 即可自动检测并编译（优先 MSVC `/W4 /WX`，其次 MinGW-w64 GCC `-Wall -Wextra -Werror`）。

> 注：使用部分新版 MinGW-w64 / winlibs GCC 链接时，终端可能出现一条上游默认清单合并告警（`ld.exe: .rsrc merge failure: multiple non-default manifests`）；该提示不影响退出码（0），最终产物仅保留 GamePulse 自身的 ComCtl32 v6 清单。

## License

[MIT](LICENSE)
