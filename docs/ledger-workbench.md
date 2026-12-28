# Ledger Workbench · 日期筛选与跨窗编辑预览

这是 [R1](superpowers/plans/2026-12-18-makepad-devtools-alignment.md) 的独立组合示例，和原有的 `examples/workbench` 是两个程序。它复用 [Dock](dock.md) 的窗口管理、[文件账本](data-grid.md) 的分页和会话编辑、[日期选择器](dates.md) 的中文区间模式。

## 运行

在仓库根目录执行。首次选用不存在的账本路径；重新打开时去掉 `--create-ledger`。

```powershell
./scripts/dev/build.ps1 --release -j 2 -p examples/ledger_workbench -p tests/ledger_workbench
mcpp run --release -p examples/ledger_workbench lab_ledger_workbench -- --create-ledger sample.ledger --layout sample.layout
mcpp run --release -p examples/ledger_workbench lab_ledger_workbench -- sample.ledger --layout sample.layout
```

- 账本创建是排他的，不会替换已有文件。也能直接读取 `lab_grid_ledger` 创建的文件。**修改只在本次会话生效**；Ctrl+S 保存的是布局，不会改写账本。
- 示例采用固定的日期规则，不修改账本格式：ID 1 至 8 的入账日是 2024-01-01，此后每天 8 条。今天固定为 2024-02-28。表格标题显示已提交范围、结果行数和当前业务键对应的日期。
- 首次点击 2 月 28 日只暂存起点，悬停 29 日预览，第二次点击 29 日后才从 4096 条缩到 16 条，ID 465 至 480。也可输入两个日期后按 Enter。日期无效时保留原文和上一次结果；月历有焦点时按 Delete 清空过滤。日期面板至少需要 324 × 404 个逻辑像素，过小时可双击标签放大。
- 点击第 3 行 Account，按 Ctrl+F 浮出。点 Record ID 降序排列，当前记录仍为 467，显示在第 14 行。按 F2 编辑，Enter 提交或 Esc 取消。Ctrl+M 合并回主窗，Ctrl+0 恢复双栏。Ctrl+Z / Ctrl+Y 作用于当前输入框或账本的会话历史。
- 不用鼠标排序时，将活动格移到 Record ID 列，按 S 切换升降序。W / H 调整列宽、行高，M 右移一列，按住 Shift 反向。Ctrl+Enter 仍放大或还原 Dock 分组，Ctrl+M 仍回停；这两个组合键不改变表格排序或列顺序。在起止日期框内按 Ctrl+Enter 也只切换分组大小，不提交日期。字段保持可见时可接着输入原草稿。
- 可以拖标签到另一栏的边缘重新分栏。Ctrl+Shift+1 / Ctrl+1 存取会话内布局，传入 `--layout` 后 Ctrl+S / Ctrl+O 存取文件。还原布局不回滚本会话的筛选、排序、选区和已提交修改。重新启动只恢复窗格。不能用其他示例的布局覆盖本工作台，反过来也一样。
- 跨窗拖放能力见 [Dock 矩阵](dock.md#dock-验收矩阵)。Wayland 由合成器安排窗口，使用 Ctrl+M 回停，不声称能检测跨窗落点。

## 设计与回归

[剪贴板与编辑会话](data-grid.md#剪贴板回调与编辑会话)由各控件核对。跨窗移交仍需宿主先取消原窗口的编辑；剪贴板回调已返回不代表原单格、列顺序或日期字段仍有效。

仅[组合宿主](../examples/ledger_workbench/mcpp.toml)依赖三个组件。Dock 示例通过[内容接口](../examples/dock/content.hpp)挂载面板，不认识日期和表格类型。每个窗格使用窗口本地坐标和焦点树，数据模型和编辑历史在 [Panels](../examples/ledger_workbench/panels.cpp) 中只有一份。

- [日期投影](../examples/ledger_workbench/period.cpp)把已提交区间转成闭合的行键范围，包含在每个查询快照里，不扫描文件。筛选只在投影改变时递增版本并取消旧页；仍可见的活动键重新定位，否则清除选区，不将编辑转给同位置的新行。降序、闰日、尾日不足八条和空集见[投影测试](../tests/ledger_workbench/period_test.cpp)。
- [过滤测试](../tests/ledger_workbench/filter_test.cpp)保留一张未返回的真实页，核对旧取消令牌和票据。读页和异步提交由主窗任务组管理，完成后重绘现存宿主。表格从浮窗启动、提交后立即合并、过滤掉原行再撤销、重读布局及拒绝异种文件见[迁移测试](../tests/ledger_workbench/transfer_test.cpp)。
- 切换宿主或更换查询时，先在原窗口释放捕获并取消未提交的单元格编辑。单纯缩放导致列投影重新取页时，仍可见的同一格保留草稿。详见[焦点、组合输入与辅助功能调用](../tests/ledger_workbench/routing_test.cpp)。
- 账本和 Studio 共用[窗口级预编辑处理](../examples/dock/panel_ime.cpp)。在单元格和日期框之间切换时，原窗口可能先收到旧输入法的周边文字删除，再收到一次提交、取消或带组合标志的文本。两步都不能改写新字段。普通输入不受影响，新预编辑开始后恢复正常提交。事件不含原编辑器编号，不能区分多个重叠的旧会话。见[双向切换用例](../tests/ledger_workbench/ime_routing_test.cpp)。
- Linux 下 `KeyboardKey.key_code` 从 evdev 编号改为按当前 XKB 布局映射的逻辑键，使用扫描位置的调用者请读 `scan_code`（X11 原键码、Wayland evdev）。文本仍按实际修饰键生成，不从逻辑键反推。macOS 对 AppKit 非空功能字符、反向 Tab 和 Shift 数字键补了映射，仍需在 Mac 上编译验证。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/ledger_workbench -p tests/dock -p tests/data_grid -p tests/dates
./scripts/dev/test.ps1 --profile release -p tests/architecture
$env:CGPUI_RENDERER = "dx12"   # 也可换为 vulkan
mcpp run --release -p tests/ledger_workbench lab_workbench_probe -- $env:CGPUI_RENDERER --system win32
```

Linux 用 `bash scripts/dev/test.sh -p tests/ledger_workbench`。在相应的桌面会话用 `CGPUI_LINUX_BACKEND=x11 CGPUI_RENDERER=vulkan mcpp run -p tests/ledger_workbench lab_workbench_probe -- vulkan --system x11`，Wayland 替换两处 `x11`。macOS 目标参数为 `metal --system cocoa`。

## 2026-12-28 · 表格键盘命令与 Dock 分派

[路由测试](../tests/ledger_workbench/routing_test.cpp)在主窗通过两个日期的辅助功能调用筛出 16 条记录，在浮窗选中 Record ID 467。主窗的 S 和 M 不改变浮窗表格；在浮窗按 S 后，该记录从第 3 行移到第 14 行。M 和 Shift+M 使它移到第二列再回到第一列。Ctrl+Enter 放大分组，Ctrl+M 回停，筛选、排序和活动业务键不变。

Windows x64 隔离 Release 第 876 版通过 43 项：Dock 12、DataGrid 14、日期 7、工作台 4、视口 1、结构 5。使用 TestApp、临时账本和模拟窗口，不是原生跨屏或真实读屏验收。

## 本机记录 · 2026-12-21

Windows x64 Release（MSVC 19.44）通过组合 4、Dock 6、DataGrid 11、日期 6 个测试程序，以及 274 个架构守卫。另对命令行创建、重复创建拒绝、重新打开及同路径拒绝做了实测。WSL2 Arch 隔离副本通过组合 4 个测试程序。

[探针](../tests/ledger_workbench/native.cpp)创建独占临时文件，使用原生主窗和浮窗。主窗走程序输入，子窗直接向对应视图及其上下文派发事件。排序和编辑后，检查 ID 467、窗口回收、恢复双栏后的可访问性节点文本。四条路径首批物化 85 格，读取 160 个文件格，暂存起点未新增读取，提交区间读取 80 格，编辑提交新增文件读取和可见块请求均为零。

| 环境 / 后端 | 进入 run 到首批数据帧 | 第二次点击到过滤数据帧 | 回停 / 布局恢复 |
|---|---:|---:|---|
| Win32 Release，Intel Graphics 150%，DX12 | 196.51 ms | 15.47 ms | 通过 |
| Win32 Release，同设备 Vulkan | 271.57 ms | 6.80 ms | 通过 |
| WSL2 Arch，Xvfb X11，llvmpipe Vulkan | 99.35 ms | 11.27 ms | 通过 |
| WSL2 Arch，WSLg Wayland，llvmpipe Vulkan | 111.20 ms | 33.52 ms | 通过 |

每项一次观察，含观测开销，不含建文件。Windows 同期有其他构建，Linux 是 GCC 16 的 dev-lines 配置、100% 软件 Vulkan。不能跨平台排名，也不代表 P95、硬件输入延迟或 T3/T4 验收。Linux 的 XKB 布局、Wayland 测试合成器键盘与布局重载、Xvfb X11 输入另有 4 个程序通过。macOS / Metal、实体输入法、读屏、触控和异 DPI 双屏拖放、拔屏仍待验。

同批 Windows Release 的 EXE：空窗 1,796,608 B，日期 1,925,632 B，账本 2,024,960 B，Dock 2,059,776 B，组合工作台 **2,311,680 B**，较空窗多 **503 KiB**。核对 mcpp 的链接输入，空窗没有引入三个组件，单项示例不带另两项；组合宿主包含 Dock、DataGrid、Dates 各 10、14、12 个组件对象。以上是最终程序实测，不是静态库或安装包增量。日志在 `build/devtools/r1/`。
