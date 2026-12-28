2026-12-18：复核上轮对照、AGENTS.md 和首批源码。历史 GPUI-core 计划独立保留。
已核对窗口绘帧、主题、静态树、截图历史、各后端构建及测试注册。下一步整理方案与链接校验。
已完成[对齐方案](../../docs/superpowers/plans/2026-12-18-makepad-devtools-alignment.md)。检查 28 个本地目标存在、6 个外部引用固定提交、JSON 可解析、表格列数、围栏与空白；不包含构建、GPU 或运行时验证。
追加任务：仍以 Makepad main 15cf31c3 为比较点。纳入九类组件、运行时优化、发布程序体积控制，维持文档工作范围。
完成九类组件 C0–C9、P0–P6 性能与 B0–B4 体积两份专项设计，在原主计划添加 R0–R5 依赖与交付条件。上游体积策略证据另存 makepad-size.md。
三份计划检查通过：64 处本地路径（含锚点）、55 处 Makepad 文件引用与 1 处固定提交根目录、52 个源码行区间、C0–C9/P0–P6/B0–B4/R0–R5 编号与九项 A/B/验收覆盖，另检查 JSON、表格和代码围栏。只更新文档，未执行性能或二进制体积实验。
应用户要求开始 R0 实现。先构建既有消费者；保留当前并行的 Grid、移动端及清单改动。探针和全局分配计数必须限于独立测量目标。
完成 Component Lab 空窗、文字按钮、进度条和独立探针、size_report 及 PE 计量；修正 Vulkan 上传统计。Windows Release：2 项场景、13 项定向渲染、267 项架构、10 项 Python 测试通过。
最终联合报告 build/size/20261218T113754.483154Z/report.json：同一构建五个消费者各按 DX12、Vulkan 请求启动，探针均为 Intel(R) Graphics，分别首帧 + 120 预热 + 1,200 稳态。独立核对 ZIP 内主程序、哈希、PE 字节、原始记录及稳态上传合计。另复测不打开窗口的体积模式。范围和未完成项见 [R0 基线](../../docs/component-lab-baseline.md)。
R1 / M1：已实现 [帧观测与 TestApp 定位](../../docs/frame-observation.md)。Windows Release 268 架构 + 2 观测 + 3 驱动 + 2 Lab + 8 工作台 + 6 TestApp + 5 附加窗口 + 1 帧重试 + 3 重入，共 298 项通过。另跑原生探针，DX12 与 Vulkan 各呈现 25% / 75% 两帧并通过旧句柄验证。关闭观测复测 build/size/20261218T172049.222378Z/report.json。

R1 / M2a：[原生截图与独立检查窗](../../docs/frame-inspector.md)。Windows Release 268 架构、166 UI、3 驱动、3 DevTools、2 Lab、1 renderer 捕获历史，共 443 项及 10 项 Python 通过。DX12 与 Vulkan 均通过双窗红蓝隔离、TestContext 右方向键 25% → 75% 像素断言和检查窗烟测。1,000 节点交错测量见 build/devtools/m2a/interleaved.txt。最终两后端消费者复测 build/size/20261218T175606.185012Z/report.json，验证五个 ZIP、EXE 与哈希。前一次构建时并行新增的 element_grid_image.cpp 未进入该次编译数据库，重新构建已通过，未修改 Grid 代码。

R1 / M2b：[文件热更新与参数预览](../../docs/live-reload.md)。Windows Release 268 架构、196 UI、3 驱动、7 DevTools、2 Lab，共 476 项通过。静态窗口结构测试初次失败：tests/ui/mcpp.toml 超过 220 行，仅合并同类注册的排版到 208 行，tomllib 验证配置和值顺序相同；未放宽限制。另跑 10 项原体积测试、6 项比较测试，均通过。

DX12 与 Vulkan 各自通过检查窗、原生截图、H1 实际文件及双窗像素检查。一次 DX12 计时在退出请求后重复记录第 50 个版本，已在退出前取消重复计时器并增加样本数检查。最终 build/devtools/m2b/lab_live_probe-*-measure.txt 两份日志均为 50 个严格递增版本，独立复算 P95 分别为 182.191、176.516 ms。测试注入方向键而非系统级按键；Shader 编译和其他系统未验收。

B4 首批：[size_compare.py](../../scripts/ci/size_compare.py) 只读比较 M2a 与 build/size/20261219T013604.669351Z/report.json。复核两次五个 ZIP、EXE 与哈希。关闭观测的两后端分配 P50 和稳态上传合计不变。build/devtools/m2b/size-compare.json 仅 hello_window 超初始阈值（退出码 1），增量 108,032 B 中 .text 占 94,720 B，直接 DLL 导入无变化；未做库成员归因或批准基线。

长期范围确认：主计划新增正式交付、独立实验和技术预研分类。M5 分别验收 S2–S6、H4/H6、I5、T4/T5；H5、I4、H7 不阻塞正式路径。C9 与外部渲染结果交接分开，性能与体积专项补充物理测量和依赖隔离。仍以 M2c 为下一步。仅更新计划；已检查三份计划及两份跟踪文档的链接、锚点、阶段覆盖、表格、代码围栏和 JSON，不计入运行时或真机验收。

R1 / M2c：[S1 自定义矩形 Shader](../../docs/custom-effects.md)。Windows x64 Release，同一 13,868 B 包在 Intel(R) Graphics 硬件 DX12、Vulkan 两个后端均通过 25% → 75%、四条效果提交、透明度、裁剪、平移、90° 旋转与遮挡。`lab_effect`、检查窗、双窗 H1 参数、拒绝与恢复均通过；损坏包在启动时被拒绝。证据为 build/devtools/m2c/native-final.log 和 live-final.log；TestContext 注入，仅 T2。下一步 M3 为 H2 源码重载与 I2。

回归：5 项打包器测试（启用真实工具）、17 项 renderer-neutral、1 项 UI 效果提交、4 项 Vulkan 帧测试、2 Lab、3 ui-testing、7 DevTools 通过；原生阴影和背景模糊像素在两后端均通过。补测发现相邻效果提交计划合并、Vulkan 诊断批次边界与计数问题，先复现失败，再共用中立批次规则，按真实顺序直接累计批次，避免生成无关提交计划。并行 Grid 编辑一度阻断编译和结构检查，未修改 Grid；复测时重编相关结构目标，按清单运行 269 个 Release 架构程序全部通过。未全量重建所有架构程序或重跑整个 UI 套件。

体积：build/size/20261219T024314.193513Z/report.json 对照 M2b，五个消费者 EXE 增量 10–14 KiB，构建配置一致、导入 DLL 无变化，复核 EXE、ZIP 和包哈希，build/devtools/m2c/size-compare.json 退出码 0。关闭效果的 Progress 各预热 120 帧采 1,200 帧，普通分配 P50 为 DX12 615 次 / 203,119 B、Vulkan 550 次 / 246,177 B。未做独立链接归因，不改批准基线。

`compile_shaders.py --dxil --check` 通过；完整 `--check` 退出 1，仅内置 Metal 生成物 8 份不一致。仓库注释为 macOS Slang 2026.1，本机 2026.1-52-gc8ddf20bb；6 份仅版本行不同，圆角和阴影片段另有正文差异。未改动内置生成物。Metal、Linux、DPI=1 原生像素、真实设备丢失和物理端到端均待验。

M3 Windows 首批：[Slang 源码更新与绘制检查](../../docs/live-effects.md)。新增独立监督脚本、受限本地 include 快照、效果包与 H1 配置共同交接、DX12 / Vulkan 预建和逐窗代际核对。Progress 显式标记绘制命令，帧样本限额默认关闭，检查窗按 F6 查看命令和来源。

首次 DX12 探针在语法错误阶段失败：本机 Slang 以 `file(line):` 和下一行指针标记报告列，原解析器只接受显式列。已用单测复现，补充行号与指针列解析。两后端复测都在 color.slang 1:36 拒绝 r4，保留 r3 红色画面、焦点和间距，修复后 r5 恢复绿色。独立编译进程在输出错误后返回 3221225477；没有改写编译器或覆盖原始错误。非计时步骤核对硬件窗口实际像素、附加窗口关闭隔离和差异报告；仅记 T2。

计时报告 build/devtools/runs/20261219T030339.759014Z-dx12 与 20261219T030440.581228Z-vulkan：复核各 50 份样本的 revision r6–r55、两个成功帧号及百分位，P50 / P95 分别为 968 / 1,453 ms、1,141 / 1,204 ms。独立解码 6 张 PNG，验证 8×8 红色预期、蓝色实际及洋红差异。未测物理输入或屏幕出光。

测试通过：Windows Release 9 项 DevTools、2 Lab、3 驱动、5 项 UI 定向、17 项 renderer-neutral；重编 5 个结构目标后按清单运行 270 个架构程序通过。Python 打包器 5 项及监督脚本 4 项通过。未重跑全量 UI、跨平台后端和真实设备丢失测试。

复测入口 `./scripts/dev/preview_effect.ps1 -Probe` 两后端通过。另跑检查窗 smoke、离线效果和 H1 双窗像素探针，均通过。build/size/20261219T030925.896725Z/report.json 相对 M2c 五个 EXE 增加 1–4 KiB，直接 DLL 导入、普通 Progress 分配中位数和稳态字形及图像上传合计未变；build/devtools/m3/size-compare.json 退出码 0。工作区并行改动未隔离，不作库成员归因。

## 2026-12-20 · R1 C1 Dock 预览

[运行和验收](../../docs/dock.md)。按可选包落地树模型、候选布局事务、键盘与鼠标、Windows 跨窗换算、两槽和文件恢复。宿主持有文档模型，工作区布局只引用 ID；共享 TabStrip 增加按安装后 ID 聚焦的入口，普通消费者未引入 Dock 依赖。

Windows Release：Dock 4、独立头 4、workbench 8、架构 271 个程序通过。第一次架构运行命中并行 Grid 行数检查；两次链接时 Flex 新源文件晚于构建清单创建。重新生成构建图后通过，未改写 Grid/Flex 或放松守卫。新增异常回滚分支后模型程序曾无断言输出返回 1，保留全部条件、显式返回成功码后复测通过。

DX12/Vulkan 各两轮 100 次：真实窗口、程序事件、语义和选点读回，恢复至 1 条窗口记录和 0 个订阅，文档撤销有效。日志在 build/devtools/dock/{dx12,vulkan}[-recheck].log。首轮 DX12 浮窗首帧 P95 237 ms，二轮 6.35 ms，编译负载未隔离。与同次空窗 EXE 比增 246,784 B。未做物理设备、拔屏或其他 OS 验收，C1 B 待续。

## 2026-12-20 · 调整 R1 执行顺序

先补 C1 Dock 的跨平台适配、运行中显示器变更恢复和自动化，再进入 V1 / C2。T3 原生平台和 T4 真双屏分别在条件具备时执行，不等 R5。缺设备只挂起对应验收，不阻塞后续组件，也不关闭 C1 B。已同步主计划、组件计划、任务清单和 [Dock 验收矩阵](../../docs/dock.md#dock-验收矩阵)；本次仅调整计划，未新增实测结果。

## 2026-12-20 · R1 C1 平台适配与恢复

拆出桌面坐标和工作区策略、Win32 / X11 / Cocoa 适配及 Wayland 受限路径。浮窗使用独立窗口类型，启动恢复延至主窗就绪。定时抽样与放手、重载复查覆盖不同 DPI、断屏、重复通知、捕获取消和已打开窗口复用。主窗 Ctrl+Shift+Home 收回所有面板。Linux 示例单独声明 xcb-randr，CI 补齐对应开发包。

WSLg 探针原来连续请求同步重绘，导致未能退出回调以回收已关闭窗口；改为定时复查，不跳过计数断言。随后复现 Wayland 在主窗唤醒中移除浮窗后继续分派的崩溃。给 Wayland 和 X11 各加三窗回归，分别先以 12 和 11 失败。两端改为遍历快照并检查实时注册表后均通过。另复现重载早于定时器时仍用已断开的工作区，改为发布布局前复查，T1 已通过。

Windows Release：Dock 6、独立头 5、workbench 8、架构 271 个程序通过。首次全架构 270/271，tests/ui/mcpp.toml 为 224 行超出 220 行上限；仅合并换行至 219 行，Python tomllib 对比整份配置相等，未改测试条件。DX12、Vulkan 均为 Intel Graphics、150%、软件标记 0。WSL2 Arch GCC 16.2.1：Dock 6、两项唤醒回归通过；Xvfb / X11 和 WSLg / Wayland 用 llvmpipe 软件 Vulkan。四条路径分别完成一轮 100 次往返和离屏布局启动检查，均回到 1 窗口记录、0 订阅，文档撤销通过。Win32、X11 复用浮窗并核实位置和尺寸往返；Wayland 仅验证命令回停、复用及不指定位置。日志在 build/devtools/dock/desktop-*.log 和 build/devtools/dock/linux/。

上述为 T1 / T2，不是系统输入、实物双屏或拔屏证据。当前 Windows 只枚举到一块屏，未在 macOS 编译及运行。按[矩阵](../../docs/dock.md#dock-验收矩阵)保留待测，不关闭 C1 B。下一步 V1 可见区和稳定锚点，本轮未开始 DataGrid。

## 2026-12-20 · R1 V1 / C2 A 可交互预览

[说明与测量](../../docs/data-grid.md)。独立 viewport 包提供定高算术、稀疏 Fenwick 偏移及锚点；data-grid 包按可见稳定键读块。lab_data_grid 生成百万行千列，可冻结首行首列、拖动改尺寸和列顺序、排序、过滤、矩形选择及键盘跳转。不改 CSS Grid 或基础包依赖。数据源仍为同步接口。

Windows Release 和 WSL2 Arch：轴测试 1、表格测试 4 个程序均通过。Windows 另过 3 个独立头和 272 个架构程序。新增复用用例在整块重读时先失败；加入可选重叠复用后通过，另与整块对照 240 轮。Win32 Intel DX12 / Vulkan、Xvfb 和 WSLg 软件 Vulkan 分别以整块、复用跑 100 步程序事件，首屏及峰值均为 171 格、节点峰值 182，取格 17,784 → 3,384，块数仍为 104。滚动渲染器 P95 未改善，不按此改变库默认行为。Windows 示例相对同工作区空窗 EXE 多 79 KiB。

日志在 build/devtools/grid/。下一步 C2 B：真实分页和迟到响应、局部刷新、活动格编辑器及 IME、提交与撤销。保留 macOS、真实触控/读屏和 Dock 实物矩阵。

## 2026-12-21 · R1 C2 B 文件分页与会话编辑预览

[用法与测量](../../docs/data-grid.md)。保留 lab_data_grid，新增独立 lab_grid_ledger。真实只读文件按 32 行/页、最多 16 页、两个后台读取任务运行。行键和列键定位，旧查询或已丢弃页即使返回也不能发布。状态列使用裁剪模板。单个 TextModel 处理预编辑，稀疏修改层原子提交、检查冲突并以批次撤销重做；只读 ID、未加载格、非法粘贴均不得修改。编辑仅限当前会话。

Windows x64 Release：表格测试 11、V1 测试 1、表格独立头 7、架构 272 个程序通过。独立头首轮链接遇到构建中新增的 CSS 子网格源，重新构建后通过；未改该实现。架构首轮 271/272，tests/ui/mcpp.toml 242 行超出上限；只合并换行至 212 行，tomllib 核对前后完整配置相同，367 个常规测试的注册顺序不变，未放宽结构守卫。

Intel Graphics 150% 的 DX12、Vulkan 均运行创建、拒绝覆盖、重开、生成式和文件账本探针。账本核对中文组合事件、单格提交、降序后撤销、首尾与 100 步滚动。首屏 95 格，派发 160 个文件格；全程文件格 1,920，缓存峰值 1,760。单格提交、排序后撤销各自新增的可见取格与文件格均为零。日志在 build/devtools/grid/b/ 和 build/devtools/grid/b-*.log。

补充损坏文件后拒绝编辑、无自动重试、修复后显式重试的场景回归，11 个表格程序复跑通过。宿主并发构建中遇到 LNK1102，等内存回升后单线程重新构建成功，两后端再次运行账本与生成式探针，取格结果一致。未改系统内存设置或终止其他构建。C2 B 的 Linux 编译和 X11 / Wayland 复跑因剩余提交内存不足待验，不沿用 C2 A 成绩。

仍待系统输入法、真实剪贴板、触控读屏、macOS 和 Dock 实物异 DPI 双屏及拔屏。下一步 C4 日期选择器，然后组合工作台。

## 2026-12-21 · C2 B Linux 补测与 C4 日期预览

在 WSL2 Arch 隔离工作副本完成[账本补测](../../docs/data-grid.md)，V1 1 个、表格 11 个程序通过。Xvfb / X11 与 WSLg / Wayland 软件 Vulkan 的账本和生成式复用探针通过，提交及跨排序撤销均零新增取格。

[C4 说明与验收](../../docs/dates.md)。新增 dates 包、lab_dates 与 lab_dates_probe，提供固定今天的单日和日期区间示例，支持中英文草稿、禁用日、快捷范围、悬停与键盘导航。日期按公历值处理，完整 400 年逐日对照；测试进程 C 运行时的时区从 PST8 切至 JST-9，跨年选择不变，未修改系统时区。

首次日期测试 4/5，TestApp 子窗口 Shift+Tab 不移动；动态窗口路由缺少主窗口的焦点遍历。将排序和循环提取到私有共享逻辑，补测跨窗口隔离、禁用与负 tab_index。又复现跨输入框迟到的中文提交、无障碍执行快捷范围后旧草稿覆盖新文本，修正预编辑失效与草稿同步后全部通过。

Windows Release 日期 6、焦点 2、独立头 3、架构 273、表格 11、Dock 6 个程序通过。WSL2 Linux 日期 6、焦点 2 个程序通过。Win32 DX12 / Vulkan 及 WSL2 两条软件 Vulkan 路径均通过首帧和桌面探针。Windows 同次构建的日期示例相对空窗多 126 KiB；空窗链接输入未引入三个组件。日志：build/devtools/dates/。

下一步：R1 组合工作台，使用已提交区间过滤表格，在停靠、浮动和恢复时保持查询、选区和业务键。系统输入、读屏、macOS / Metal 和实体异 DPI 双屏拔屏继续独立待验。

## 2026-12-21 · R1 日期筛选、分页和多窗组合

[账本工作台](../../docs/ledger-workbench.md)使用独立宿主复用 Dock 场景和账本页缓存。日期按每日 8 条投影到行键区间，只比较已提交值。任务组跟随主窗，旧页取消、编辑、撤销按业务键，未提交的组合输入按原窗口隔离。重开只读账本及布局不恢复历史。

首次跨栏回归复现：拖动前后组数和焦点组 ID 不变，但标签元素顺序改变，Ctrl+F 误浮出相邻面板。改按焦点栏位置变化重新分派。取消测试改查旧令牌和票据，避免把当次事件已派发的新查询误判为旧页。缩窗导致日期节点减少和可见列重新取页时，保留表格焦点与仍可见格子的编辑器。WSL 隔离副本同步时曾因保留旧时间戳混用新头和旧对象，刷新相关文件并确认重新编译后复测。Wayland 同步呈现的第一帧可能落在父窗事件内部，探针改在事件后按需重取一次子窗帧。

Windows Release 四个套件共 27 个程序和架构 274 个程序通过。WSL2 Arch 的组合测试 4 个、Linux 逻辑键 / Wayland 合成器 / X11 键盘输入测试 4 个通过。Win32 DX12、Vulkan 与 WSL2 X11、Wayland 软件 Vulkan 均通过示例和多窗探针。4096 条筛到 16 条，保留 ID 467；起点与编辑提交都未增加读页量。空窗不链接三组件，组合 EXE 多 503 KiB。日志：build/devtools/r1/。

下一步 R2 / C3 A 图表。macOS 功能键补了实现与测试但未编译，Metal、实体系统输入法和读屏、异 DPI 双屏与拔屏仍待原生验证。

## 2026-12-21 · R2 / C3、C5、P2 与 B2 首批

[图表](../../docs/charts.md)和[双视图编辑器](../../docs/markdown.md)独立注册。1024 物理像素下示例 100 万原始点，消费 28,635 个点或摘要，留下 3,474 个顶点。曲线走 CPU 批绘和现有上传通路，不把它当 GPU 网格引擎。Markdown 10,000 块、10,005 行，首屏 19 行。插入中文后撤销，原始字节、尾块 ID 和光标恢复。30 轮采样最多重解析 1 块、重投影 1 行。

TestApp 分派事件时已同步绘制；额外 draw_frame 曾把单次增量投影误测为 0。记录分派前后分别 1 / 0（滚动为 3 / 0），测试改在分派返回时读取。任务框替换的一字节旧值和一字节新值都计入历史，修正测试预期为 2 B。Windows Release 与 WSL2 Arch dev-lines 各 18/18，Windows 架构 276/276、独立头 8/8。DX12 和 Vulkan 使用 Intel Graphics 150%，WSL2 X11、Wayland 使用 llvmpipe。程序事件不是 T4 / T5。

[体积预检](../../docs/size-experiments.md)使用隔离工作区，生成工具 6/6。Release 和 MAP 基线大小相同；O1 缩小两种模型 EXE，LTO 一小一大，未改根 profile。普通桌面消费者空窗未链接任一新组件。日志在 build/devtools/{charts,markdown}/ 和 build/b2-models-first/evidence/。原生 Mac、实物双屏拖放和拔屏仍缺证据，不关闭。下一步推进 Q1 / P3 与 C6、C7；完整桌面对照及前序未验项保留。

## 2026-12-21 · R3 离线阅读与地图

[Q1 / P3](../../docs/resources.md) 接入 [C6](../../docs/pdf.md) 和 [C7](../../docs/maps.md)。PDFium 先打开文档再渲染可见页，300 页样本首屏只调度两页；验证首末像素、旋转、缩放和切到两页文件。地图验证跨反经线拾取、拖动、锚点、父子级占位、署名及错误重试。可见齐全之后未出现整帧无瓦片绘制命令；不能由此推出逐像素全覆盖。两者闲帧新增上传为 0。

修正适页浮点舍入导致 200 × 400 变成 199 × 399；拒绝超额旧缓存同时计入就绪和失败；按向量容量而非长度记常驻字节；阻塞邻页仍在计划时允许当前页抢占。切源和关停都有确认停止的路径，专测根控件活得比运行时长、线程等待取消后才能返回。测试等待阻塞瓦片时必须在 UI 线程派发旧任务的完成通知，否则会占住两个工位。Windows 的 reader、map、pool 三个测试各追加 10 次均通过。

Windows 11 Intel Graphics 150% DX12、Vulkan 示例与两套探针通过。WSL2 Arch GCC 16 dev-lines，X11 Xvfb 和 WSLg Wayland 均使用 Vulkan llvmpipe，程序事件和局部回读通过。测试包括真实 PDFium，未分发二进制。清点 Windows / Linux 外部库与样本共 9,084,802 / 9,520,330 B。[B3](../../docs/resource-manifest.md) 清单自测 12/12，两端通过；B2 工作区 6/6。R3 日志、链接输入和盘点位于 build/devtools/r3/。长时负载、系统压力与正式提供器许可仍需验收。

## 2026-12-21 · R4 / C8 本地解码起步

[media.sync 样本与 Windows MF](../../docs/media.md)：新建 6 秒 WAV 与带声 AVI。Python 独立检查 150 对交错块、索引和同步标记，Windows 与 WSL 各 2/2。Windows 真实解码并逐帧、逐样本核对。WAV 完整；AVI 音频首块从 2 ms 开始，缺 96 个采样帧。时间基和交错顺序对照未消除缺口。改成提前最多 40 ms 定位，3 秒处读回后半段全部 144,000 帧；零点无法前滚，真实缺口保留，未以静音冒充原始数据。尚未输出声音或构建视频播放控件。

最终 Windows Release 六个套件 33/33，结构 278/278、独立头 13/13；WSL 五个套件 31/31 另加波形 1/1。清单新增注册一度超过工作区与 CI 文件行数上限，合并同类声明后全量架构通过，未放宽限制。日志 build/devtools/r3/win-six.log、build/devtools/r4/。检查 PE 直接依赖，只有 MF 解码测试导入 mfplat.dll 和 mfreadwrite.dll，波形测试、普通工作台、空窗、地图、PDF 未引入。

下一步接 MediaSession、真实输出时钟和可见视频帧，单列 G1 / C9。当前 Windows 仍只枚举到一个显示器。异 DPI 实物双屏与拔屏、读屏、其他原生桌面硬件及 macOS / Metal 未验，不改 T4 / T5 结论。

## 2026-12-21 · R4 / C8-A 本地播放与零尺寸恢复

[播放器](../../docs/media.md)接通独立解码工作线程、可取消定位、有限 PCM 和视频队列、XAudio2 输出、等比图像与波形控件。按设备消耗帧数推进，AVI 起点显式补 96 帧静音。处理暂停预览前音频先行、切源和 seek 迟到、阻塞时更改播放意图、短音轨结束后继续视频等边界。相同图像暂停不重新上传。测试确认增益为零时真实端点继续消费。

Win32 原生最小化首测在 DX12 报 framebuffer extent 非正、Vulkan 报 empty framebuffer。平台必须继续通知真实的零尺寸，不能直接吞掉 WM_SIZE，也不能伪造 1×1。改由共享[窗口运行时](../../docs/frame-readiness.md)挂起零尺寸表面，取消过期等待，恢复时重新请求绘制。根/附加窗均测空尺寸、过期绘制、最新缩放、挂起期间无重试及不误伤邻窗。收紧实现后原有多窗口几何守卫通过，未放宽 30/120 行限制。

Windows Release：媒体 9/9（显式启用真实后端），独立头 7/7，结构 279/279；窗口相关定向测试共 12 项。WAV 与 AVI 使用真实 MF + 静音 XAudio2，AVI 100 次定位逐次等到新帧，共 1,553 ms。6 秒重播 288,000 个 PCM 帧，时钟与帧起点绝对差 P95 30 ms，播放器计数掉帧 / 欠载均 0。Intel Graphics 150% DX12 和 Vulkan 两端首帧、时间码、暂停、重传、最小化期间进度、恢复与原生关闭通过。输入为程序事件，读回不是屏幕物理测量，静音系统时钟不是声学同步。

WSL2 Arch GCC 16 dev-lines：双工构建中断后仅隔离临时副本的残缺事务及本次媒体对象，重新同步、单工编译。中立会话/波形/控件 5 项，窗口 12 项和样本生成 2 项通过；4 个 Windows 后端用例明确 SKIP，不计为 Linux 播放。日志在 build/devtools/r4/，包括 win-audio-final、arch-recheck、probe-verified、linux-verified-tests 与各窗口专项。仅链接 media 示例和探针的对应目标引入平台媒体对象，PE 与输入清单为 play-imports-verified.json / links-verified.txt。

100 次开关对照：build/devtools/r4/cycles-{decode,output,session}.log 对应独立 MF / XAudio2 / 完整会话，末次自然空闲 3 秒后私有提交分别为 3,911,680 / 3,129,344 / 33,116,160 B，完整会话默认堆已分配仅 573,954 B。session-heap-control / session-heap-repeat 未复现高点；额外干预仅在测试进程中，不能解释高点或证明没有泄漏。

仍需跟进 C8 高点归因、30 分钟连续播放、设备热拔和物理同步。下一项 [C9 / G1](../../docs/superpowers/plans/2026-12-18-makepad-components.md#c9--3d-视图scene3d) 应先在独立渲染通道验证深度遮挡、UI 合成、提交成功后复用和资源退役，不能用 CPU 光栅回读替代。

## 2026-12-21 · R4 / C9-A 离屏场景与 B1 分包

[交叉网格视口](../../docs/scene3d.md)接通可选 scene-pass、scene3d 和三个渲染后端的专属管线。绘制不可变快照到颜色和深度附件，以普通贴图合成，UI 侧处理相机、旋转与射线拾取。每帧可见请求按快照和像素尺寸去重，上限 8 个目标和 16 Mi 像素。提交前不增加绘制或复用计数。TestApp 推进 60 秒虚拟空闲无新呈现。

Windows Intel Graphics 150% DX12 与 Vulkan 均为硬件设备。11 帧轨道探针验证遮挡、逆序、拾取、菜单、裁剪、透明度、视口和相机；两端各预热 120 帧后再跑 1,200 帧，绘制和复用各 600 次，旧快照释放，压力段无抓帧或普通位图上传。移除测试进程 D3D12 设备、注入 Vulkan 提交失败后均完成实际设备重建、代次更新、原快照重绘与复用。没有用该实验宣称零泄漏或物理拔卡恢复。

混合帧先复现 DX12 拒绝超预算场景后仍消费普通位图失效，下一帧绿色位图丢失。将场景解析和预算检查提前到位图变更之前，Metal 同步调整。两端重新验证位图/场景同 ID、场景去重、两种预算拒绝、下一帧复用、淘汰及人为改换 1×/2×。Windows 中立渲染测试 17/17，普通图像 DX12、Vulkan 各 5/5，场景恢复 2/2。证据在 build/devtools/r4/g1/ 的 mutation-red、probe-verified、stress-verified、recover-verified、neutraltests-final、dx_images、images-final 日志。

首次分包检查在空窗也找到 9,444 B 完整 DXIL/SPIR-V。用 scene-pass 私有只读程序表代替后端直接嵌入，Metal 同样独立生成。等功能 Windows Release 对照，空窗、文字按钮、账本分别减少 9,216 / 9,728 / 9,728 B，交叉网格不变（sizes-pre.json / sizes-final.json）。后续拒绝帧修复导致的变化不计入该数。G1 专项 `compile_shaders.py --scene --check` 通过；全量检查在本机仍报告 8 个旧版普通 Metal 文件有差异，不以 Windows SDK 生成物覆盖 macOS 基线。

## 2026-12-21 · R4 / C9-B 静态模型首批

[可选 scene-gltf](../../docs/scene3d.md#本地静态模型)只接收内存，支持 GLB 或显式 glTF + BIN、平面节点、交错和分离布局、三种无符号索引或无索引、多个图元和不透明基础色。文件访问、自动取景与 UI 留在示例，加载器不读取 URI。探针先逐网格比较两份折纸帆船，再同窗切源，检查四处显存像素和拾取、前帆 ID 3 与复用。测试数据由脚本生成，不打包。Windows 另验中文空格目录和错误外部缓冲返回 3。

首轮 MSVC 将测试宏中原始字符串内的转义当作通用字符，改用具名常量。定向 `tests/scene3d gltf` 先复现远处未引用顶点让预览缩成一点、接近 1 的合法颜色被当作非法索引。分别改为只压缩预览副本的索引引用、保留十进制边界用于区分颜色和精确索引；错误索引、越界颜色和非不透明 alpha 仍拒绝。证据 model-sctest、model-bounds-red、model-sctest-verified 日志。

Windows Release 场景 7/7、独立头 3/3、架构 280/280，硬件 DX12 与 Vulkan 通过两种输入首帧及模型探针。Windows 和 WSL2 的离线样本校验各 5/5（帆船 3、媒体 2），登记到双平台 CI。WSL2 Arch GCC 16.2.1 dev-lines 单工构建，宿主 sysroot，场景 7/7；X11/Xvfb、Wayland/WSLg 下 Vulkan llvmpipe 100% 通过示例、轨道、目标预算和两种模型。日志在 build/devtools/r4/g1/：model-header、model-arch-ci、model-gltfprobe-verified、model-utf8、linuxmodelbuild-verified、linuxtest-verified、linuxmodelprobe-verified、linuxgpu-verified。

重新检查 Windows PE 和链接输入（sizes-model-verified.json），五个示例中仅 1,980,928 B 的模型查看器含 8 个加载对象，普通 3D 示例 1,920,000 B，直接导入 DLL 相同。两者功能不同，不拿差额当加载器净增。Windows PE 和 Linux ELF 非场景消费者没有 G1 程序，场景示例按各自平台各一套（model-checksize-verified、model-elf）。

下一步继续材质贴图、切源取消与资源寿命压力。C8 的水位归因和长片播放保留待办。当前 Windows 仅一块活动屏幕；WSL2 为软件设备，不能代替原生 Linux 硬件。异 DPI 双屏拖放与拔屏、macOS 编译与 Metal 恢复、物理声画和端到端 T4/T5 仍未验收。

## 2026-12-21 · M4 / I3 逐节点派发

在已有双窗可变布局、CG1 断连探针和时间线输入迁移之上，补齐[实际调用返回记录](../../docs/frame-inspector.md#派发明细与刷新请求)。每个运行时单独保存同步作用域，嵌套事件隔离，按 after-event 原始上下文及观察器代次校验。启用时才计时、复制结果；F7 最多 32 步，128 行总预算。处理器和事件分别显示同窗最强刷新请求，计时为含子调用的墙钟。指针捕获重定向，不增加捕获派发阶段。按路由深度估算容量后，16 层动态树的额外普通分配分别从 9、7 次降到 2 次；[对照与局限](../../docs/frame-inspector.md#派发开销对照)。

结构回归首次发现 UI 清单 221 行、调度 137 行越界。保留原门槛，合并相邻测试登记，将主窗失效入口移入 runtime_invalidation.cpp，两个旧守卫均已复绿。WSL 先前精简构建副本缺少文档、工作流与样本，补齐后完整结构 287/287。Windows 三包并行运行在编译 ui-testing 时 mcpp 报 bad allocation，未计为通过；保留此前已完成的两个 Component Lab 测试，单工按包重跑其余测试和窗口探针成功。

Windows 与 WSL2 Arch Release 各 326 项定向测试，四组窗口共 8 次冒烟和 4 次 Shader 联合回归。Windows 证据在 build/devtools/r5/m4-i3-{dispatch,lab}-06.log、m4-i3-*-07.log；Linux 在 build/devtools/r5/m4-linux-03/i3-*-06.log。[报告与边界](../../docs/frame-inspector.md#派发明细的原生复测)。下一步：失败帧记录及回放、异步失效来源和渲染 CPU 分段。WSLg 短会话握手延迟未解决；本机 WMI 仅一块活动显示器，真实异 DPI 双屏、拔屏、物理 Linux、macOS 与 T4/T5 未验收。

## 2026-12-21 · M4 / I3 未采样绘制、证据回放与 CPU 分段

把两种失败分开：运行时无样本只记录[尝试号和最后检查点](../../docs/frame-observation.md#未发布样本的绘制尝试)，F7 可暂停翻阅。另有[已呈现双窗场景的像素断言](../../docs/preview-session.md#失败记录与重试)，按同票据区域生成离线页、JSON 和差异图。仅对固定用例显式重试，不从报告执行指令。两次回执核对实际按键派发和目标，不保留文本。03 轮离线页发现重载行与后续截图复用了帧号字典；已分离，按固定回执补测试并在四组环境重跑。以 04 轮 12 次会话为准。

I3 新增 [F8 渲染器阶段明细](../../docs/frame-inspector.md#f8-渲染器分段)，显示六段现有 CPU 统计，不新增时间线行。Wayland 首次重载检查失败，单独 3/3 可复现，r2 决策已写入但 128 行里有 117 行未就绪。用 256 次等待回归后折叠相邻的连续等待，原断言及额外两轮通过。两端独立 slangc 在故意错误的 r4 打印语法错误后异常退出（Windows 3221225477，Linux -11），前一轮也能在日志看到；CGPUI 拒绝更新并保留 r3，r5 恢复。不要据此称编译器本身正常退出。

Windows x64 和 WSL2 Arch 各 348 项定向 C++（架构 291、头 1、UI 2+15+9、Component Lab 2、ui-testing 4、devtools 24），Python fixture 各 86 项。首次 Windows CPU 构建 MSVC C1060，未修改系统设置；先用 build.ps1 -j 1 单独构建 tests/devtools，再顺序测试和冒烟。四组窗口各 2 次检查窗冒烟、6 个 Shader 检查点，两窗逐段核对；旧 CG1 探针默认/授权各一次。Windows 日志位于 build/devtools/r5/m4-replay-{attempts,frame,dispatch,dev}-01.log、m4-replay-session-*-03.log、m4-replay-*-04.log 和 m4-cpu-*-02.log。WSL2 归档 build/devtools/r5/m4-linux-04/，最终架构、devtools、窗口冒烟及 Shader 以 cpu-*-01.log 为准。

下一步为事件以外的异步失效、UI 侧分段和更多登记场景，不把 F8 计入 GPU 或物理延迟。其他 M4、组件 B、性能与体积、M5 和硬件矩阵保持分项待办。本机再次只查到一块 WMI 活动显示器。

## 2026-12-21 · M4 / I3 异步来源、UI 分段、第二登记场景和默认 SDK

六类[异步回调刷新](../../docs/frame-observation.md#异步回调的刷新请求)按回调、窗口和观察顺序记录，同一子窗请求不重复计数；排除未就绪重试、嵌套派发和直接绘制。绘制中换观察器立即退订，旧快照继续可读。F7 队列按有效配置分代，F9 记录 UI 四段，F8 保留渲染器六段。不跨帧拼接，不表示 GPU 时间。四组各两次检查窗冒烟和一次六步 Shader 联合流程，[逐窗核对](../../docs/frame-inspector.md#异步请求与分段实测)。Slang 仍在故意错误 r4 输出诊断后异常退出，应用保留 r3，r5 恢复。

[第二登记场景](../../docs/preview-session.md#两个登记场景复测)验证焦点释放、控件换型与移除后恢复，仅最终读取无编辑器的 B 窗。两场景正常、故意错误、独立重试共 24 次。重试核对首跑报告 SHA-256、相同差异、区域及 PNG 尺寸。换型负例 Win32 DX12、Vulkan 各 144/878，WSL2 X11、Wayland 软件 Vulkan 各 46/288。四组原 CG1 拒绝/授权会话通过。均非物理验证。

[SDK 消费者](../../docs/sdk-packaging.md#headless-frame-observation-consumer)用安装头独立编译，不需要工具库。WSL2 本地 11 库在外部前缀编译链接，两协议窗口均呈现，无显示的观测样例通过。系统 CTest 因 expat 缺 XML_GetCurrentColumnNumber64 无法启动，未改系统，在独立目录校验并解包 CTest 4.1.2，注册测试 1/1。Windows x64 本地 12 库逐一核对 /MT，首次直接消费因当前进程未加载 INCLUDE/LIB 停在编译前，独立进程初始化 VS DevShell 后通过。非正式 /MD 或 host-coupled 干净归档。

两端同一集合 360 项定向 C++（294 架构、3 头、32 UI、2 Lab、4 ui-testing、25 devtools），各 94 项 Python fixture、16 项 SDK 头、9 项 DX12 包图。Linux 另验 macOS 参数拒绝，不是原生运行。首次 Linux 结构守卫发现头测试清单两项合写，分行后通过。Windows 证据 build/devtools/r5/m4-async-*-02.log，fixtures、slider、bar 以 03 为准，SDK 为 m4-async-sdk-consumer-04.log。Linux build/devtools/r5/m4-linux-05/async-*.log，架构、回放与 fixtures 以 03 为准，SDK 见 async-sdk-*.log。下一步为可选工具库外部消费。

## 2026-12-21 · M4 / B1 可选开发组件外部消费

开发包新增 [`-tools` 变体](../../docs/sdk-packaging.md#optional-development-components)，不改变基础包默认图。工具叶包必须只依赖 UI，按需导入，拒绝缺失的必需库、未知必需组件和跨安装前缀混用。支持选一项、两项或都不选，独立输出目录与归档。macOS 分离输出解析，兼容旧 Bash 的空参数，不把开关当作待替换目录。验证默认与选配的三平台布局清单、实际 CMake 配置与失败分支。

Windows 本地 14 份 /MT 静态库，按 12、13、13、14 库组合在外部目录分别编译运行。WSL2 Arch 在仓库外搬移两份前缀，基础 1/1、工具 4/4 CTest。单项分别检查 CG1 目标与乱序、歧义与等待预算；组合验证点击、旧句柄失效与已禁用按钮。两套前缀的 GUI、观测程序逐对 SHA-256 一致；[尺寸与口径](../../docs/sdk-packaging.md#local-component-measurements)。不是两次干净构建，不把两份工具库或不同样例的字节数当成发布净增。

两端架构 295/295、Python fixture 101/101、SDK 头 16/16、DX12 包图 9/9。Linux 另验 macOS 参数 2/2；首次直接拷贝 CRLF 脚本使 Bash 停在 pipefail，测试副本统一 LF 后通过。Windows 日志 build/devtools/r5/m4-tools-{arch,fixtures,sdk-consumer}-02.log，WSL2 build/devtools/r5/m4-linux-05/tools-{arch-02,fixtures-03,sdk-external-02,sdk-link-01}.log。Windows /MD、Linux host-coupled 正式归档、macOS 原生、T3 及组件独立消费仍待补。本机 WMI 仍只看到一块活动显示器，不关闭真实双屏、拔屏与 T4/T5。

## 2026-12-21 · M4 / T3 Win32 双窗系统无障碍

[独立进程实测](../../docs/preview-session.md#win32-系统无障碍实测)只访问本次启动的受控预览。以系统 UI Automation 的 RangeValue 改 B 再改 A，独立客户端重新查值；CG1 只用 windows、tree、wait 复核，不注入按键，不授权读回。两窗从 25/75 变到 25/61、38/61，成功帧 1/1 → 1/2 → 2/2。DX12、Vulkan 均为 Intel Graphics，驱动 32.0.101.8826。06、07 每后端各两次，格式整理后 08 用同一二进制再各一次，另跑 T2 默认与授权会话。Windows 日志 build/devtools/r5/m4-uia-{dx12,vulkan}-{06,07}.log 和 m4-uia-paired-08.log。

首次脚本拒绝 8.3 临时目录与 PowerShell 长路径不一致，改在构建前解析规范路径。发现标题为空、UIA 无名根屏蔽标题和虚拟子项错误返回整窗宿主，分别用 m4-t3-{red,uia-red,host-red}-01.log 复现 exit 6、18、20。恢复 WM_NCCREATE 默认处理，无名根返回 VT_EMPTY，只有片段根提供 HWND 宿主。此前递归查到 100 个滑块；修复后 A 的整个子树只剩本窗和所拥有 B 窗的两个，按每个原生窗直接子项定位并检查叶子，不取第一个蒙混通过。无显式名称的普通子节点保留空名称。

两端结构初跑 293/296，生命周期文件 113 行、提供器测试 181 行超限。合并重复行，守卫不放宽，最终两端架构 296/296。本轮分阶段去重 C++ 两端共同 362 项，Windows 另 20 项（9 UIA、主子窗、客户端标题栏、9 窗口）；各端 104 Python fixture、16 SDK 头、9 包图，Linux 另 2 项 macOS 参数。Windows build/devtools/r5/m4-t3-{uia,titles,window,chrome,arch,fixtures}-03.log，WSL2 build/devtools/r5/m4-linux-05/t3-{arch,fixtures}-02.log。下一步补 T3 菜单、激活、系统输入及 Dock 跨窗，独立于 Linux 桌面、macOS、实物异 DPI 双屏与拔屏。系统无障碍 API 成功不代表真实读屏、IME、T4 或 T5。

## 2026-12-21 · M4 / T3 系统菜单、双窗输入法与 Dock

[Win32 菜单](../../docs/preview-session.md#win32-原生菜单实测)由系统加速键表处理八次按键，不直接发命令。[IMM32](../../docs/preview-session.md#win32-双窗输入法定位)的 144 → 96 DPI 复现旧坐标，exit 8；现仅由焦点 HWND 更新组合及候选区域，换焦点、同一逻辑锚点重缩放、共享私有 HIMC 均通过。未选择真实输入法。

[Dock 系统探针](../../docs/dock.md#系统事件与窗口复用)不再依赖视图直接派发。首跑主窗平台聚焦、运行时未聚焦（m4-os-dock-dx12-02，独立测试 m4-os-focus-red-01 exit 2）；补主子窗激活前的状态同步。Win32 双后端各两次原生关闭和各一次离屏文件恢复通过。WTS 查询会话为锁定；默认跨窗用例三栏均被遮挡，返回 4。未保留临时置顶尝试，未绕过 WindowFromPoint 检查。旧 T2 DX12 单次也停在跨窗阶段。解锁后先复跑默认拖回及原 T2，不能以关闭浮窗替代。

X11 第一次和加诊断后，子窗持有捕获，主窗收到移动，未产生回停预览；关闭抓取的 owner_events 后，私有 Xvfb XTEST 回停、失焦取消和恢复通过。07–10 四轮 SHA-256 一致，缺 PID、错误 PID、跨平台 --close 均被拒绝。另跑 T2 X11 跨窗、Wayland 命令及两边离屏恢复各一次。WSL2 为软件 Vulkan，不是独立 Linux 桌面。

两端架构 298、Dock 6、头 5、多窗 6、启动定时器 1；另 Windows 平台 34、Linux 平台 9，去重定向 C++ 共 Windows 350、WSL2 Arch 325，各 113 Python fixture。Linux 架构初次 297/298，拷贝的 runtime_run.cpp 为 CRLF，守卫按 LF 匹配调用顺序；只对 WSL2 构建副本规范换行，未放宽守卫。证据为 build/devtools/r5/m4-os-*-{07,08,09}.log、build/devtools/r5/m4-linux-05/os-*-{07,08,09,10}.log，Windows 的跨窗失败也单列在其中。单块活动屏，实物双屏、拔屏、原生 Mac、真实中文组词和 T4/T5 均未关闭。可继续推进 R1 组件独立消费和体积对照。

## 2026-12-21 · R1 / B1 / B4 组件独立消费与日历布局裁剪

[可选 SDK](../../docs/sdk-packaging.md#optional-workspace-widgets)增加 widgets 和 tools-widgets。基础清单、默认链接顺序不动。Viewport 可独立链接，DataGrid 自动依赖它，Dock 和日期各自使用基础 SDK。先复现并修复两处问题：删除基础库后重新 find_package 仍成功，示例目录包含未登记的构建产物。配置时检查基础库和请求项的依赖，按清单复制样例。CMake File API 首跑发现组合用例的 viewport 在基础图之后；接受两种符合依赖的顺序，仍拒绝放到 grid 之前。Mac Phase J 手动分支 verify_optional_sdk 已接线，未触发远端运行。

Windows x64 /MD、WSL2 Arch host-coupled，各取同批真实静态库，四份本地安装子集解包到仓库外。每端通过 1+4+6+9 项 CTest；另跑固定示例路径的同组对照，所有重复消费者 SHA-256 相同。Windows 普通搬移时匿名命名空间和 PE 哈希字段不同，不将两个目录中同样大小误写成相同内容。基础与组合 GUI 的 SVG 和首帧检查、原日期交互探针（105 节点、16 帧）在 Win32 Intel DX12 / Vulkan 与 WSLg X11 / Wayland llvmpipe 均通过。普通安装和固定路径的原始映射、链接输入与 CTest 集合均重查。

通过 GNU ld map 定位 layout → labels → Field → UI。原消费者对象仅链接日期库会缺 TextModel 等符号，语言选择移至 picker 后同一对象重链成功。保持完整 CMake 接口，实际 [同功能报告](../../docs/sdk-packaging.md#workspace-component-measurements)中仅日期库输入变化：日期 / 无窗组合分别减少 131,584 / 121,344 B（Windows）、3,447,112 / 3,258,152 B（WSL2）。无新增直接导入。Windows widgets ZIP 减 482 B，Linux tar.gz 反增 128 B，不能当作完整窗口、SDK 发布包或系统依赖的同比节省。

初跑两端冷编译时本机提交内存紧张，MSVC C1060，WSL2 中断后重试报告 corrupt compiler transaction record。未改系统配置；错开构建，Windows 同目录复跑，WSL2 新建工作区仅构建所需 17 库和 example_workbench。首次结构守卫阻止在测量驱动里复制样例树，改用 stage 模块的源清单。最终各端 299 架构、6 日期、4 工作台、3 日期头，143 Python fixture、16 SDK 头和 9 DX12 包图；WSL2 另 2 Mac 参数用例。Windows 另跑已有 Phase J 两项审计可执行程序。证据在 build/devtools/r5/m4-widgets-{matrix-fixed-02,matrix-fixed-03,matrix-04,compare-win-08,compare-linux-08}.json、m4-widgets-{dates,ledger_workbench,header_cleanliness}-05.log、m4-widgets-window-06.log、m4-widgets-{arch,fixtures,recheck}-08.log 和 m4-linux-05/widgets-{matrix-01,matrix-02,matrix-fixed-03}.json、widgets-{dates,ledger,headers,window}-06.log、widgets-{arch,fixtures,audit}-08.log。

没有生成干净提交的正式 SDK、上传或签收 macOS。复查仍为锁屏和单块活动显示器，解锁优先复测 Win32 跨窗回停；物理双屏、拔屏、读屏和原生平台分项待验。后续可独立推进 R2 图表与 Markdown 的组合负载和外部消费。

## 2026-12-21 · 复测 Win32 T3、C5 表格与 R2 内容消费

解锁后在本地 Default 桌面分别跑 Win32 DX12、Vulkan，T3 各三次跨窗回停通过。T2 Vulkan 三次通过，DX12 第 04 轮在浮窗回停退出 4，第 05、06 轮通过。未确认首次失败原因，补了命中错误诊断，不以复跑删除首轮结果。三项曾在锁屏失败的 Vulkan 桌面像素测试解锁后通过。见 [Dock](../../docs/dock.md#2026-12-21-系统探针记录) 与 [Studio](../../docs/studio.md#wayland-等待)，不能代替异 DPI 双屏、真实读屏和输入法。

[Markdown 行列编辑](../../docs/markdown.md#表格编辑的范围)共用表格扫描器，处理转义、混合换行、空格子、外框和失败不改历史。四条窗口路径各验证 15 个呈现帧与五步撤销，全文逐字节复原后各做 30 对插入与撤销。表格阶段 Windows 和 WSL2 各 10 项 Markdown 行为、4 项独立头与 300 项架构测试。Linux 首次 5 项结构失败，复核副本换行后第 08 轮通过；未放宽守卫。证据见 build/devtools/r5/m4-content-{architecture,markdown-dx12,markdown-vulkan}-06.log 与 m4-linux-05/content-{markdown-x11-07,markdown-wayland-07,check-architecture-08}.log。

[内容 SDK](../../docs/sdk-packaging.md#content-component-measurements)与原工具、控件交叉成八种本地安装子集，两端各 56 项 CTest。按链接 map 将图表拾取和浮点标签格式化分离；相同无窗联合笔记在 Windows /MD 从 228,352 降至 102,400 B，WSL2 host-coupled 从 3,502,416 降至 162,096 B。仅内容包本身反增 19,972 / 410 B，不把 EXE 差值当归档收益。证据在 m4-content-{matrix-01,matrix-05,compare-05}.json 和 m4-linux-05/content-{matrix-04,matrix-05,compare-05}.json。此轮早于后续高亮，新增链接白名单不算重测体积。

## 2026-12-21 · C3 重绘与 Ctrl+8 联合负载

[四样本覆盖优化](../../docs/charts.md#追加与重绘成本)只初始化实际使用的瓦片像素，透明底首个部分覆盖直接按样本数算 alpha，保留重叠所需的原始四样本。独立对照覆盖 256 档透明度与边缘混色，两端图表套件各 10 项通过。每端六负载、12 对新旧独立进程，Windows / WSL2 全景追加 CPU 重绘 P50 逐对变化中位数为 −6.3% / −14.5%，历史 P95 反而略高。四条窗口路径复核原始拾取、尖峰和断线。详见 m4-raster-pairs-03.json 与 m4-linux-05/raster-pairs-03.json。

[Ctrl+8](../../docs/studio.md#笔记与信号同帧压力)增加第六组 Dock 布局。每帧在同一 UI 线程追加 4,096 点并交替插入中文、撤销，和不追加组对照，按进程计时后取分位数的中位数。初版 Windows 与 WSL2 各 18 次，见 m4-stream-*-09-?.log 与 m4-linux-05/stream-*-09-?.log。最终探针还拒绝同适配器但设备代际已变的帧；汇总脚本检查唯一成功行、各模式计数、尺寸、字节及分位数，不能靠 Cocoa 退出码推断完成。

并发编译期间 Windows 出现资源耗尽记录与 C1060，WSL2 会话中断。重试报告 corrupt compiler transaction record。仅对本次 WSL2 隔离副本在确认进程与路径后备份中断的尝试、运行记录和零长度槽位文件；未清理其他构建或改系统配置。错开两端构建、改用单任务后 Linux 第 09 轮 Studio 6、Dock 7、架构 301、Python 8 均通过。期间主机另有编译活动，短测不作为 P0 基线。

## 2026-12-21 · Dock 预检与 C5 代码前景

[手动观测工具](../../docs/dock.md#双屏手动观测)只读取正常工作区，约 100 ms 采样；无呈现帧时保留缺口，不填旧 DPI。窗口捕获、应用捕获和未知值分开报告。Windows 第 06 轮启动预检、第 07 轮正常收尾及 WSLg 第 09 轮为旧日志；v2 引入每次启动的独立 ID，拒绝误拼接，旧日志不冒充新格式。第 13 轮 Windows 双后端均复测单窗、离屏文件双窗和仅向自建观测窗发最小化 / 还原 / 关闭，分别 3 和 4 个观察样本，均恢复首帧并有合法结束记录。预检不是双屏，观察不推断物理动作。

[代码围栏](../../docs/markdown.md#代码围栏高亮)用相对行号和块 ID 保存最近围栏的注释检查点，源码与预览共用前景段，未知语言降级为文本。长行少分配样式但仍推进状态。第 11 轮 MSVC 旧预处理器对含原始字符串的断言宏做字符串化时报 C2017；保留原测试输入，改为只报失败行号，第 12 轮通过。无窗 SDK 增加模型对象白名单，复核 Windows 与 WSL2 第 05 轮各 16 份链接 map，见 m4-code-map-15.log 与 m4-linux-05/code-map-15.log。

第 13 轮 Win32 DX12、Vulkan 在 markdown.code 的第 2 次读回均发现关键字完全未变（第 28 帧，退出 4），尽管 PaintList 的 run 测试已经通过。定位到中立四边形和各后端均只取整行颜色。新增[共享前景解析](../../docs/renderer-planning.md#rich-text-foregrounds)，使用未归一化的簇偏移；DX12 / Vulkan 不再覆盖前景，仅乘一次合成透明度。Metal 接同一解析器，未在 Mac 构建。第 14、16 轮 Win32 双后端两栏各改变 273 个像素，邻近对照区为 0，撤销后原区差异为 0。独立双字形像素测试也在两个后端通过，不以绘制元数据替代实际输出。

Windows 第 15 轮 Release：18 项中立渲染、301 项架构、13 项 Markdown、Studio 6、Dock 7。PowerShell 把单个渲染测试过滤参数按字符展开，实际执行了 tests/renderer 的 125 项且全部通过，其中包含 vulkan_nested_opacity_test。第 16 轮另验更新后的共用像素结构守卫和双后端 renderer_text_pixel_test。四组 Python fixture 共 27 项。日志为 build/devtools/r5/m4-code-*-{11,12,13,14,15,16}.log。Linux 第 15 轮前后核对相关 91 个源文件与用例，忽略 CRLF 后一致。此轮主机提交内存一度不足，另一次 Windows 命令的启动环境报错；后续只读检查禁用登录脚本，未更改系统参数。

WSL2 Arch 第 15 轮 Release：18 中立渲染、13 Markdown、6 Studio、7 Dock、301 架构、1 Vulkan 嵌套透明度，另 27 项 Python fixture 通过。WSLg X11 / Wayland llvmpipe 同样验证围栏修改与撤销，两栏各 144 个像素改变，其余差异 0。Dock v2 两种预检均通过，Wayland 仍不支持全局工作区与平台捕获查询。见 build/devtools/r5/m4-linux-05/code-*-15.log、manual-*-15.log 与同名 JSON。

[第 15 轮同帧复测](../../docs/studio.md#2026-12-21--同帧复测)四条路径各 9 次均通过，汇总三轮独立进程分位数，不替代正式冷启动与交互测试。每次最多重解析一块、重投影一行。历史追加不请求新图，全景每个进程 70 次请求，Win32 164,277,120 B，WSLg 73,113,600 B。下一步可推进 C5 精确表格布局、结构编辑及查找替换，C6 连续阅读与搜索，按环境独立补验 Mac、原生 Linux、异 DPI 双屏及拔屏。未提交、分发或更改 Release 默认值。

## 2026-12-21 · C5 表格列布局与查找替换

[表格](../../docs/markdown.md#表格列宽与对齐)按投影文本的实际字宽定位，缓存与可见页同寿命的列停止位置。只保留屏内各格的样式和偏移；屏外测量单独计数。布局、选区、命中、预编辑和候选框使用同一格内坐标。列标记编辑保留横杠、反向选区和换行，按一笔事务撤销。Windows 第 01 轮 17 项通过，Win32 两后端读回确认字形确实移动。Studio 第一次链接发生在新增输入框实现两文件之间，报缺少 SearchField::text 和 composing；实现就位后又修正了布局结构化绑定的 const，未通过关闭测试绕过。

[查找替换](../../docs/markdown.md#查找替换)有单行查找和替换字段、按钮、双向回绕、跨页定位和单步撤销。合法选区预填；按字面在源码搜索，整批替换使用原文并检查字素边界。单次重建段上限 16 MiB，未对全文建立额外搜索索引。Studio 保留 Ctrl+F 的浮窗操作，用 F3 打开面板，只有搜索字段焦点才分派 Ctrl+Shift+Enter 到替换。新增的表格布局和查找面板对象不允许出现在无窗 SDK 模型示例的链接图中。未把历史体积数字当成本轮测量。

第 03 轮 Windows 和 WSL2 各通过 18 项 Markdown、6 项 Studio、4 项头文件、1 项结构测试和 11 项 Python SDK fixture。Win32 Intel Graphics 150% DX12、Vulkan 改对齐分别有 686、636 个目标区像素变化；WSLg X11、Wayland 100% llvmpipe 均为 339，所有邻列、源码正文及撤销后差异为零。四条路径另验查找框输入、标题与图片替代文本两处中文替换和一次撤销共 8 帧，以及原表格 15 帧、围栏颜色 3 帧和 30 轮插入撤销。见 build/devtools/r5/m4-table-*-03.log 和 m4-linux-05/table-*-03.log。WSL2 使用已有隔离副本、宿主 glibc 与显式软件 Vulkan，工具链提示 SubOS 未声明运行时，不是独立 Linux 分发闭包。

## 2026-12-21 · C6 连续阅读与跨页搜索

第 04 轮 [PDF 连续阅读](../../docs/pdf.md#连续阅读)：Windows 及 WSL2 均通过 PDF 6、资源 5、Studio 6、R3 结构 1、PDF 独立头 3。Win32 Intel Graphics 150% DX12 / Vulkan 依次为 29 / 31 帧，峰值驻留 32,957,744 B；WSLg 100% llvmpipe X11 / Wayland 为 36 / 33 帧，峰值 9,755,780 B。各自确认同一帧有两页或三页不同颜色，静帧无上传；沿用原始 300 页 PDF 和真实 PDFium，另验切文档。Windows 也复测两后端 Markdown、Studio full。日志 build/devtools/r5/m4-table-flow-*-04.log 及 m4-linux-05/flow-*-04.log。

第 05 轮 Windows 复现条件写入 Markdown 第 19 项测试：同帧辅助功能动作不得绕过文档预编辑，普通输入不得消耗迟交保护，表格在窄窗末列自动滚动后放宽能命中首列。第 06 轮把单行输入框和 UTF-8 校验分别下沉 UI 和 core，两个可选组件之间不引入依赖；Core 5、Markdown 19、独立头 6、结构 1 及 SDK Python fixture 11 通过。未复用旧的 SDK 数字作为本次打包测量。

[PDF 搜索](../../docs/pdf.md#跨页搜索与高亮)按字面匹配，工作线程双向扫描，每批最多八页。强制挂起旧提取再成功返回，检查取消、切词、切文档、挂起、上一处和下一处、语义进度、提取失败与页面状态隔离；复用已打开的文档，不在 UI 线程复制全文。第 06–08 轮 Windows 和第 09 轮 WSL2 已通过九项 PDF 测试，四条窗口路径都从第一页查到第 300 页、反查第 299 页并回绕首页，按实际读回验页头，未将页号或字节偏移视作选区。各路径另验 Markdown 和 Studio full。日志 build/devtools/r5/m4-table-*-{05,06,07,08}.log 和 m4-linux-05/search-*-09.log。

## 2026-12-21 · C6 文字范围几何与命中高亮

PDFium 可选解析 CountRects / GetRect。文本提取和范围请求使用同一遍历规则，统一处理代理对、零值和无效标量。范围按 UTF-8 字节映射回 PDFium 字符，不将字节当字形序号；只为当前命中定位，按实际页面在单页/连续模式下旋转、裁剪和放大跟随。只改用户旋转或缩放不会重新提取文本。最多保留 256 框，超限、无 API 或不可用时保留页和字节结果，不模拟视觉选区。页槽几何改为调用方固定缓冲，不再每帧构造三元素堆容器。

同时合并在途重复查询，连续或放大模式下原地单击页面不清除已命中位置；针对取消后先收到删除再收到提交的输入序列，为 PDF 字段、Markdown 和 Studio 跨面板路由补回归。这是模拟事件，不是 macOS 原机 IME 验收。

第 10 轮 Windows Release：PDF 11、资源 5、Studio 6、Markdown 19、Core 5、结构 2、独立头 9 全过，另验 SDK Python fixture 11 和打包头文件检查 16。Win32 DX12 / Vulkan 完整 PDF 探针 58 / 86 帧，首页标题各 5,133 个样本改变，邻近区域和清除后差异均为零。两条路径另验表格、查找、代码着色、30 轮插入撤销和 Studio full。日志 build/devtools/r5/m4-table-*-10.log。另串行复跑 reader_search、search_highlight、search_panel、provider 和 pdfium_text 五次，共 25 次通过，见 m4-table-repeat-10.log。

第 10 轮 WSL2 隔离副本核对 132 份相关文件。Release 共 57 个 C++ 用例与 Windows 同组通过，另验 11 个 SDK Python fixture。WSLg X11 / Wayland 的完整探针分别 90 / 88 帧，各有 5,456 个标题样本改变，其他区域及清除后的差异为零。四条路径的[同帧与文字高亮结果](../../docs/pdf.md#2026-12-21--四条呈现路径)按采样点计，不是去重像素；模拟输入和软件 Vulkan 不能抵作实物。另验 Markdown 表格和查找、Studio full。日志 build/devtools/r5/m4-linux-05/search-*-10.log。未调整系统参数、默认构建或分发设置，未提交。

后续 C6 自由选择复制、缩略图、目录与链接确认；C5 矩形多格和富文本结构；其余组件、性能与工具按 task_plan 继续。只读 WmiMonitorID 仍一块活动屏，真实异 DPI 双屏双向拖放、静置/拖动中拔屏及独立 Linux / macOS 原生矩阵仍待实测。

## 2026-12-22 · C6 文字选择、书签目录、链接确认与 Q1 续画

独立 PDF 示例 T 切换文字选择，B 切换书签，L 后单击纸面检查链接。跨页选区、字符框与选中复制权限进提供器及 Reader，目录和链接共用可取消的元数据作业。窗口中仅在显示完整 HTTPS 地址且收到第二次明确操作后才请求宿主。没有在 Studio 接入打开外部链接。测试使用内存剪贴板和模拟 URL 服务；真实 PDFium 探针核对 `Page 1`、两端字框、清除、完整地址和取消，另用三页样本核对六个节点、本地跳转的页面颜色和外部项无动作。见[运行方法与实测](../../docs/pdf.md#2026-12-22--选区目录和链接)。

- 第 12–15 轮 Windows Release：PDF 测试从 15 增至 23，全部通过。第 14 轮资源 5、Studio 6、R3 结构 1、PDF 独立头 6，第 15 轮 SDK 内容 13 和打包头 16 个 Python fixture 通过。第 15 轮 Win32 DX12 / Vulkan 的选区各改变 2,177 个采样点，对照区和取消后均为零；另验目录与链接取消。示例输出及日志位于 `build/devtools/r5/c6-*-{12,13,14,15}.log`。没有给浏览器发送真实请求。
- 第 15 轮 WSL2 Arch 实库 Release 先通过 PDF 23、资源 5、Studio 6、独立头 6、R3 结构 1 和两条窗口路径。第 16 轮用五项失败复现四类问题：借用选区 / URL 查找时提前清空、同代重取短目录仍沿用旧行、400% 选中屏外字框、模态浮层吞了迟交输入法终结事件。逐项修复后 PDF 23、结构及 Studio 通过，再复测窗口。失败与修复日志 `build/devtools/r5/m4-linux-05/c6-{regression-red,pdf}-16.log`。
- 第 16 轮 Wayland 记录到 102 帧内 76,392 次图像池回调。第 17 轮用[移窗测试](../../tests/resources/pool_owner_test.cpp)稳定复现：32 次重复布局而不绘制，回调从 1 增到 33。改为等待 flush 实际上传后才合并续画，并检查关闭、换窗和零授权。第 17–18 轮 WSL2 核对 115 份相关文件，PDF 23、资源 5、地图 5、Studio 6、R3 结构 1、PDF 独立头 6 均通过。WSLg X11 / Wayland 真实 PDFium 检查各 10 次回调、选区各 2,224 个样本改变，另验目录、地图与 Studio full。Wayland 用时仍约 4.45 秒，不能称为端到端提速。软件 Vulkan、宿主 glibc、注入事件，不代表独立 Linux 或物理链路。日志 `build/devtools/r5/m4-linux-05/c6-*-{17,18}.log`。
- 第 18 轮 Windows 最终资源测试 5/5 通过。主机剩余提交额度持续波动，单工保护复查仅剩 597,612 KiB，停止在下一套构建前，未关闭 WSL、终止其他进程或调整系统参数。Windows 第 15 轮不能抵作后续回归的最终结果。

下一步：主机内存允许时串行重跑 Windows Release 的 tests/pdf、tests/architecture r3_resources_structure、tests/header_cleanliness pdf_、tests/maps、tests/studio 和 examples/pdf。用 `build/devtools/r3/pdfium/windows/pypdfium2_raw/pdfium.dll` 和 `build/devtools/r3/atlas.pdf` 两个绝对路径，分别跑 DX12 / Vulkan 的 `lab_pdf_probe`、`lab_pdf_outline_probe`、`lab_maps_probe` 和 `lab_studio_stream <backend> win32 full`。随后推进 [C6 缩略图](../../docs/superpowers/plans/2026-12-18-makepad-components.md#c6--pdf-阅读器pdf-view)、C5 矩形多格，以及 task_plan 的其余里程碑。本轮只读 WmiMonitorID 一块活动屏，不把注入、WSLg 或窗口读回记作真实异 DPI 双屏、拔屏、独立 Linux、macOS 和物理输入验证。未提交。

## 2026-12-22 · C6 缩略图、C5 矩形表格、Vulkan 文字和 C7 本地归档

- 第 19 轮补完上轮 Windows 回归并完成 [PDF 缩略图侧栏](../../docs/pdf.md#缩略图侧栏)。同一文档、一个工作通道，正文优先于次画面，共享 Q1 八槽和一帧一张额度。Windows / WSL2 各 25 项 PDF、5 项资源通过，WSL2 另过地图 5、独立头 6、R3 结构 1。Win32 DX12 / Vulkan、WSLg X11 / Wayland 软件 Vulkan 三色探针分别 11 / 14 / 18 / 17 帧，三张独立纹理各 202,752 B，静帧无上传。日志 `build/devtools/r5/c6-*-19.log` 与 `m4-linux-05/c6-*-19.log`。
- [Markdown 矩形选区](../../docs/markdown.md#矩形多格选择与粘贴)：有向扩选、双击拖动、TSV、单格填充、边界拒绝与整批撤销。第 20 轮修正探针过早切段；第 21–23 轮 WSLg X11 的可见区读回确认命令 6 → 2，两栏却没有任何样本改变。Vulkan 只记录批次，未提交选区或光标几何。改为按原始绘制顺序合并物理矩形，保留原始批次与诊断类别，跨模糊段保留空槽的绝对编号。第 24 轮 WSL 构建中断。第 25 轮 Windows Markdown 21、Vulkan 帧测试 5、文字像素 1 均通过，两个后端另验 2× 裁剪、光标和遮挡。
- 第 26 轮结构测试 `renderer_source_structure` 返回 87，文字像素测试超过原定 60 行。把新增捕获拆到 [Windows 专属测试实现](../../tests/renderer/renderer_text_decoration_capture.cpp)，不增加行数上限。第 29 轮复测结构通过；同轮 [完全剪裁的提交计数](../../tests/renderer/vulkan_frame_solids_test.cpp)失败。用记录器实际范围和裁剪逻辑排除空剪裁，按原批次连续区间统计，多个字体图集片段仍只算一次提交。第 30 轮 Windows 的 Vulkan 帧 5、图像诊断 1、稳定顺序 1、文字像素 1、渲染结构 3 均通过。第 29 轮独立头 PDF 6、Markdown 5 均通过。
- 第 28 轮 [C7 受限 ZIP32](../../docs/maps.md#本地-xyz-归档) 接入目录源相同的 XYZ/PNG 校验。Windows 地图 6、独立头 5、R3 结构 1、双后端示例和两个探针通过。第 30 轮 Python 独立核对 320 个存储条目，[B3 清单](../../docs/resource-manifest.md)按动态文档记录 212,696 B，未授权分发的三种声明均拒绝。无网络请求，不等于获得商业地图离线许可。
- 第 30 轮 Windows Release：Markdown 21、PDF 25、Studio 6、地图 6、资源 5 及三个示例通过。Intel Graphics 150% DX12 / Vulkan 两端分别运行 Markdown、PDF 正文 / 书签 / 缩略图、地图程序源 / 归档和 Studio full。两栏矩形改变样本 590 / 598，对照 0。归档 Z3 → Z4 → Home 三次分别 15 个取样点，返回不重传。第 31 轮 [万行表按需测量](../../docs/markdown.md#表格列宽与对齐)显式开启，库默认仍为全量。冷布局整表 29,998 格、按需 15 格、静帧 0 格，二者在访问最宽格后列位置一致。Windows Markdown 22、结构 1、独立头 5、Studio 6、Markdown 示例、两个后端 Markdown 和 Studio full 均通过。SDK 内容 Python 13、头 16、资源清单 12 通过。日志 `build/devtools/r5/c5-*-{25,26,28,29,30,31}.log` 和 `c7-*-{28,30}.*`。
- 第 31 轮 WSL 报 `cannot retire the compiler reservation`。核实隔离副本中第 24 轮中断遗留的空预约无持有进程，保留旧元数据到副本外 `interrupted-run-24-backup`，未动其他工程或全局配置。第 32 轮同步核对 272 个文件后，用单工、单次作用域内存限制恢复。Arch WSLg Release 的 Markdown 22、PDF 25、地图 6、资源 5、Studio 6 共 64 项，另有结构 5、独立头 16、定向渲染 6 和三个示例均通过。X11 / Wayland 的 Markdown 矩形选区源码 / 预览改变 589 / 598，对照 0；PDF 三个探针、地图两种数据源、归档示例与 Studio full 通过。日志 `build/devtools/r5/m4-linux-05/c5-*-32.log`。宿主 glibc、llvmpipe 和注入事件，不代表独立 Linux 分发或物理设备验收。
- 第 33 轮 [XYZ 目录打包](../../scripts/dev/pack_map.py) Windows 和 WSL 各 3 项通过：独立样本 320 项逐字节一致、错误不发布、拒绝链接。日志 `build/devtools/r5/c7-map_fixture-33.log` 和 `m4-linux-05/c7-map_fixture-33.log`。
- 第 34 轮 [地图按需链接](../../docs/maps.md#归档按需链接)：Linux 程序地图与 Studio 未使用 ZIP 却带入读取器定义，MSVC 链接输入也存在两项。新增 maps-archive、maps_scene 和 tests/maps_archive 成员，CLI 用法不变。Windows / Linux 的 Studio 分别减少 2,048 / 49,904 B，地图 CLI 与 ZIP 探针文件大小不变。两个系统各过基础地图 5、归档 1、Studio 6、结构 2、独立头 5。Windows DX12 / Vulkan、WSLg X11 / Wayland 两种地图、归档示例和 Studio full 全过。新旧程序的输入与符号记录见 `build/devtools/r5/c7-*-34.log` 和 `m4-linux-05/c7-*-34.log`，Windows 原生探针为 `c5-*-34.log`。
- 第 35 轮 [列表与引用续写](../../docs/markdown.md#列表与引用续写)：按块识别任务、序号、引用，预览的 Enter 与退格写回单份源码，末行任务也能切换。Windows、Arch WSL2 各过 Markdown 24、结构 1、独立头 5、Studio 6、示例及两种窗口路径。每条路径以六次独立呈现验证任务续写、退出、跨栏焦点和两次撤销，再跑表格、查找、代码和 Studio full。WSL 另含底栏提示与预览链接末尾点击用例。Python SDK 内容两端各 13，Studio 两端各 124 通过、各跳过对端专用的 1 项。日志 `build/devtools/r5/c5-*-35.log` 与 `m4-linux-05/c5-*-35.log`。
- 第 36 轮两端再验 Markdown 24、结构 1、独立头 5、Studio 6、示例和四条窗口路径（含预览链接末尾点击的 TestApp 回归）。去掉列表编辑对矩形选区对象的引用：`editor_list.o` 的未定义符号 `Editor::table_range()` 从 1 到 0，Windows `dumpbin` 复查也为 0。两端六帧列表回放与表格、代码、搜索、Studio full 通过。记录 `build/devtools/r5/c5-*-36.log`、`m4-linux-05/c5-*-36.log`。
- [第 36 轮 B4](../../docs/studio.md#2026-12-22--可选地图归档复核)：Windows 11 项的 Release 输入、导入与 /MAP 重链接对照均通过。只有 lab_maps 含 ZIP 读取器符号，Studio 等其余 10 项均无。核对 11 份 map 摘要、文件哈希和文档中的字节数，结果保留在 `build/devtools/r5/c7-studio-linked-36.json` 和 `c7-pe-maps-36/`。与早期功能不同的快照相比，Markdown、PDF 和 Studio 的增长需分项归因，不自动抬高预算。

后续：C5 多行结构与超宽行预算、C7 矢量瓦片与样式、授权 HTTP 与到期、C6 系统服务及其余 [计划](task_plan.md) 继续推进。本机 WmiMonitorID 仍只有一块活动屏。异 DPI 双屏双向拖放、静置 / 拖动中拔屏、独立 Linux、macOS 及物理输入保持待验。未提交或发布。

## 2026-12-22 · C7 矢量瓦片、快照寿命和授权 HTTP 源

- 第 37 轮 [maps-vector](../../docs/maps.md#本地矢量瓦片) 分包，新增 MVT v2 子集解析、属性样式和 CPU 栅格化。单独限制文件、字典、几何、重复匹配和估算栅格工作量；绘制前统一预检，避免超量样式先做大量无效填充。合成样本 320 张、61,632 B，B3 三个目标声明逐张核对长度和哈希，未授权 package 均拒绝。Win32 四组窗口读回与旧的地图、ZIP、Studio 回归均通过。
- 第 38–40 轮 [Q1 固定快照寿命](../../docs/resources.md#快照到期)和[授权 HTTP 包](../../docs/maps.md#授权-http-瓦片)落地。WinHTTP 回环从 10 项扩到 12 项，新增同一 XYZ 的 Map 刷新和像素核对；只用本地合成源。第 40 轮用平台定时器登记中重置的用例复现过期 ID 覆盖（10 ms 而非 13 ms）；按代次撤销旧登记，补验注册期间同步到期。第 41 轮平移后同一失败瓦片被重试，修复为定时快照保留仍然可见、需求未变的加载错误。重试、未录取的预算项和下一代仍可重新判断。红测记录 `build/devtools/r5/c7-resourcespool_expiry_reentry-40red.log`、`c7-mapsmap_expiry-41red.log`。
- 第 40–42 轮 Windows Release：地图 6、ZIP 1、矢量 3、HTTP 2、资源 7、PDF 25、Studio 6，共 50 项；结构 5、地图与资源独立头 9。第 42 轮 Intel 150% DX12 / Vulkan 矢量日 / 夜分别 11 / 13、23 / 24 帧，三个阶段各 36 个样本，上传 18 → 36 → 36；复验两个独立 CLI、旧地图、归档探针与 Studio full。[HTTP 探针](../../tests/maps_http/loopback.cpp)实际 12 次回环 GET、不跟随跳转或重复发送，TestApp 999 ms 不重取，1000 ms 颜色 64 → 208。日志 `build/devtools/r5/c7-*-{40,41,42}.log`。
- 第 41–42 轮在 Arch WSL2 隔离目录用 `--configure-only` 核对同源 GCC Release Ninja。直接增加 PlutoVG 依赖会颠倒两个前缀映射，1,111 个共享对象中有 947 个编译设置次序改变。复用已导出的静态依赖后剩 12 个；联合构建相对普通地图共享 1,116 个、改变 0 个。数据 `build/devtools/r5/m4-linux-05/c7-dependencies-{41,42}.log`，不是实测节省的时间。
- 第 43 轮 [Windows B4](../../docs/studio.md#2026-12-22--可选矢量与网络来源复核) 11 项共同构建，核对显式对象、库、导入、重链接和全部 map 哈希，均无 MVT 或 HTTP；对比第 36 轮，PDF、地图、Studio 各 +2,560 / +3,584 / +3,584 B，其他 8 个不变。三者都保留快照计时符号，不能按函数记录摊销字节。另过 Python 头 16、资源清单 12、SDK 内容样本 4、地图样本 5、Studio 126（另有 1 项平台跳过）。
- 第 42 轮 Arch WSL2 隔离副本核对 122 份文件，Release 同一批 50 个行为测试、4 个结构、9 个独立头和 15 个 Python 回归通过。libcurl 回环通过 12 个请求，只有回环探针含该动态依赖。WSLg X11 / Wayland 日夜各两次运行，分别 43 / 43 和 31 / 31 帧，三阶段各 36 个样本，首次和复位的上传与 Windows 相同。两个独立示例、程序地图、ZIP 与 Studio full 也通过。宿主 glibc、llvmpipe 软件 Vulkan 与注入事件，不是 Linux 硬件或物理输入。证据 `build/devtools/r5/m4-linux-05/c7-*-42.log`。

后续：回到 [C5](../../docs/markdown.md) 的多行结构与超宽行预算，另计 Q1 到期能力的分包成本、C6 平台服务和 C7 获准 HTTPS 实测。当前 Windows WmiMonitorID 仍为 1 块活动屏。真实异 DPI 双向拖放、拔屏、独立 Linux、原生 macOS、物理输入及[其他验收项](task_plan.md)保持待测。未提交、未发布。

## 2026-12-22 · C5 结构编辑、宽行窗口和模型边界

- 第 44–48 轮[多行编辑](../../docs/markdown.md#多行列表与引用)与[超宽行窗口](../../docs/markdown.md#超宽行窗口)。预览 Ctrl+J / K 加缩进与引用，Shift 反向；Ctrl+Shift+T 批量反转。保留有向选区和原换行，修改范围最多 16 MiB，非法边界整批拒绝。宽行按字素显示原文、输入法上下文局部重定位；表格降级仍允许矩形操作，代码行推进注释状态。单次改前重画 40,321 / 38,851 µs，最长命令 32,781 / 32,784 B。另复现按下和释放命中不同、邻行不可见、长组合簇消失与缩进后改判为表头。原始记录 `build/devtools/r5/c5-markdownwide_line-44base.log`、`c5-markdownwide_-45red.log`、`c5-markdownblock_range_test-45red.log`。改前单样本，不推算提速比例。
- 第 49–50 轮加入 Studio 日期与笔记浮出后切栏撤销。Linux 对象审查发现无窗模型依赖前缀和切片对象，列表识别归回 document_blocks，邻近字素索引归回 editor_cursor；不扩大 SDK 白名单。去重并加强 SDK 归档反例，使原来超长的脚本恢复 125 行限制。Windows 和 Arch WSL2 Release 均通过 Markdown 30、Studio 6、独立头 5、结构 2。Windows Intel 150% DX12 / Vulkan、WSLg 100% X11 / Wayland 软件 Vulkan 均通过八帧反向选区、六帧宽行和既有表格、查找及高亮回放。Studio full 每端预热 5 对、测量 30 对，最终 1,286,720 点，70 次上传请求，Windows 164,277,120 B、WSL2 73,113,600 B，原文恢复。见 `c5-*-50.log` 和 `m4-linux-05/c5-*-50.log`。
- 第 51 轮每端 4 组 × 30 进程，最长命令均 3,840 B。WSL2 先测列表或表格时，末尾首次中文编辑后的布局与 PaintList 中位数分别为 39,345.5 / 39,279 µs；后测均低于 1 ms。预画单字自身约 42 ms，只转移开销，不默认预热。数据分列在 [CPU 对照](../../docs/markdown.md#超宽行窗口)，不当作设备时间。另修 [B2](../../docs/size-experiments.md#万块增量模型复测) 漏表格与 UTF-8 单元，五组逐项核对九个源文件。/O1 万块少 8,704 B，进程中位时间增加约 6.6%；不改默认。Python 体积和 SDK 样本 8 + 4 通过。
- 第 51、55 轮 [B4](../../docs/studio.md#markdown-多行编辑与超宽行) 共两次核对 11 个 PE 与 11 份 map。后者相对第 43 轮，仅 Markdown / Studio 分别多 13,312 / 12,800 B。第 52 轮独立 mcpp 工作区实链并运行[无窗 Markdown 与 notebook](../../docs/sdk-packaging.md#content-component-measurements)，MSVC /MT 与 GNU ld 各两份 map 只取 6 个 Markdown 模型对象；不是干净 SDK 安装、/MD 或发行验收。
- 第 53 轮新增 125 组相邻簇的窗口组合、分隔符两侧区域指示符与 ZWJ 测试。复现长组合簇之间的“海”在所有合法光标位置均不可见，以及单格选择拒绝、矩形选择却接受非法端点。窗口优先保留起点处的可容纳簇；字素扫描不能从被前文捕获的分隔符重启，步进另做边界保护。红测 `c5-markdownwide_navigation_test-53red.log`、`c5-markdowntable_range_test-53red.log`。Windows 重跑 30 + 6、结构、两种后端、无窗归档均通过。
- 第 54 轮修复 Wayland text-input-v3 周边文本出口。私有叶模块按 4,000 B、NUL、码点边界重新定位选择，保留原始 placement；不能完整传递选择时清空上下文。Windows 便携测试、两项结构和 IME 契约检查通过，未将便携测试写成 Linux 协议验证。
- 第 56 轮 [Q1 到期成本实验](../../docs/resources.md#到期功能的链接成本)：三项 EXE 的控制重链除时间戳外逐字节相等，单独归档定时对象未缩小；拒绝非零期限的实验版少 2,560–3,072 B，不等功能，不采用。
- 第 57、60 轮在 Arch WSL2 独立合成器复现并复测 [Wayland 协议出口](../../tests/platform/wayland_surrounding_wire_test.cpp)。旧版 `a\0海` 末端送出 1 字节却附 5/5（`m4-linux-05/c5-wire-red-57.log`），修复后送出 3 字节、3/3。9 组 text-input-v3 请求覆盖 4,000 字节反选、4,096 字节全选与 End、跨 NUL 等；便携边界测试、键盘、IME 与平台结构也通过。不是实物输入法验收。
- 第 58–60 轮修复示例只在 TestApp 有剪贴板的问题。新增[可选启动服务](../../include/cgpui/app/text_clipboard.hpp)，保留原 setup，首次使用才创建，同应用窗口共享，拒绝坏 UTF-8 和嵌入 NUL。DataGrid、两账本、日期、Markdown、PDF、Studio 显式启用，默认启动路径不变。两端检查工厂重入、失败、多窗和覆盖、独立头、注册及结构。
- 第 59–62 轮 [PDF 复制](../../docs/pdf.md#独立剪贴板验证)：mcpp 用独立 bin 而非自动发现；未授权时拒绝。WSLg 只读 X11 目录下自动分配显示号超时，改为显式独立号和抽象套接字，仍检查就绪、私有授权与对端 PID。私有 Xvfb 上 PDFium 反选，另一个 XCB 客户端读回 6 字节，未选中与清除后不改对方内容；4 次各 9 帧。未修改桌面剪贴板。
- 第 61 轮 [按需链接](../../docs/studio.md#按需接入文本剪贴板)：相对第 55 轮，11 个 PE 只有 5 个启用项增长 10,752–12,288 B，另 6 项大小不变且不保留服务符号。重链接、直接导入及 11 份 map 校验通过，两个账本不在此矩阵。
- 第 60–62 轮两端 Release Markdown 30/30、PDF 25/25、Studio 6/6，另过 8 个 size_workspace、4 个 SDK 内容和 16 个 SDK 头测试。Win32 Intel 150% DX12 / Vulkan、WSLg 100% X11 / Wayland llvmpipe 复测五项入口共 20 个首帧及 300 页 PDF 四条路径；WSLg 另复测 Markdown 及 Studio full，1,286,720 点、70 次上传、原文恢复。证据在 `build/devtools/r5/` 和其 `m4-linux-05/` 下。没有把注入输入或软件 Vulkan 记作物理设备结果。
- 第 63–66 轮 [Markdown 回调](../../docs/markdown.md#剪贴板回调与编辑目标)：Windows 首次失败在 `c5-markdownworkspace_clipboard_test-63red.log`，服务收到 one，编辑器却删除回调中新选的 two。新增 Editor 源码变更计数，真实焦点、同长重设、重做栈、预编辑、不同矩形、双窗和递归调用检查。Windows / WSL2 修复后通过。最初缺 ViewInputState 声明的编译问题已补直接头文件依赖。
- 第 64–68 轮 [图表批绘对照](../../docs/charts.md#边缘覆盖与分页存储)：旧版和候选各先预热，再固定逻辑 CPU 6 跑 12 对进程，两端各三组实验。第 65 轮端帽跳过无稳定收益，撤掉；第 67 轮同色掩码有收益但混色时分配翻倍，改成按实际混色像素分页。第 68 轮全景 CPU 重绘 P50 逐对变化中位数 Windows −19.6%、Arch WSL2 −10.7%，均 12/12 对下降。四类同几何分配请求字节少 34.6%–74.1%，三版两端 RGBA 签名逐组相同。各目录 `c3-pairs-{65,67,68}.json`、`c3-storage-{before-66,after-67,after-68}.log`。密集混色上限和上传量未降低，未把 CPU 探针当作显示延迟。
- 第 69–70 轮两端 Release 图表 11、地图 6、矢量 3、Markdown 31、Studio 6 和结构/头检查通过。增加跨页异色索引与重新初始化检查，覆盖测试 2/2。Win32 Intel DX12 / Vulkan、WSLg X11 / Wayland 软件 Vulkan 各过图表、离线地图、日夜矢量、Markdown、Studio full 共 24 次；日志前缀 `r2-`。图表各 10 帧 7 次上传，静帧不重传；Studio 各 1,286,720 点、70 次上传、还原原文。
- 第 70–73 轮[单行和批量剪贴板检查](../../docs/data-grid.md#剪贴板回调与编辑会话)：Arch WSL2 的查找框、日期、GridEditor 均先复现回调换选区时误删（`m4-linux-05/r1-*-70red.log`），Windows 的账本 TSV 原先仍按过期位置写入（`r1-data_gridledger_clipboard_test-72red.log`）。两端修复后过定向测试、日期和账本的布局切换、单格退出、右侧列重排，以及架构边界。
- 第 74、76 轮 Windows 与 Arch WSL2 Release 各通过日期 7、DataGrid 13、组合工作台 4、Studio 6、查找框剪贴板及结构和头检查。第 76 轮另过完整 Markdown 31 和 PDF 25。两轮均在 Win32 Intel DX12 / Vulkan、WSLg X11 / Wayland 软件 Vulkan 上复测日期、单账本、组合、Markdown、Studio full，每轮 20 次。第 76 轮 Studio 各 70 次上传、1,286,720 点、原文还原。日志 `r1-*-{74,76}.log`，注入输入不代替实物验收。
- 第 75–76 轮 [B4 链接](../../docs/studio.md#剪贴板重入与图表分页的链接成本)：11 项 PE 的 map 均曾保留线程局部指针，改用实例状态后全部消失。Dock 回到 2,119,680 B，日期相对第 75 轮再少 512 B。两次均过重链、直接导入与 map 哈希；相对第 61 轮有 5 项大小不变。头与库配套重编。
- 第 77 轮 [图表 CPU 配对工具](../../docs/charts.md#无窗成本配对工具)：两端各 7 个 Python 夹具通过，复核两端六份旧报告共 72 对的重绘摘要。Windows 两份静帧布局 P50 含零基线，不再省略零值计算变化率。各两对 `c3-replay-77.json` 只验工具，不作性能比较。

## 2026-12-22 · 长表单行编辑、原生传输与 DX12 图像快照

- 第 78、80、82 轮 [Markdown 长表](../../docs/markdown.md#长表正文的单行增量解析)：Windows 首次正文修改仍扫前一块和整表，`r1-markdowntable_incremental_test-78red.log`。复用完整解析的正文谓词，混合换行、首中末行、行尾无换行、重新分块、undo / redo 对照完整解析。Windows 与 Arch WSL2 Markdown 32/32、结构和四条原生窗口路径通过。两端各 8 对进程，十万行中部 x → 海的替换 P50 进程中位数由 4,081.95 → 15.1、1,801.31 → 14.65 µs。原始样本 `c5-table-pairs-82.json`，不含重画。
- 第 79、81 轮 [图表传输](../../docs/charts.md#原生窗口的图像上传核对)：两端各 12 项测试及结构通过，五模式、四条桌面路径，600 个计时帧的图像字节均与请求相符。全景、同图重传及历史强制重传各 30 帧，Windows 116,674,560 B，WSLg 软件 Vulkan 51,855,360 B。另跑独立图表读回，各 10 帧、7 次上传。原值 `c3-transfer-*-81.log`，没有当作输入到显示器的延迟。
- 第 79、81 轮 [DX12 图像快照](../../docs/dx12-backend.md#implemented-capabilities)：旧版二次复制触发 `r1-renderer-dx12dx12_image_retention_cache_test-79red.log`。帧内已拥有的紧密 RGBA 改为移交存储，外部借用、填充、多余尾字节或容量仍校验后复制。图像组 10/11、保留图像 5/5、纹理上传 9/9、上传诊断与设备恢复各 1/1、共享图像批次两后端各 3/3、结构通过。未减少整图上传。
- 第 81–83 轮未通过项：`dx12_image_batch_orphan_test` 两次 exit 2，创建渲染器前即无法观察到绿色背景。复跑时本地 WTS 前后为 unlocked，但屏幕 (72,96) 在 57 次窗口命中检查中均未命中测试进程，见 `p5-dx12-orphan-82.log`。未绕过背景检查。随后尝试原生配对时 WTS 报 locked，第 83 轮在启动前停止，不能用不同会话的单次短测声称加速。
- 第 84–85 轮 [查找框编辑会话](../../docs/markdown.md#剪贴板回调与编辑目标)：WSL2 的 `r1-search*-84red.log` 分别复现相同选区与字节重新初始化、Markdown 替换框和 PDF 查找框在剪贴板服务回调内关闭却仍写入。关闭时先取消尚未返回的操作，不等下一帧的焦点树更新。两端小字段、Markdown 32/32、PDF 25/25、Studio 6/6、独立头和结构通过。Win32 DX12 / Vulkan、WSLg X11 / Wayland 软件 Vulkan 均重跑 Markdown、300 页 PDF 和 Studio full，四次 Studio 各 70 次上传后还原原文，日志 `r1-*-85.log`。另过两端各 32 项图表、SDK 和体积 Python 夹具。
- 第 86–88 轮 [B4](../../docs/studio.md#图像快照与长表编辑的链接成本)：三个 11 项 Windows Release 对照均过重链接、直接导入与 map 哈希。第 87 轮私有缓存分左右值重载，代码段虽少 32–128 B，Studio 文件却多 512 B，未采用。第 88 轮 11 项文件大小和 CODE 长度恢复第 86 轮。相对第 76 轮增加 512–1,536 B，图像存储转交不是应用瘦身。

## 2026-12-22 · 字素索引、无窗 SDK 与图表性能配对

- 第 89–96 轮 [C5 / P2 长字素](../../docs/markdown.md#长字素的跳转与回访)。新测试先校正 CRLF 与指示符配对预期，旧版通过后才采基线。TextModel 与 Markdown 共用借用输入的正向步进，肤色、CRLF 留给编辑器。第 90 轮首跳扫描长组合簇在 Windows 反而变慢；改为单次解码，避免判断肤色时重复解码全部四字节字符。第 91 轮复现从未编过索引的中文前缀跳到远端大簇时仍反复扫描（`c5-extreme-91red.log`）；按有序跨界簇填补空段。两端各 8 对无窗 Release 进程，1 MiB 区域指示符跨窗口回访 P50 的进程中位数从 2,339.8 / 2,538.39 µs 降到 20.1 / 23.22 µs。首次与回访分列，不是常量时间保证。
- 第 97 轮 Windows 和 Arch WSL2 各过 Markdown 33、UI `text_` 过滤 18、Studio 6，另测独立头及结构。Win32 Intel 150% DX12 / Vulkan、WSLg X11 / Wayland 100% llvmpipe 的 Markdown 窗口与 Studio full 全过；超宽行 6 帧，Studio 1,286,720 点、70 次上传、原文恢复。均为程序输入与应用侧呈现证据，不代表无遮挡屏幕或物理输入。日志 `build/devtools/r5/c5-*-97.log` 和 `m4-linux-05/c5-*-97.log`。
- 第 96–99 轮 [B1](../../docs/sdk-packaging.md#content-component-measurements) 和 [B4](../../docs/studio.md#字素导航的链接成本)。原检查未拒绝 TextModel 导航对象（`c5-sdk-model-96red.log`）。两端分别重建五个归档，独立 mcpp 目录运行 Markdown 和 notebook；六个 Markdown 对象未变，UI 各只取 text_grapheme。第 98 轮缺 MSVC LIB，未生成 map；第 99 轮指定当前 x64 MSVC 与 Windows SDK 库后，11 个 PE 重链接、直接导入、map 哈希复核通过。相对第 88 轮，Markdown / Studio +1,024 / +1,536 B，非包体收益。
- 第 100 轮 [C3 原生传输配对](../../docs/charts.md#原生传输的前后版配对)。五模式共 600 帧及 72 对无窗记录离线复核。新增 Win32 进程前后会话和供电检查；夹具先复现锁定仍启动，实际本机预检 `locked` 后拒绝并确认未输出 JSON（`c3-session-100.log`）。两端图表 19 个夹具通过；Windows / WSL2 的 Phase G 通配夹具分别 196 / 193 项通过，Studio 各 127 项中跳过对端专用的 1 项。
- 第 101–104 轮 Windows 最初 15 个结构失败（`c5-architecture-101.log`）：根及 UI 清单分别 102 / 221 行。只按相邻项分组至 96 / 216 行，解析后的 TOML 序列化哈希逐份一致，未改预算。两端各过 302 个架构、112 个独立头、33 个 Markdown 用例。第 103 轮[修改后跳转](../../docs/markdown.md#修改后的首次跳转)两端各 8 对；五组 P50 均下降，但 WSL2 稀疏插入后 P95 仅 2/8 对下降。两端第 104 轮复跑普通、失效两种跳转和长表探针，分别 5、5、8 组正确性通过。

## 2026-12-22 · 长表正文结构和自适应重排

- 第 105–111 轮 [C5 / P2 插删行](../../docs/markdown.md#长表插行删行与撤销)：105 两端先复现普通插行重扫前块和整表，106 的第一版对行首插字仍回退（108 红测），107 WSL2 单行测量退化。改为一次行号查询并重验至越过接缝或抵达表尾。17,963 组区间与插入文本各双向对拍。两端第 111 轮用 105 / 110 的 Release 比较，插删行八组与撤销的 P50、P95 全部 8/8 对下降；单格变长不作同样结论。JSON 为 `build/devtools/r5/` 及 `m4-linux-05/` 的 `c5-{rows,table}-pairs-111.json`。
- 第 112–117 轮 [可见行重排](../../docs/markdown.md#编辑后的可见行重排)：万行自适应表修改一格原为 6 行 / 10 格，现为 1 行 / 2 格。116 两个红测验证纯源码页后列宽回缩、取消预编辑后草稿宽度滞留。修复后复核命中、选区、样式、撤销和相邻行复用。第 115 轮复核配对工具发现两个超长字素的 far 误取簇首；以实际跳转至第二簇末尾为准，修正夹具后复算两端第 96、103 轮各 8 对，原摘要一致。
- 第 114、118 轮 [B4](../../docs/studio.md#长表结构编辑的链接成本)：两轮各重链 11 个 PE，复核直接导入和 map 哈希，相对第 99 轮只有 Markdown / Studio 各增 1,536 / 1,024 B。不是瘦身。
- 第 119 轮 DX12 在第 2 步、Wayland 在第 7 步读取最后一次布局均得 0 行 / 0 格而失败。第 120 轮确认同一成功帧前有多次布局，保留失败日志。第 122 轮用测试视图累计所有布局，Win32 Intel 150% DX12 / Vulkan、WSLg X11 / Wayland 100% llvmpipe 的 10 帧重排分别经历 17 / 10 / 10 / 12 次布局，插行、键入、删行和三个逆操作每次 1 行 / 6 格，第四次撤销恢复全文。两端 30 轮标题操作也按总投影核对。Studio full 四次均为 1,286,720 点、70 次上传、恢复原文。日志 `c5-lab_*-{119,120,122}.log`。
- 第 117–122 轮 Windows / Arch WSL2 各过 35 个 Markdown、302 个架构、112 个独立头和 6 个 Studio；通配 Python 夹具分别 201 / 198 项，Studio 各 127 项中跳过 1 个对端特有项。计时为无窗模型成本，四条窗口路径为 T2，不合并签收。

## 2026-12-22 · 整列历史与大范围事务

- 第 123–125 轮两端先复现删列后开启围栏、整列和粘贴提升前一深层列表、插列超限仍成功。第 124 轮修复后两端分别过 Markdown 37、架构 302、Studio 6。新增列探针，取得 125 基线。
- 第 126 轮测试命令误用构建选项 `--release`，改为 `--profile release`。第 127 轮两端各 35 过 4 失败，记录于 `c5-markdown-127red.log`：删行合并 CR 与 LF、调整列对齐丢矩形、整批删除超出撤销预算、重扫表前一块。同轮 4,096 格混合指示符和 ZWJ 的单次复制 Windows / WSL2 分别 2,950 / 4,556 ms。改为按行顺序从已知边界检查后为 2.5 / 3.4 ms。单次压力复现，不作分位数结论。
- 第 128 轮 Windows 默认并发 MSVC C1060，保留失败日志。限制当前进程 `MCPP_JOBS=3` 后 129 通过，WSL2 128 通过。第 130 轮[整列与大范围事务](../../docs/markdown.md#整列与大范围事务)两端各 8 对独立进程，固定逻辑 CPU 6，万行与十万行的编辑、撤销、重做 P50 和 P95 均为 8/8 对下降。样本 `build/devtools/r5/` 及其 `m4-linux-05/` 下 `c5-columns-pairs-130.json`。
- 第 131–134 轮，两端各过 Markdown 40、架构 302、独立头 112、Studio 6；列编辑 7,200 组中 302 个按预期拒绝。Windows / Arch WSL2 通配夹具分别 202 / 199，Studio 各 127 中跳过对端专属 1 项。Win32 Intel 150% DX12 / Vulkan、WSLg 100% llvmpipe X11 / Wayland 验证对齐后的矩形和 18 帧长表编辑。8 个整列帧各重投影 19 行，8 步撤销、2 步重做后全文还原。Studio full 四次均为 1,286,720 点、70 次上传、恢复原文。第 133 轮 [B4](../../docs/studio.md#长表结构编辑的链接成本) 11 个 PE 重链接及 map 哈希通过，文件大小和直接导入相对 118 不变。

后续：长字素重建尾部、首次中文绘制、全景上传、未遮挡桌面 DX12 孤立帧及原生配对。WTS 仍为 locked，WmiMonitorID 一块活动屏，不补签异 DPI 双屏双向拖放、拔屏、独立 Linux、原生 macOS / Metal 或物理输入。其余[计划](task_plan.md)继续。未提交、未发布。

## 2026-12-22 · C5 短前缀编辑与长字素

- 第 135–142 轮[短前缀编辑与冷启动](../../docs/markdown.md#短前缀编辑与冷启动)：修改和历史回放只在前后两版都能证明行首 64 B 内的接缝是字素停点时才平移后缀索引。第 138 轮 Windows ZWJ 冷跳转、第 140 轮 WSL2 组合簇冷跳转反而变慢。共享步进改为逐级解码，补测 1,112,064 个合法 Unicode 标量与畸形输入。
- 第 142 轮用 135 / 141 的 Release，Windows 和 Arch WSL2 各固定逻辑 CPU 6、每模式 8 对独立进程。区域指示符行首插入后远端跳转 P95 的进程中位数分别从 1,643.60 / 2,241.97 µs 降至 18.70 / 28.84 µs。不含编辑、索引平移和绘制。WSL2 中文冷跳转及未修改回访 P95 各只有 3/8 对下降。记录在 `build/devtools/r5/` 与其 `m4-linux-05/` 下的 `c5-{cold,rebase}-pairs-142.json`。
- 第 143 轮两端各过 Markdown 42、UI 文字 18、架构 302、独立头 112、Studio 6；Win32 DX12 / Vulkan 和 WSLg X11 / Wayland 的 Markdown 与 Studio full 通过。第 146 轮 `c5-check-146red.log` 复现倒置范围误判，补足越界保护后两端 Markdown 各 42 项通过。
- 第 144 轮[无窗 SDK](../../docs/sdk-packaging.md#content-component-measurements) 的 Markdown / Notebook 仍各取 8 / 20 个归档成员。第 145 轮 [B4](../../docs/studio.md#字素导航的链接成本) 重链 11 个 PE，核对直接导入与 map 哈希。相对 133，Markdown / Studio 各 +1,536 / +2,048 B，图表、日期、PDF 和地图各 +512 B，其余不变。

## 2026-12-22 · C3 全景分条上传与对照

- 第 147–153 轮[分条上传](../../docs/charts.md#全景曲线的分条上传)默认关闭，整图仍需栅格化；打包一圈相邻像素，含填充节省不足 25% 则回退。第 150、152 轮两端分别复现无效布局后恢复不重传、175% 相邻边坐标不一致。恢复时重发缓存，按设备端点反算宽度，仍不吻合就用原图。
- 第 153 轮 Win32 Intel 150% DX12 / Vulkan、WSLg 100% llvmpipe X11 / Wayland 各 6 模式，共 720 个计时帧。全景 30 帧图像字节分别 116,674,560 → 46,420,480、51,855,360 → 22,844,416，图像命令由每帧 1 条增至 13 / 9 条。另各 256 帧、6 张读回票据，切换与恢复的完整绘图区 RGBA 差异均为 0，追加改变 76,393 / 36,408 个像素。日志 `c3-*-153.log`，不是物理链路或总线流量。
- 第 151 轮 Wayland 进程间命令数变化，[同程序配对](../../docs/charts.md#同一程序的分条与整图配对)拒绝写报告。传输视图隔离偶发指针输入，保留严格校验与独立交互测试。第 154 轮 X11 / Wayland 各 12 对，更新至成功帧 P50 逐对变化中位数 −11.15% / −9.00%，Paint P50 均增加，Wayland P95 仅 6/12 对下降。见 `m4-linux-05/c3-packing-{x11,wayland}-154.json`。Windows 预检 `locked`，未启动配对。
- 第 153–155 轮两端各过图表 14、架构 302、独立头 112、Studio 6。Windows / WSL2 通配 Python 夹具 208 / 205 项通过，Studio 各 127 项中跳过 1 个对端专属项。第 149、156 轮各核对 11 个 PE 重链接、直接导入及 map 哈希，均无 `compact_upload.obj` 或 `StripAtlas`。相对 145，只有图表 +512 B，Studio 仍为 3,084,800 B。
- 第 157 轮重链无窗 Markdown / Notebook，仍各 8 / 20 个成员；MSVC /MT 为 249,856 / 307,200 B，Arch WSL2 GCC 为 1,558,144 / 1,625,712 B。见 `c5-headless-157/report.json` 和 `m4-linux-05/c3-headless-157.json`。四条窗口路径的 Studio full 均为 1,286,720 点、70 次整图上传、恢复原文。未将软件 Vulkan、程序输入或本地链接当作独立 Linux 硬件、物理设备或正式发行验收。

## 2026-12-22 · C3 / C5 同帧提交、驱逐与 P5 配对

- 第 158–163 轮，[Studio](../../docs/studio.md#分条上传与同帧校验) 的 Ctrl+8 增加可选 compact。先复现长时间隐藏后未重传；另用严格提交检查发现每帧计划多 10 条命令，来自双栏各 5 个空行。第 162 轮独立复现空文本，保留行高、选区和光标，只跳过无字形的命令。第 163 轮 Win32 DX12 和 WSLg X11 通过，未放宽渲染器工作量相等检查。
- 第 164 轮 Win32 Intel 150% DX12 / Vulkan、Arch WSL2 WSLg 100% llvmpipe X11 / Wayland 各 4 模式 × 4 轮，64 个进程全部逐字节恢复万块文档。静态和历史组无新增上传；两全景组各上传 70 次，图像字节 Windows 减少 53.41%，WSLg 减少 47.89%。见 `c3-stream-路径-164.json`。仅为注入式工作量核对。
- 第 166 轮解锁后首次通过 DX12 孤立帧弹窗，第 172 轮重编 [DX12 图像组](../../docs/dx12-backend.md#image-snapshot-follow-up-2026-12-22) 11/11。另跑 [Windows 整图 / 分条配对](../../docs/charts.md#同一程序的分条与整图配对)，两后端各 12 对，成功帧 P50 逐对变化中位数 −10.10% / −7.99%，Paint 开销均上升。
- 第 166 轮历史二进制命令数 96 / 103 不一致，拒绝出具报告。第 169 轮诊断重编缺 Windows SDK 头；第 170 轮补开发者环境，以[同版强制复制和转交](../../docs/charts.md#dx12-快照所有权配对)隔离 DX12 快照成本。重发、全景各 12/12 对准备 P50 下降，图像字节未减少。第 166、170 轮 Windows 共 60 对、3,600 帧、197 项配对摘要独立复算一致。全景 P95 仅 6/12 对下降，未将变化外推到物理端到端。
- 第 165 轮首次中断夹具触发 TestApp 同步重绘。第 167、168 轮两端复现 61 + 61 隐藏帧间只布局一次导致漏传；[以绘制而非布局为准](../../examples/studio/paint.cpp)。第 167 轮另复现 175% 最末条右边不齐，169 按整图设备边界修正。165、169、171 两端各过 Markdown 42、图表 14、Studio 6、结构 302、独立头 112；通配 Python 夹具 Windows / WSL2 各 209 / 206，Studio 128 中各跳过 1 项。
- 第 173 轮 Windows 单参数探针的 PowerShell 参数拆分有误；174 以数组重跑。两轮合计四条路径均通过 256 帧读回、普通拾取、全景/分条传输、Markdown 长表 18 帧和 Studio 四组回归。第 175 轮 [11 个 Release PE](../../docs/studio.md#分条上传的链接成本) 重链接、直接导入和 map 哈希通过。较 156 只有 Studio +512 B 至 3,085,312 B，均未保留分条打包器。

## 2026-12-22 · SVG 归档与 C5 长行编辑

- 第 176 轮 [Windows 原生 SVG 归档对照](../../docs/size-experiments.md#windows-解锁后完整样本)：本地解锁、交流供电，Intel DX12 / Vulkan 两种负载各 30 对启动、5 对稳态。复核 24 张完整读回和 48,000 帧。位图程序 −36 KiB，实际使用 SVG 的程序 +1 KiB；Vulkan SVG 的 Paint / 提交 P95 逐对变化中位数 +15.38% / +5.56%，触发复核，不改默认。见 `svg-native-176/report.json`。
- 第 177–179 轮 [含编辑的长行跳转](../../docs/markdown.md#含编辑的长行跳转)：新增 `--transactions`，计入行首插入或撤销及索引维护。块解析复用物理行索引，不再逐字节重找换行。两端五类长行插入至选择、撤销至选择的 P95 均 8/8 对下降，但 Windows 十万行表中部变长替换与撤销 P95 的进程中位数从 16.40 / 119.15 增至 16.70 / 122.15 µs。见 `c5-{transactions,table,rows}-pairs-179.json`。
- 第 180–182 轮选中和单步移动在能证明字素停点时跳过窗口构建，补逐字节冷选择及双向移动对照。与第 178 轮相比，Windows ZWJ 撤销至选择、WSL2 组合簇插入至选择 P95 分别仅 1/8、3/8 对下降。两端各过 Markdown 43、架构 302、Studio 6、独立头 112。
- 第 183 轮直接对照 177 / 180，Windows 和 Arch WSL2 各固定逻辑 CPU 6、每模式 8 对 Release 进程。五组插入至选择、撤销至选择 P95 全部 8/8 对下降；中文插入至选择的进程中位数分别为 379.45 → 206.05、564.30 → 29.59 µs。区域指示符冷选择 P95 仅 3/8、4/8 对下降。计时止于选择，长组合簇前驱扫描可能延后至首次方向移动。见 `build/devtools/r5/` 及其 `m4-linux-05/` 下的 `c5-{transactions,cursor}-pairs-183.json`。
- 第 184 轮 Win32 Intel DX12 / Vulkan 与 WSLg llvmpipe X11 / Wayland 各过 Markdown 长表 18 帧（8 步撤销、2 步重做、全文还原）及 Studio 四模式。日志 `c5-路径-markdown-184.log`、`c3-stream-路径-184.json`。均为程序注入的 T2 窗口回归，不是物理输入或独立 Linux 硬件验证。

## 2026-12-22 · C5 首次移动、退格与代码围栏

- 第 185 轮[无窗 SDK](../../docs/sdk-packaging.md#content-component-measurements) 重链 Markdown / Notebook，较 157 仍为 8 / 20 个成员，MSVC 各 −512 / 0 B，Arch WSL2 GCC 各 −4,344 B。第 186 轮 `c3-map-186red.log` 复现默认程序误留分条打包器未报错；[检查对象及代码、数据符号](../../docs/studio.md#分条上传的链接成本)后，第 170 轮显式启用的 move map 按预期被拒。第 187 轮默认 11 项通过，较 175 仅 Markdown / Studio 各 −1,024 / −1,536 B。第 188 轮两端架构各 302 通过。
- 第 189–191 轮[首次移动与退格](../../docs/markdown.md#跳转后首次移动与退格)：`--actions` 从选择前计时，退格另起编辑器。拆出行索引，失效时只保留严格早于接缝的前缀，向前探测可证起点，按移动方向复用窗口端点。189 → 190 的 Windows 区域指示符选择至左移 P95 反而 1,512.90 → 1,672.95 µs，0/8 对下降。
- 第 192–193 轮在已知停点且连续三个区域指示符时直接跨过前两个。189 → 192 两端各 8 对 Release 进程，区域指示符、组合簇、ZWJ 的首次左移、左右回位、退格 P95 均 8/8 对下降。区域指示符选择至退格的进程中位数 Windows 3,533.80 → 510.95、WSL2 4,421.79 → 360.77 µs；ZWJ 插入至选择则各仅 3/8 对下降。两端各过 Markdown 43、架构 302、独立头 112、Studio 6。见 `c5-actions-pairs-191.json` 和 `c5-{actions,cursor,transactions}-pairs-193.json`，不含绘制。
- 第 194 轮 11 项 PE 大小较 187 未变。第 190 轮 SDK 夹具先拒绝新对象，第 195 轮重链核实两端都只增 `cgpui_markdown:line_index`，共 9 / 21 个成员；MSVC 249,344 / 307,200 B，GCC 1,558,024 / 1,625,584 B。
- 第 196 轮 Windows `c5-fence-red-196.log` 复现反向选区未包围栏。第 197 轮加入[整行包裹与解包](../../src/markdown/editor_fence.cpp)，第 200 轮改为单次遍历涉及的块，修正解包时选区末端的换行。两轮两端各过 Markdown 45、架构 302、Studio 6，197 另过独立头 112。第 188、198 轮通配 Python 夹具 Windows / WSL2 各过 209 / 206，Studio 129 中各跳过 1 项。
- 第 199、201 轮 Win32 Intel DX12 / Vulkan、WSLg llvmpipe X11 / Wayland 各过 10 帧围栏（反向选区、双栏投影、尾块稳定、撤销 3 次、重做 1 次、全文还原）和 18 帧长表。201 另过 Studio 四模式。见 `c5-路径-markdown-{199,201}.log` 与 `c3-stream-路径-201.json`。均为 T2 程序注入；初版 Ctrl+Shift+M 与 Dock 冲突，未通过组合快捷键验收，改键后另测。
- 第 202 轮两端无窗消费者大小和成员与 195 一致。第 203 轮相对 194 仅 Markdown / Studio 各 +2,048 / +2,560 B。187、194、203 三轮各核对 11 个 Windows Release PE 重链接、直接导入和 map 哈希，直接导入均未变。见 `r2-studio-linked-轮次.json`；不代表发行包大小。

## 2026-12-22 · C5 快捷键、超宽行和字体快照

- 第 204–205 轮建立超宽行配对基线。围栏改用 Ctrl+Shift+G；[Studio 浮窗回归](../../tests/studio/journal_test.cpp)核对反向选区、撤销，随后 Ctrl+Shift+M 仍移动标签并保留重做。Windows / Arch WSL2 各过 Markdown 45、Studio 6、架构 302。
- 第 207 轮结构测试先报缺失[独立 Linux 字体快照](../../src/renderer/text/text_font_file_linux.cpp)，实现按文件长度一次读取并交由 HarfBuzz 只读持有。第 208–212 轮区分首次中文和预画、先测和后测；208 的 WSL2 预画后先测列表、表格编辑总耗时均仅 1/30 对下降。第 213 轮 WSL2 复现双栏静帧整形查找超过 2 次，复用[超宽片段首尾几何](../../src/markdown/workspace_projection.cpp)后两端各过 Markdown 46、架构 302。
- 第 214、216 轮同一对程序在 `/mnt/d` 和 Linux 本地的先测列表插入中位数分别为 3 → 203.5、3.5 → 3 µs，分开记录。第 215 轮 Windows 未复现、216 轮 WSL2 复现切换整形后端时缓存不一致（退出 218），217 按请求后端区分后通过。第 218 轮复现单向长行方向段预留过多（退出 6）。改为按需增长，另验 512 个交替方向段；字形与字素一一对应时直接取宽，否则单趟合并字形簇。
- 第 218–220 轮 WSL2 每组测 12 对。第 221 轮与 205 [同口径对照](../../docs/markdown.md#首次中文绘制与编辑总耗时)，两端各 4 组 × 30 对独立进程。Windows 编辑总耗时八项 P50 / P95 均下降；WSL2 首次插入并绘制中文的列表 / 表格 P50 从 42,012.5 / 41,448.5 降到 7,539.5 / 7,553 µs，另六项 P50 均上升。见两端 `c5-wide-pairs-221.json`。宿主有并行构建，不作性能门槛；不含 GPU 和呈现。
- 第 222 轮两端 `mcpp test` 拒绝 `-j`，223 重跑各过 Markdown 46、Studio 6、架构 302、独立头 112、文本定向 9，WSL2 另过字体快照。224 通配 Python 夹具各过 213 / 210，Studio 129 中各跳过 1 项。
- 第 206、225 轮 Win32 Intel 150% DX12 / Vulkan 和 WSLg llvmpipe 100% X11 / Wayland 均过改键后围栏 10 帧、超宽行 6 帧、长表 18 帧。225 另过四条路径 Studio 四模式、Windows 双后端文字像素读回。见 `c5-路径-markdown-{206,225}.log`、`c3-stream-路径-225.json` 与 `c5-text-pixel-225.log`。窗口探针为 T2 注入，不是物理输入或独立 Linux 硬件验收。
- 第 226 轮缺少 MSVC x64 链接环境，227 重跑核对 11 个 Windows Release PE 和 map 哈希。相对 203，空窗 −1,024 B，Markdown / Studio 各 +3,584 B，其余各 +512 或 +1,024 B，直接导入均不变。见 `r2-studio-linked-227.json`；仅为本地清点，不将全部变化归因于文本优化。

## 2026-12-22 · C5 万块文件往返、链接和图片

- 第 228–229 轮[独立文件往返](../../docs/markdown.md#万块文档文件往返)：万块混合换行文件中反选中文、ZWJ emoji 和阿拉伯文，编辑、跨段围栏、切栏、撤销两次、另存、重做并拒绝覆盖，逐帧与全量解析对拍，重新打开副本。两端 TestApp、结构测试及四条 T2 窗口路径 11 帧通过。
- 第 230 轮 Windows `c5-markdown-destination_workspace_test-230red.log` 复现未选中嵌套括号地址。231 两端过 Markdown 48、Studio 6、结构与独立头定向各 1，232 四条路径各过地址编辑 12 帧和文件往返 11 帧。只切换选区和替换，不加载 URL。
- 第 233 轮两端过 Markdown 48、Studio 6、独立头 112，架构均 301/302；234 两端 SDK 夹具各 4 通过，235 Windows 定向再现 126 行超过 125 上限。236 将[对象成员检查](../../tests/ci/sdk_content_members_fixture_test.py)与目标顺序、清单拆开并登记 CI，未放宽上限，两端架构各 302、SDK Python 各 66 通过。
- 第 237 轮 Windows 复现 `[A](u)[B](v)` 仅拖选 A 却选中源码 1..7、标签快捷键不生效。238 两端 Markdown 50、架构 302 通过，239 四条路径过标签 10 帧、地址 12 帧、文件往返 11 帧、长表 18 帧。240 扩展反例复现拖选链接前的 go 吞掉左括号；241 两端各过 Markdown 50、Studio 6、独立头 112、架构 302。
- 第 242 轮 Windows 复现选到图片前缀把 `go![alt](img)` 改成 `Xalt](img)`。243 [按左右端点判定拖选](../../src/markdown/preview_hit.cpp)，不切开两个不同目标，补[跨行、转义和混合样式反例](../../tests/markdown/label_pointer_test.cpp)。244 两端各过 Markdown 50、Studio 6、独立头 112、架构 302。245 通配 Python 夹具各过 213 / 210，WSL2 同步新版对象检查后 248 再过该夹具。
- 第 246 轮 Win32 Intel 150% DX12 / Vulkan、WSLg 100% llvmpipe X11 / Wayland 各过标签、地址、长表、文件往返和 Studio 四模式。见两端 `c5-路径-{markdown,roundtrip}-246.log`、`c3-stream-路径-246.json`。程序注入和 TestApp 不代表物理输入、真实 IME、读屏或独立 Linux。WMI 仍只报告一台活动显示器，双屏与拔屏未验。
- 第 247 轮 [11 项 PE](../../docs/studio.md#链接与图片编辑的成本)核对重链接、map 哈希和直接导入，较 227 仅 Markdown +4,096 B、Studio +3,072 B。248 [无窗归档](../../docs/sdk-packaging.md#content-component-measurements)两端各 9 / 21 个成员，程序大小与 202 一致，预览命中、拖选和地址对象均未进入。不代替正式 SDK 发行。

## 2026-12-22 · H4/H6 重建、迁移和交接

- 249 Windows / Arch WSL2 各过 7 个预览测试。250 DX12 / X11 双窗分别经两次切换，初版仅重读两棵树。251 临时工作区实改头和入口，步长 50 → 5 → 50，但 v2 再导出仍为 v1。252 Windows `h4-rebuild-252red.log` 记录降级未拒绝和两处缺失的切换检查。
- 253 [交接](../../examples/inspector/preview_handoff.cpp)由旧进程 UI 线程同时核对两窗已呈现帧、模型、编辑次数和焦点后暂停编辑，启用失败则恢复。候选按照实际解析版本回执。两端各过预览 8、Component Lab 2。254 四条 T2 均过同版、升级、v2 同版和八类失败，255 再验临时工作区，已导出 v2。256 两端各过架构 303、DevTools 28、独立头 112。
- 257 收紧[八类失败的确切原因](../../tests/ci/preview_rebuild_probe.py)并分记墙钟，Win32 Intel DX12 / Vulkan 和 WSLg llvmpipe X11 / Wayland 均通过；258 通配 Python 夹具 Windows 245、WSL2 242 通过。259 两端分别在 DX12、X11 复用 1,283 / 1,158 个对象，以临时入口和头文件验证实际编译失败、旧 PID 交互、成功修复重启及再改源码。见两端 `h4-路径-257.log`、`h4-change-259.log` 和[测量口径](../../docs/rebuild-progress.md#实测与开销)。
- 260 四条路径回归普通 CG1 默认和允许读回两种权限，架构各 303 通过。261 核对 [11 个常规程序](../../docs/rebuild-progress.md#分包检查) Windows Release 重链与 map 哈希，较 247 大小、直接导入均无变化，无重建监督入口。不是任意函数替换、原地迁移或物理输入测试。

## 2026-12-22 · I5 本地只读检查

- 262 两端各通过 2 个[授权与窗口重建测试](../../tests/devtools/inspection_generation_test.cpp)及独立头定向。263 构建独立示例与探针，264 Win32 DX12 / Vulkan、WSLg X11 通过拒绝、仅统计和树三组，Wayland 停在拒绝用例。265 复现 step 0、未呈现提示；266 由目标首次成功帧显式请求辅助窗绘制，Wayland 三组通过。
- 267 X11 / Wayland 通过四模式，包括停掉测试轮询后 30 秒自动到期；DX12 拒绝用例停在 step 1、面板 idle。268 等待目标成功帧后在四条路径各过四种模式，过期复核在 30,554–30,606 ms。273 四条路径各 15 个短会话通过，Windows 两后端各出现一次工具窗已就绪但目标尚未就绪。见[复核与边界](../../docs/local-inspection.md#验证与成本)。
- 269 两端各过 DevTools 30；架构均 303/304，新守卫把 `WindowRuntimeId` 误认作运行时依赖。270 精确限制头、对象指针、引用和静态调用后，两端各过架构 304、独立头 113。275 通配 Python 夹具 Windows 245、WSL2 242 通过。
- 271 临时工作区首次链接缺少系统剪贴板、字体等依赖。272 补齐系统库后，用同六份静态库比较只差授权调用的两次编译，MSVC +4,096 B、GCC +5,416 B。274 校验 11 个 PE 重链、直接导入和 map 哈希，大小与 261 相同，无授权会话符号。见 `i5-sdk-272.log` 和 `r2-studio-linked-274.json`。WMI 仍只报告一台活动显示器，不关闭双屏或拔屏验收。
- 276 Windows [面板指令回归](../../tests/devtools/inspection_panel_test.cpp)复现 350×360 仍显示不可用的 Enter（退出 6）。277 统一已呈现提示、当前视口和绘制尺寸判定，并检查仅统计和失效状态即使收到旧树也不绘制。Windows 和 Arch WSL2 两端各通过 DevTools 31、架构 304、独立头 113。278 四组再过拒绝、仅统计、树与统计和 30 秒空闲过期共 16 次，终态复核 30,548–30,596 ms，退出后无本次预览进程。见 `i5-路径-278.log`。所有输入仍为注入。

## 2026-12-22 · C8-B 倍速、字幕和全屏

- 279 Windows 先复现未提供禁用的速度控件。280–282 跑通[倍速及 SRT](../../docs/media.md#倍速字幕和全屏)、端点和控件。283 用信号量冻结旧倍率请求后撤回，确认仍错误进入 failed。284 同步发布请求与确认状态，区分设备故障与过期拒绝，Windows 媒体 8 项通过。例程及 Studio 暂停时等工作线程确认，之后停止刷新。
- 285–288 新增[字幕读回](../../tests/media_player/native_captions.cpp)，四组各 7 次窗口读回。有一轮 WSL 调用在同步前退出，287 以 wsl -e 重跑。289、297 两轮 11 个 PE map 重链、直接导入和哈希对照，较 274 仅播放器 +31,232 B、Studio +7,680 B。296 先复现未阻止解析器进入 Studio 的错误，297 在 [B4](../../scripts/ci/size_tools/studio_maps.py) 明确只允许独立播放器保留 SRT 解析器。
- 290–291 Win32 Intel DX12 / Vulkan 和 WSLg X11 llvmpipe 全屏往返通过，Wayland 进入超时。292 实际收到 2560×1600 configure，293 独立合成器用例退出 15。294 补发重绘后进入成功，恢复时收到 0×0 configure。295 再复现未恢复原尺寸（退出 18），296 [按已确认状态恢复普通窗口逻辑尺寸](../../src/platform/linux/wayland_window_state.cpp)并重测通过。298 四组各验证 7 次窗口及 1 次全屏字幕读回、恢复尺寸和代际，4 次上传。Linux 只用合成静帧。见两端 c8-captions-路径-298.log、WSL2 的 c8-wayland-debug-{292,294}.log 和 c8-configure-轮次.log。
- 292 Windows 以静音默认端点通过 100 次逐次等待的 seek、100 次独立开关，五组变速 P95 应用时钟差 20.02–35.02 ms。293 原生最小化和关闭双后端通过；294 CLI 在两后端各开 WAV、AVI + SRT 进入暂停首帧，另拒绝三类坏文件。292、297、299 两端各过媒体 8、播放器 7、Studio 6、架构 304、独立头 114。WSL2 其中 5 个 Windows 专属程序走跳过分支，另过 Wayland 45。299 Studio 夹具两端各 130 项，均跳过 1 项，另验暂停中变速保持静音和停靠转移。WMI 仍只报告一台活动显示器；无物理输入、拔屏、声学测量或独立 Linux / macOS 签收。

## 2026-12-22 · C8-B Linux 播放、输出恢复与刷新

- 300–317 接入[本地 AVI、音频读取与输出](../../docs/media.md#linux-本地播放)。312 在 WSLg 两路径以实际 AVI 复测字幕、全屏和 Studio 开关音频模式，313 Arch WSL2 顺播 WAV / FLAC / AVI。310 长测因无进展失败，313 第 11 分钟墙钟已多 101 秒，未走完；两轮都不算通过。
- 318、325 同进程采集[私有区域高点](../../docs/media.md#高点复现与驻留帧对照)，325 在 32,133,120 B 干预后降至 4,079,616 B。335 另验四个独立进程各 100 次，五帧驻留对照及释放后弱引用。见 `c8-regions-分组-轮次.log`。不能按区域推断分配栈。
- 319–326 增加[手动重开输出](../../src/media/session_output.cpp)、保留解码器、控制与代际隔离、UI 重试、非对齐尾样本和音画不同长度。326 在仅此进程拒绝两次服务连接后恢复真实默认输出，提交 9,600 帧，消费 0，非物理热拔。
- 328–329 Windows 分别复现 40 ms 视频结束后仍残留、错误 PCM 声道掩码被接收。332 暂停中挂起增益复现计时器丢失。333 两端通过修复。337 CLI 两组均遇到服务失效；338 常规样本成功、延迟首帧单独超时。340、344 私有 X11 两组均成功，带声窗口各过三次。
- 339 单列 PulseAudio 欠载，故意延迟 200 ms 实测一次；六秒 FLAC 客户端队列未空也观察到一次。342 先复现暂停增益与 Studio 固定画面仍请求重画，343 [窗口共用变化检测](../../src/media/player/refresh.cpp)后 Windows / Arch WSL2 各过媒体 13、播放器 13、Studio 6、架构 305、独立头 117（含非本平台和开关跳过分支）。两端各实测 100 次定位，Windows 1,555 ms、WSL2 416 ms。见 `c8-{linux-}套件-343.log`。
- 340–345 [减少重画](../../docs/media.md#按变化刷新)前后私有 X11 及 Win32 双后端对照，345 两后端另过 Studio 及全屏字幕。319、347 各复核 11 个 PE 重链接、直接导入和 map 哈希，347 相对 297 仅播放器 +2,560 B、Studio +3,072 B。
- WSLg llvmpipe X11、Wayland 348 / 349 分别过全屏字幕与 Studio；独立顺播 328 X11 曾通过，346、348 仍报不可用。330 单独 pacat 全零六秒音频五次通过，334 外部 vkcube + pacat 两路径均超时。保留[桌面并发未通过](../../docs/media.md#linux-播放记录)，不把 Xvfb 或外部复现视为真实桌面验收。WMI 仍只报告一台活动显示器。

## 2026-12-22 · C8-B 输出选择与虚拟设备移除

- 350 Arch WSL2 默认 RDPSink [30 分钟长播失败](../../docs/media.md#30-分钟连续时间码)。与 Windows 同一文件，长播二进制 SHA-256 `8004c357de58f9c72bc4c71ec6d455e54697681b3f1365ea58bce39b1b59de58`。22 分钟处 P95 38,854 µs；位置 1,325,988,854 µs 后停止推进，输出端累计 32 次欠载、客户端 0 次、退出 1。结束段与 368 Windows 端点及窗口运行重叠，不从时间相关性判断根因。工作线程退出，末帧释放。
- 351–354 先复现撤销播放时漏掉 Start 回执、纯音频启用字幕沿用 50 ms 定时器漏掉短 cue。修复[控制回执与轮询](../../docs/media.md#按变化刷新)后两个定向测试各额外运行 18 次。
- 355–359 [本程序大分配探针](../../docs/media.md#本程序的大额分配)：355 遇到 Windows SDK 的 small 宏，356 改名后过跨线程和边界自测。357 两种计数 × 两种状态，358 复建 map 核对仅时间戳不同，359 普通会话对照。全部 600 次末帧释放，未复现 32 MB 高点，未归因系统内部堆。
- 360–368 [选择设备](../../docs/media.md#指定音频输出)：两端定向打开、拒绝无效 ID、播放中切换、暂停切回、工厂过期隔离及 TestApp 三种输入路径。363 MSVC 拒绝隐式捕获，365 显式捕获后通过。368 Intel DX12 / Vulkan 各过带设备选择的 AVI、WAV + SRT 启动、原生窗口最小化及关闭、字幕全屏和 Studio。
- 361、367 离线 CI 检查通过；371 显式授权但缺样本的字幕探针返回 2。第 370 轮 Windows 11 份 PE 重链、直接导入与 map 哈希通过。371 在未开段回收的 Linux Studio ELF 检出未使用的枚举入口；376 [拆包后复验](../../docs/media.md#设备选择的链接成本)，Studio 减少 8,808 B，独立播放器增加 48 B。
- 372 仅在 WSL 专用工作区解包 Arch PulseAudio 和必要依赖，按本地发行版数据库校验哈希，未安装或重配系统服务。374 缺模块目录运行时搜索路径，375 补齐后通过。377 重新创建独立服务五次，[虚拟输出](../../scripts/ci/media_routing.py)均实测 A → B → 移除 B → 重试失败 → A 暂停恢复 → 主动播放 → 关闭。381 另验暂停时移除 B，下一次播放报错且位置未推进，两个模式均通过。非实体设备热拔。
- 373 Xvfb + 默认音频三次通过。379 WSLg X11 和 Wayland + 独立 null sink 各过两次；380 换回默认音频，X11 消费 63,020 帧后失败，Wayland 在首帧准备阶段失败。见 `c8-{window-private-路径-序号-379,native-路径-380}.log`，不是硬件签收。
- 376 / 377 两端三个打包结构测试发现 CI 工作流 152 行超过 150 行约束，保留两条独立命令并压缩到 150 行，378 两端各 305 项通过。Windows 381、Arch WSL2 377–382 Release 各通过媒体 14、播放器 16、Studio 6、架构 305、单头 117（含平台与开关跳过分支）。Windows / WSL2 默认音频逐次定位 100 次为 1,561 / 418 ms。382 离线 CI 脚本通过。Windows 376 Python 媒体 12 项通过、Studio 133 项中 132 通过 1 跳过。宿主 WMI 仍仅一台活动显示器，双屏与拔屏未签收。

## 2026-12-22 · C8-B 设备通知与播放停顿

- 383 WSLg 默认端点 [30 分钟长播再次失败](../../docs/media.md#30-分钟连续时间码)。没有其他音频和窗口探针并行，仍在媒体位置 1,149,034,895 µs 报设备不可用，落后墙钟 232.72 秒，输出欠载 1,776 次。未用时钟代替设备进度。
- 384–389 一次性 [I/O 记录回收](../../docs/runtime-lifecycle.md#async-resource-retirement)、[输出变化通知](../../docs/media.md#设备变化通知)及暂停刷新。384 记录回收、386 列表刷新、387 Studio 结构检查曾失败，后续回归通过。388 两端各验 11 个[消费者](../../docs/media.md#设备选择的链接成本)，只有播放器保留监听。
- 391 私有 PulseAudio 启动失败；392、394 独立服务复测移除、同 ID 恢复、断服，Windows / WSLg 实际服务另验订阅、打断和注销，未做实体热拔。394–395 Win32 双后端及 WSLg X11 / Wayland 各验 AVI、WAV 的选择栏启动。392 / 394 两端播放器各 19 项通过，含平台分支跳过。
- 396–397 [6 秒并发短测](../../docs/media.md#短样本与其他进程同时绘制)遇到 WSLg 默认输出 Wayland 超时、XCB 设备不可用；独立 null sink 两组均通过。未确定服务内部根因。398 两端各过异步 14、唤醒 3、调度 1、架构 305 项。

## 2026-12-22 · C9-B 静态节点、资源压力与多窗调度

- 399–410 [嵌套变换与镜像](../../docs/scene3d.md#静态节点变换)、三类纹理寿命审计、DX12 同尺寸复用。402 / 404 同负载 16 批加预热，图集创建 1,088 → 289，未见耗时收益。408–409 DX12 图集恢复测试失败，410、452 通过。
- 411–421 [X11 连续帧栈溢出](../../docs/scene3d.md#离屏资源压力)缩至 2 MiB 栈复现。续帧改交事件循环后低栈过 32 批；406 / 419 / 421 Windows Intel DX12、Vulkan 与 Arch WSL2 X11、Wayland 软件 Vulkan 各过 128 批加预热（10,320 个场景帧、513 个无场景帧），颜色、深度和图集创建与退役配对。
- 419 X11 嵌套模型阶段 4 失败，补诊断后三组共 224 次通过；423 Wayland 独立换图连续十次准入超时，434 [新旧探针](../../docs/scene3d.md#失败记录与直接帧准入)各十次通过。两项均未证实原故障已经消除。
- 428–440 四条路径各验单窗内[复建 100 次](../../docs/scene3d.md#重复开关)。WSL2 关闭后 RSS 仍增长；440 六组[堆诊断](../../docs/scene3d.md#linux-堆与驻留内存)空闲 3 秒未下降，单次显式干预释放匿名 RSS 40,984,576–44,453,888 B。不能据此判定无泄漏。
- 440 子窗续帧和启动唤醒测试均失败；[按批唤醒](../../docs/frame-readiness.md)后通过。447–448 Intel Vulkan 五次子窗连画 121 帧但根窗没有交错呈现。449 无 GPU 也复现 0 / 64；Win32 轮转服务其他脏窗口后，450 双窗为 32 / 32，456 三窗十次均为 16 / 16 / 32。450–451 [原生子窗口](../../docs/scene3d.md#子窗口连续重绘)四条路径通过，456 Windows 另跑六个进程，18 个子窗均回收。
- 445–446 Windows 架构检查先后失败 9、1 项，448 / 452 通过 307 项；448 UI 395、场景 16、单头 117 项通过。WSL2 453–454 报编译预留无法回收，455 架构 307、场景 16、单头 117 项通过；446 和 455 全量 UI 日志未到测试结果，按未通过保留。
- 457 Windows 五目标分包通过，开发工具、Dock、Studio 分别通过 31、7、6 项。458 Studio 两后端程序输入场景通过，但独立 Dock 均在 phase 3 未找到可回停的栏中心，460 两后端复现。证据：`build/devtools/r5/c9-dock-*-458.log`、`i4-dock-*-460.log`。未签收真实跨屏、拔屏、独立 Linux 或 macOS。

- 459 WSL2 UI 321 通过、74 失败。72 个测试目标文件实际为 0 B，另有隔离副本中旧版 `grid_interpolation_order_test.cpp` 和缺少两份根目录台账的问题。将零字节目标单独保留在该构建副本的 `build/empty-459`，同步工作区现有测试和完整台账。原 `runtime_renderer_diagnostics_test` 同一个程序补齐台账前后退出 60 / 0；474 完整 UI 395 / 395 通过。没有改动 Grid、根目录计划或测试断言。

## 2026-12-22 · I4、H5 独立实验及 B1 工具链路

- 461–465 Windows 和 Arch WSL2 开发工具 33 项通过。463、471、479 [双窗编辑](../../docs/frame-inspector.md#i4-临时参数编辑)实测 Win32 DX12 / Vulkan 及 WSLg X11 / Wayland llvmpipe 各十阶段；显式导出一行差异，关闭后两窗从宽 120 恢复为 128，进度始终 25 / 75。Win32 同次记录 session=locked，程序输入及读回不是物理结果。WMI 一台活动显示器。Dock 458 / 460 失败后观察到锁屏，未证实唯一根因。
- 466–470 [注册函数替换](../../docs/preview-experiments.md#h5-同进程替换注册函数)先修正宿主名称冲突，发现 mcpp 单建测试可能清除共享库的包内副本，联合构建后通过。472 GCC 仍在调用方表达式内持有旧映像，改为出锁后显式释放本槽引用，473 / 475 / 480 通过；未改 H4 恢复机制。
- 473 [Linux CG1 预览含编辑器字节](../../docs/preview-experiments.md#linux-未使用代码回收)，首次离线隔离检查失败。476 启用成员级段回收；479 / 480 X11、Wayland 分别对照旧版及两次重链的 CG1 产物，均通过默认和授权会话。477 / 478 四条路径另跑构建监督脚本及检查窗回归。475 / 480 两端各过九文件检查；日志 `build/devtools/r5/{h5-*,i4-*}`。
- 475 Windows / 477 WSL2 各过 343 项（架构 309、开发工具 33、H5 1），Python 产物夹具各 5 项通过，480 Linux H5 宿主开启段回收后再过单测和同进程探针。未运行 macOS、独立 Linux、双屏或物理输入测试。

## 2026-12-22 · C1 复测：实际命中及关闭回调

- 481–485 给 [T2](../../docs/dock.md#回停时的原生命中与关闭检查)增加同次命中分类。483、491 Win32 Intel 双后端仍退出 4，测试前后会话 locked，两个栏在浮窗内，第三栏 `hit=other work=inside outputs=1`。493 双后端单独过启动恢复。解锁后的回停与实体双屏仍待测。
- 482 / 486 WSLg X11 超时、485 无目标、484 Xvfb 成功，Wayland 首过后发生两次外层超时。487 内部进度检查记录 X11 关闭阶段停在第 82 轮，主窗未安排继续绘制。489 [同步重入回归](../../tests/dock/native_progress_test.cpp)用原始立即重画稳定退出 2。关闭后检查改用运行时零延时计时器，有其他根帧先处理时不重复。
- 490 WSLg X11 和 Wayland 各过 100 轮；增加停止后的回调保护，491 Windows、492 WSL2 架构与 Dock 各 317 项通过。492 WSLg X11 / Xvfb 各过 100 轮，494 Wayland 命令回停单轮通过。日志 `build/devtools/r5/dock-*-{481..494}.log`。未更改产品命中策略，不把全部超时归因为探针重入。

## 2026-12-22 · S2 只读图像与两遍 GPU 滤镜

- 495–501 [S2 实验包](../../docs/image-filters.md)与两套后端。497 Windows 探针最初漏链接原生设备工厂，补各系统依赖。500 Intel DX12 / Vulkan 首次像素对照通过。502 分配守卫在 DX12 三帧观察到每类 6 次分配（预期 2）而失败；503 只复用已提交且同尺寸的槽，输入相同免重传，缩减到 2 次。普通帧无需另外遍历查找滤镜。504 Windows 431 项，505 PE 分包核对。
- 506 WSLg 两条路径像素正确但验证层均报 `VUID-VkShaderModuleCreateInfo-pCode-08740`。507 新增完整嵌入模块测试，滤镜、背景模糊两个全屏顶点均红。用 `SV_VulkanVertexID` 避免 BaseVertex；DXIL 指令未变。508–511 开启同步验证，三条 Vulkan 路径复现旧背景恢复通道 `LOAD` 缺颜色读取权限，像素程序本身仍退出 0。验证脚本按层插入日志和诊断拒绝，交换链、离屏共享读写依赖后 512–513 通过。
- 514 Windows 四套 447 项通过。515 WSL2 命令拼接错误，未匹配测试；517 WSL2 530 通过、1 个 DX12 结构守卫失败，隔离副本的测试与缓存实现仍是旧的复制版，补同步工作区现有移动语义实现和守卫，未改该断言。516 离线核对全套 DXIL、18 个 SPIR-V 阶段和 10 项定向 Python 夹具。
- 518 从原 PaintList 首条命令借句柄再追加，ScenePass、ImageFilter 两项同时失败；改为在可能扩容前保留。519–520 新增连续 12 帧不读回、24 对滤镜，三类纹理仍各只分配两次。521 Windows 受控恢复通过；522 Vulkan 混合帧在滤镜准备后被场景预算拒绝，却仍强持有源快照，exit 8。用作用域仅释放待提交 CPU 引用，不延后设备围栏也不提前释放原生资源，523 恢复用例 2/2。
- 524 WSL2 架构 310、头 118、滤镜 3、场景 16、renderer 84，531/531；525 Windows 前四套 447/447。526 Python `*_fixture_test.py` 292 项，527 Windows 背景模糊两种选择各 4 项。528 Windows `image` 筛选在两种选择下均为共享 21/21、DX12 16/17。530 单跑 `dx12_image_batch_orphan_test` 前后均 locked，(72,96) 白而非绿，创建渲染器前 exit 2。第 81–83 轮同类故障仍需在无遮挡桌面复测；不绕过检查，不判定唯一原因。
- 529 WSLg X11 / Wayland llvmpipe，531 Win32 Intel DX12 / Vulkan 最终复跑各 26,885 点，最大线性字节误差分别 2 / 2 / 1 / 1，三条 Vulkan 验证通过。空帧、关闭后源/中间/结果各累计退役 8/8、10/10。PE / ELF 普通、G1、S2 三个目标各自只含预期阶段。
- 日志保留在 `build/devtools/r5/filter-*.log`。单屏、WTS 锁屏、WSLg 软件设备的结果不代替物理输入、异 DPI 拖放/拔屏、独立 Linux 或 Metal。暂不开放用户任意绑定、命令录制或发布 ABI。

## 2026-12-22 · S3 双阶段可编程网格

- 532 [S3 离线程序](../../docs/mesh-passes.md)：复用 S1 受信源码快照和四阶段封装，独立 CGMP 魔数、双入口反射。原始反射与目标版本检查放过双精度、64 位整数和 wave 运算；真实编译确认两目标共 6 个漏拒。补 S3 能力白名单和 SFI0 约束，C++ 加载端同步。38 项含实际工具回归通过，S1 progress、两套 S3 程序及清单重编逐字节一致。
- 533–537 双平台中立包、UI 与后端编译。G1 和 S3 共用颜色深度附件及开始录制，各自拥有程序、缓存与观察器。537 Windows 双后端首过像素和受控恢复。538 套件 39 过、1 红：错误布局表把合法的 `{28,16,0}` 同时列为要拒绝及要接受。改用越界 `{28,20,0}` 作反例，保留重排正例，未收紧合法输入。
- 539–541 分离 Vulkan 深度通道、目标、管线与录制实现后重建。541 Windows Intel DX12 / Vulkan、543 Arch WSLg X11 / Wayland llvmpipe 各在 12 种排列对照 114,240 个像素，最大线性字节误差 1。每条另验 12 帧无读回、48 次复用；空帧及关闭颜色、深度各累计退役 4/4、8/8。三条 Vulkan 设备层和同步检查通过。四条 G1 目标与图集回归各过 448 次切换。
- 541 Windows 仅对测试进程 DX12 设备移除及 Vulkan 空闲后模拟 submit 丢失。两者在同适配器代际 1→2，不发布中断帧；重建后换位置、复用、还原并逐字节核对。不是物理输入、显示或任意设备故障。
- 542 Windows 架构 311、头 120、网格 3、滤镜 3、场景 16、中立渲染器 18，471/471；544 WSL2 另加 renderer 84，555/555。548 Windows 两套渲染器按 scene、filter_recovery、command_reuse 筛选分别 3/3、2/2、21/21。547 Python 302 项中两项依赖工具跳过，549 显式启用工具后 302/302。
- 545–546 [分包](../../docs/mesh-passes.md#按需打包)检查 mcpp 链接图和 PE / ELF，空窗、G1、S2、S3 均只包含应有生产对象与固定阶段，两个用户包未内嵌；S2 四条复测通过。日志在 `build/devtools/r5/532-*`、`mesh-*.log`。外部程序仍计分发，未验 Metal、独立 Linux、发行 SDK、P0、物理双屏及拔屏。
- 550–551 恢复探针也按实际表面编码核对，保持颜色容差 1、Alpha 精确。新增 [UNORM / sRGB 及跨角色别名反例](../../tests/meshes/mesh_probe_test.cpp)。最终 Windows 六套 472/472、WSL2 七套 556/556；两端重建四消费者后再过分包、G1、S2、S3，三条 Vulkan 同步检查及两项 Windows 受控恢复。

## 2026-12-22 · S4 计算分桶与读回对照

- 552–555 [独立程序与快照](../../docs/compute-passes.md)。三套 Slang 双目标、各六段，验证线程组、存储绑定与额外能力；共用 S1/S3 的打包与校验。556 Windows 过度并发触发 MSVC C1060，限制并发后 561 成功。557 WSL2 副本缺 compute_program.cpp 导致链接失败，558 同步后构建成功。
- 559–562 真实包在 GCC 下被拒绝，分开 DXIL/SPIR-V 错误后确定为 SPIR-V；Windows 同一包在加载阶段持续占用 CPU，停止本次探针。共享指令循环漏掉按长度前进，补回步进，保留零长、越界、重复工作组等拒绝。563–565 Win32 Intel DX12 / Vulkan 通过像素、同步检查和受控设备重建。Vulkan 另在输入已替换、取图超时时验证原快照恢复、未提交计数不变及弱引用释放。
- 566–568、572 [输入计数与设备验证](../../docs/compute-passes.md#本机结果)。Win32 Intel DX12 / Vulkan、Arch WSLg X11 / Wayland llvmpipe 四条路径各 127,296 点，最大线性字节误差 0。每条另过无读回重排 12 帧、48 次调度、新输入写入 0 B，空帧及关闭三类资源累计退役各 5/5、9/9。三条 Vulkan 验证层和同步检查通过。PE / ELF 五目标分包通过，S2 固定全屏顶点与外部包相同的阶段只计一次。
- 569 mcpp test 不接受 `-j`，改用进程内 MCPP_JOBS。570 启用实际工具的 Python 夹具 312/312。571 Windows 479/479。573 WSL2 初跑 559/563：副本 S3 结构用例过期、DX12 结构守卫不兼容 CRLF，另两项 Wayland 测试被外层强制选成 X11。同步、统一换行比较及取消全局平台强制后，574 WSL2 八套 563/563，含 Wayland surface、admission 和 capture。575 Windows 七套 479/479。
- G1 / S2 / S3 联动：568 Windows 两端与 572 WSLg X11 均通过。572 [Wayland G1](../../docs/scene3d.md#失败记录与直接帧准入)完成 14 帧后等待图像 3,001 ms 超时；576 原程序独立复跑三次各 448 帧通过，S2、S3 也通过。保留原失败。日志见 `build/devtools/r5/compute-*.log`。WMI 当前仅一台活动显示器。上述观测不代签物理双屏、拔屏、原生 Linux、Metal、P0 或正式发行。
- 577 在已就绪位图上单独加入四类离屏生产者标记，验证 DX12 命令复用选择器仅凭生产者即可拒绝重放，不用缓存未命中代替判断。选择器共 32 个控制样本，结构复验通过。Windows 两套渲染器筛选 command_reuse 21/21、filter_recovery 2/2、scene_ 3/3。

## 2026-12-23 · S5、S6 与 H7

- [S5 渲染图](../../docs/render-graph.md)第 585、587 轮每条 107,712 点；[S6 帧内录制](../../docs/native-passes.md)第 634、635 轮各 61,440 点，640–642 轮七套各 459 项。H4 传递头、直接头、入口重编实测另见[593–596](../../docs/rebuild-progress.md)。
- 645–651 [外部图像](../../docs/external-images.md)首轮：编译发现探针 Window 与应用 Window 同名，改 ProbeWindow。652 增加失败测试，首批拒绝后两端缓存滞留、Vulkan 取图超时后未提交资源未退役。653 起改为分阶段缓存，区分已提交与仅录制，支持相邻帧跨句柄传递只读纹理。654–657 结构守卫误匹配已有 external_wait 枚举，改为检查头依赖。
- 658–660 新增 Vulkan 等待注入与退役守卫。Win32 恢复筛选 14 过 1 红；弹窗在创建渲染器前取桌面颜色为白而非绿，单跑仍红。Arch 纯等待矩阵通过。663 Wayland 在帧号 58 失败，增加分段错误定位；未确认原因。667–670 Windows 双后端、WSLg 软件 X11 / Wayland 四条路径各复验 21,984 点，Windows 另验受控重建、丢失后禁止发布缓存及退役等待。两端八个 PE / ELF 消费者均过分包。只检测到一台活动物理显示器，不代签异 DPI、拔屏、真实丢失或独立 Linux。
- 665 [H7](../../docs/preview-jit.md)首轮拿已编辑布局做 H4 默认状态快照被拒；改为读 CG1 两窗帧，不放宽迁移规则。666 冒烟，671 双后端各 20 次 H4、H3、H7，678 新进程逆序重载。独立 Clang REPL 22.1.8 只返回 5 或 50，诊断、继续运行及退出均实测。未见相对 H3 的典型延迟收益，不采用；长尾不等同于编译时间。
- 672–677 新恢复结构测试自身超过 100 行，独立退役叶文件约束移入外部图像结构测试，保持原上限。679–682 复验 Python：Windows 151/151，Arch WSL2 150 过、1 个 Windows 实际工具用例跳过；两端 mcpp Release 八套各 467/467。日志与原始样本位于本地 build/devtools/r5/，不作为发布或物理验收。

## 2026-12-23 · P0 提交长尾、离屏 SDK 和归档对照

- 684–691 复查旧测量，最小负载未稳定复现，恢复双窗动作与状态核对后，慢请求可出现在按键而不只在重载。阶段试验发现慢帧集中在提交阶段。696–698 改为[可复跑的隔离测试](../../docs/preview-reload-latency.md)，校验序号、主机时长、轮询、两窗首帧、帧阶段总和与响应。697、698 每轮 48 次重载中有 2 次慢，另有 11 次慢按键，各自都在队列提交阶段。
- 692–695 包装工作区首轮只选了终点；mcpp 使用依赖对象但没有逐项产出基础与中间静态库，输入检查拒绝。改成单次显式选择工作台和所有需要的静态归档，Windows /MD、Arch WSL2 host-coupled 通过。699 Windows 本地首轮，702 Arch 的系统 CTest 4.5.1 与 Expat 2.8.3 缺符号，未计通过。703 改用既有隔离 CMake/CTest 4.1.2；704 Windows 复跑。两端默认和可选前缀各跑 1 个 observation，新增 Linux 12、Windows 15 个无头 CTest，校验 [G1、S2–S6 导入与实际装载](../../docs/sdk-packaging.md#local-offscreen-measurements)。两默认消费者两端均与本平台基础版 SHA-256 相同。
- 700 单独验证错误与颜色区分。701 Vulkan popup、716 DX12 orphan 两项实际桌面测试仍失败。采样点 (568,208)、(72,96) 均为 [GetPixel 返回 CLR_INVALID](../../docs/external-images.md)，非得到白色。此时 WTS 锁屏，WMI 仅一台活动屏；不代签窗口恢复、跨屏、拔屏。
- 706–708 在隔离预览中单独计时原生提交调用，717–718 逆序并开启严格阈值，两次输出完整报告且退出 1。四轮共 2,504 个请求，11 次重载和 21 次按键 ≥400 ms，32 次均有单次原生调用 ≥400 ms；不是证实 GPU 耗时。710、711 WSLg llvmpipe X11 / Wayland 各 24 次重载，均无 ≥400 ms 请求，仅为软件路径。
- 705、715、719 两平台 Release 八套复验。709 Linux SDK 夹具 74 过。712 Windows Python 409 过；713 WSL2 副本缺少 pack_map.py 导致地图夹具 2 红，补复制并同步新夹具后 714 通过 408 项，1 项 Windows 专用跳过。
- 720–721 [Windows ZIP 对照](../../docs/sdk-packaging.md#windows-zip-download-trial)对同一份 704 产物做两次 DEFLATE-9，基础与离屏 ZIP 均重现哈希。离屏 ZIP 159,100,044 → 26,922,749 B，解包后仍为 159,014,970 B。722 PowerShell 解压后与原始清单逐文件比对并重建 3 个外部项目，17 项 CTest 全通过。未改默认发布器、未签名或发布。
- 723、724 Windows 和 Arch WSL2 mcpp Release 八套各 470/470（架构、头、滤镜、网格、计算、渲染图、原生通道、外部图像）。725、726 Python 全部 `*_fixture_test.py`：Windows 414/414，Arch WSL2 413 过、1 个 Windows Clang REPL 实测跳过。上述通过数不包含另行运行的两项桌面失败及严格长尾失败。记录见本地 `build/devtools/r5/`。

## 2026-12-23 · 727 · S6 独立生产队列、Vulkan 恢复及 Wayland 对照

本批本地日志目录 `build/devtools/r5/s6-727/`。不覆盖 701、716 的桌面失败或 717、718 的严格长尾结果。

- [外部图像](../../docs/external-images.md#独立生产队列)：Intel 和 NVIDIA DX12 另开调试层、GPU 校验；NVIDIA Vulkan 时间线另验受控计数丢失，单队列设备拒绝。普通、恢复、独立队列在 Windows 双后端各通过，WSLg 软件 X11 普通模式通过。各 8 个 PE / ELF 的链接与各 72 项着色器校验通过，见 `s6-nine-*-consumers.log`。原生完成点的本地 SDK 归档测试 Windows 15、Linux 12 个新增 CTest 均过，未选组件时 GUI 与观测程序不变；归档在最后一批内部错误路径修正之前测量。
- `s6-sync-red.log`：提交、退役连续失败后 resize 错用未触发 fence，另见取图失败后错误销毁信号量。修正后两例恢复。命令池、渲染通道分别见 `s6-outputs-red.log`、`s6-pass-red.log`；中间一次测试误在无交换链时请求捕获，改为仅验证呈现被拒，再在恢复后捕获。[追加七处](../../tests/renderer/vulkan_device_recovery_create_outputs_test.cpp)均先复现误销毁（`s6-outputs-nine-red.log`）。[单句柄成功后发布](../../src/renderer/vulkan/vulkan_create_child_internal.hpp)后九例全过，单跑确认 14 次验证设备层启用、无 VUID、同步危险或验证警告。全组 `vulkan_device_recovery_` 15 过 1 红：popup 仍在创建渲染器前读到 CLR_INVALID，见 `s6-nine-win-recovery.log`。
- [Wayland 独立客户端](../../docs/external-images.md#wayland-独立客户端对照)：额外读显示套接字并未改善（原版、实验版各失败 5/10），不保留实验代码。新增监测进程，另验套接字不存在、连接不回复时退出 2。曾有一组 WSLg 10 次通过，但最终同文件对照 `s6-health-pair-{wslg,private}.log` 中 WSLg 失败 5/10，五次均为图像未就绪，同轮独立往返重叠 3.074–4.138 秒。私有 Weston 10/10，另验 Wayland 生命周期。单独的 `weston-simple-shm` 也能触发长往返；不据此宣称已定位 WSLg 内部原因。WTS 锁屏，本地仅一个活动显示器。
- `s6-nine-{win,linux}-suite.log`：两端 mcpp Release 八套各 **475/475**（含 322 架构、130 独立头）。`s6-health-fixtures-{win,linux}.log`：开启 Slang 和可用的 Clang REPL 后，Windows 426/426，Arch WSL2 425 过、1 个 Windows 专用跳过。此前 Linux test 不接受 `-j 8`，去除参数后原范围执行。未验证独立 Linux、Metal、实体输入、异 DPI 拖放、物理拔屏或真实设备掉线。

## 2026-12-23 · 728 · 外部图像队列复用和文字历史

- [同机配对](../../docs/external-image-pressure.md)：Windows 锁屏，NVIDIA DX12 每次新建独立生产队列时，300 轮采样的进程句柄峰值增量 601–604；同代复用后 3–7。按 +16 句柄和 +1 MiB local 的诊断线，原组退出 1，复用组退出 0。无窗口重复创建也有增长，Intel 对照未见相同趋势。不能据此认定驱动永久泄漏。两块卡的 DX12 调试及 GPU 校验、NVIDIA Vulkan 同步验证和受控恢复已分别通过。
- 先复现 Vulkan 固定文本在预热后仍累积字形查询历史。改用内部无历史查询；公开接口、上传及恢复记录另验。五条路径各保持同一渲染器连续绘制 7,968 帧，末批相对首批的私有提交或匿名 RSS 增量由 34–38 MB 降至 0.18–2.02 MB。Linux 为 WSLg X11 和私有 Weston 软件 Vulkan；保留 WSLg Wayland 预热取图超时。Metal 只改共享行为，未原生运行。
- 日志 `build/devtools/r5/s6-728/`。两端 Release 十套各 512/512；另筛选 Windows 字形 34、文字 16、DX12 文字 2，WSL2 字形 9、文字 10 均过（筛选可能重叠）。Python Windows 453 过，WSL2 452 过、1 跳过。九个消费者的 PE / ELF 分包和本地 SDK 重建通过，Windows 15、WSL2 12 个新增 CTest，未选组件的两个消费者均同哈希。不是发行、解锁可见桌面或跨屏实测。

## 2026-12-23 · 729–730 · C5 多行标题和段落

- [编辑器](../../docs/markdown.md#多行标题和段落)先在 WSL2 复现快捷键未改文档（`red-linux.log`），再复现链接标签末尾 Enter 切断地址（`edges-red-linux.log`）。改为有向物理行事务，按同一投影处理首尾及旧帧；在 Studio 浮动笔记改级后回停撤销。标题降级按独立完整解析对照 29,400 组，其中接受 11,452、拒绝 17,948。两端 Release Markdown 54、Studio 6、独立头 131、架构 323，共各 **514/514**。Windows 中间一次构建的参数未传入，误选全工作区后停止本次构建，重新明确选择七成员，不计作通过。
- 第 730 轮 Win32 Intel DX12 / Vulkan、Arch WSLg X11 / Wayland 的 dzn（D3D12 / NVIDIA）与 llvmpipe 各自通过八帧标题真实读回、十八帧长表和十一帧文件回放。每条均单独核对进程退出。WTS 仍锁屏，只有一台活动物理显示器；不是独立 Linux、Metal、物理按键、异 DPI 双屏或拔屏。
- [11 项 PE](../../docs/studio.md#多行标题的链接成本)首次未进入 VS 开发环境，预检拒绝；换成 x64 开发环境后前后均过。Markdown / Studio 分别增加 5,120 / 4,608 B，另九项归一化哈希不变。[无窗链接](../../docs/sdk-packaging.md#content-component-measurements)两端各 9 / 21 个归档成员。Linux 第 729 轮虽成员数未变，两程序却各增 168 B；第 730 轮拆出 `editor_line_ending.cpp` 后两个 ELF 恢复 248 轮 SHA-256，Windows 两个 PE 归一化后也一致。独立 map 夹具两端均过。日志 `build/devtools/r5/c5-729/`、`c5-headless-{729,730}/`。未验正式 SDK。

## 2026-12-23 · 731 · Q1 / C7 回访、任务退役和解锁复测

本批记录在 `build/devtools/r5/q1-731/`。

- [私有任务组](../../docs/resources.md#任务记录回收)：WSL2 首次回归缺少 WindowRuntime 完整类型，补齐后 `pool-red-linux.log` 实测 64 个后台工作都结束仍有 64 条取消历史。新增只接受无子组根组的显式退役及组数快照，覆盖回调析构重入、同批晚到、组隔离、关停与保留公有句柄历史。图像池、PDF、账本、glTF 查看器接入；模型任务不会因发起窗早于替换结果关闭而丢掉归还预约的回调。
- [地图长时间回访](../../docs/maps.md#长时间回访)：已有 8 张 CPU 图像仍误报就绪，Win32 双后端和 WSLg llvmpipe X11 / Wayland 四组 `revisit-red-*.log` 均为回访匹配 0/4、两帧丢弃 8 次、退出 4。按实际绘制阶段与呈现帧龄重放，保留上传预算。四组和 WSLg dzn X11 / Wayland 在最后版本均为 4/4、无丢图、只重传 4 张、静置零上传。另验覆盖层、PDF 挂起和无名额时延后。
- [地图压力](../../docs/maps.md#离线漫游压力)：Windows / WSL2 各 4,096 批，1,441,794 个作业。逐步和离线两次核对，任务、组和提供器最终释放。两端各通过 3 个汇总夹具。单池 CPU 路线不代签长时间 GPU、系统压力或并发媒体场景。[B4](../../docs/studio.md#任务退役与纹理回访的链接成本)复核 Windows 11 个 PE，地图和 PDF 各 +4,096 B，Studio +4,608 B，直接导入不变，其他 8 个文件大小相同但归一化哈希不同。
- 04:32、04:34 当前桌面解锁，WMI 一台活动显示器。对原有二进制及本批重建版分别复测 [Dock](../../docs/dock.md#回停时的原生命中与关闭检查) DX12 / Vulkan、[Vulkan 弹窗和 DX12 孤立帧](../../docs/external-images.md)，退出码全为 0。第三栏命中主窗，两个原背景位置均为绿色。保留早先锁屏失败记录。实窗回停为注入输入，模拟设备丢失不等于真掉线。没有异 DPI 双屏、拔屏、独立 Linux 或 macOS 证据。
- [P0 双窗](../../docs/preview-reload-latency.md#解锁会话复测)相同 48 次重载、194 次按键、384 次查询的严格门槛，解锁时两后端均无 ≥400 ms 请求。不能由 WTS 状态断定窗口始终无遮挡或调度是长尾根因。
- Windows 早期并行链接出现 LNK1102，改为限制并行度并单独构建。最终 `latest-suite-win.log` 的 Release 十套 **552/552**（架构 323、独立头 132、表格 13、账本工作台 4、资源 9、地图 7、PDF 26、3D 17、Studio 6、异步 15），不含另行筛选的两项桌面测试。WSL2 的 `retire-linux.log` **65/65** 是中间版本，覆盖销毁与跨窗，不含最后的新组 API 测试、帧龄与账本改动。最终六成员 Release 构建、压力路线和四条地图窗口回访通过。因宿主可用提交额度曾降至不足 256 MiB，主动中止 Linux 十套构建，单作业筛选也需重编 612 项，为保留宿主余量停止，**不计最终 Linux 套件通过**。未调整用户系统配置。

## 2026-12-23 · 732 · P0 同负载下的真实单窗与双窗遮挡

本批原始记录在 `build/devtools/r5/p0-732/`，复现方式见[单窗与遮挡对照](../../docs/preview-reload-latency.md#单窗与遮挡对照)。

- 临时 Progress 入口增加三个 Win32 布局。单窗不创建 B，握手与重载两个槽位必须指向同一根窗和呈现序号，生产 CG1 行为未变。每个请求前后核对几何、DPI、遮挡和系统命中；检查用时在客户端门槛内，未混入主机与原生提交区间。另可选择采集提交线程的 CPU 计费。未采集其他进程数据、屏幕像素或物理输入。
- 初版普通层级预览被遮挡，改由显式选择的测试窗口在取得桌面测试锁后临时置顶，不请求激活。下边缘 Vulkan 单窗共四次拒收，保留 `trials.log` 和各次错误；增加上边缘摆放后该后端三项全部重跑，不拼接原双窗。一次上边缘并排构建退出 1，原因未确定，重新构建后通过。正常两组离线核对返回 0，混合位置负例返回 2。六次共 3,756 条请求、7,512 次检查、1,644 帧，无 ≥400 ms；不反推此前锁屏长尾的根因。短调用中仅一次计费非零，仍需真实长尾和调度对照。
- Windows Release 架构 **323/323**，另验 Vulkan 受控恢复 **16/16**（含之前锁屏失败的弹窗）、Vulkan 图像缓存和 DX12 淘汰各 **1/1**。Python 预览夹具 **146 通过、1 跳过**，跳过项要求显式开启 clang-repl。仍为解锁本地单屏，未实测异 DPI 双屏、热拔、真实掉卡、独立 Linux 和 macOS。宿主提交额度有限，未重启 WSL2 做第 731 轮最终十套或本轮 Linux 线程采样。

## 2026-12-23 · 733 · C5 行内组合编辑与富文本装饰线

本批原始记录在 `build/devtools/r5/c5-733/`。仅 Windows，SDK 无窗程序另在 `c5-headless-733/`。

- [行内组合格式](../../docs/markdown.md#行内组合格式)：先复现共享结尾无法配对、按 Ctrl+I 将粗体降为斜体而非叠加。解析与编辑共用配对索引，按片段处理标签、标题、列表与表格。另复现去掉表头粗体会误提升前一行、空光标删掉半个标记、混合选区误拒绝。补上表头、占位与可见范围的校验。中间一次重用索引时快路径引用了已移走的 `none`，已改为 `std::string_view::npos`。下划线在 ASCII 词中不是开头，负例改用空格后的实际开头。10,800 组最终接受 6,842、拒绝 3,958；分别核对格式与历史。Studio 浮窗三种样式叠加、回停逐次撤销、剪贴板和日期隔离均通过。
- 画笔已有样式属性，DX12 / Vulkan 读回变化却均为 0（`repeat-*-probe.log`）。无窗口画笔测试也复现没有装饰矩形（`decorations-red.log`）。[共享绘制](../../docs/renderer-planning.md#rich-text-strokes)按已有字形前进量和换行基线画线，不重新整形。Win32 Intel Graphics 150% 两后端各 18 帧、7 次读回，下划线和删除线的变化峰值分别 119、106 个像素；邻行不变、两次复原一致。另验十万行表格 18 帧与文件往返 11 帧，四个进程退出码均为 0。仍是注入输入，不是实体键盘、异 DPI 或拔屏验证。
- [B4 实链](../../docs/studio.md#行内组合格式的链接成本)：与第 731 轮相比两个程序各增 17,920 B。其余九项大小未变但归一化哈希不同；去掉被调用的装饰对象导致 LNK2019，换回对应旧调用方后恢复旧哈希。最初诊断假设 PE 偏移及 Rich 标记位置固定，实测均可变；最终 `pe-checked.log` 分别按文件位置核查，九组 PE 头归一化比较、节表及文件节内容一致。未修改正式检查器。两个无窗 PE 分别保留 9 / 21 个成员及第 730 轮归一化哈希，另验双格式拒收夹具。
- Windows Release `final-suite-win.log` **520/520**（架构 323、独立头 132、Markdown 59、Studio 6），另有绘制布局和装饰线 **2/2**、富文本属性 / 前景及公共接口审计 **4/4**。审计后可用提交额度降至 1,526,676 KiB，单作业重试预检时为 1,826,248 KiB，均未开始额外的 `render_view_test`。公共示例只跑了源码审计，未另建整套 API 示例。未启动 WSL2，尚未补验 Linux 与 ELF、Metal、独立系统或正式 SDK。

## 2026-12-23 · 734 · C5 跨行组合格式

本批记录在 `build/devtools/r5/c5-734/`，两个无窗实链在 `c5-headless-734/`。先补跑上一轮的 `render_view_test`，Windows Release **1/1**。

- [跨行编辑](../../docs/markdown.md#跨行组合格式)：旧实现遇到换行即拒绝，两项新增回放均失败。现在与单行共用正文与结构检查，先补齐目标样式，全部已有时再统一移除。整批改前、改后各限 16 MiB，单行各限 64 KiB。只提交一次，保留混合换行、反选和结构。部分行在相邻粗体合并后选区应为 3:12，实际为 5:10；修正空格映射后，又发现半对旧标记妨碍拆分、深缩进项目行尾加标记会意外变表。最后复现已有粗体的行会绕过半个链接地址检查，在决定跳过前先检查地址和代码边界。失败记录 `lines-red`、`edges-red`、`edges-split`、`edges-depth`、`protected-red`。
- 最终 `final-suite-win.log` **524/524**（架构 323、独立头 132、Markdown 62、Studio 7）。跨行期望源码 17,420 例，修改 17,300，拒绝 120；单行投影回放 10,800 例，修改 6,866，拒绝 3,934。另验双栏预编辑、长按、空格、完整预算与超一字节、受保护的端点、剪贴板、浮窗回停与换组。
- Win32 Intel Graphics 150%：两后端跨行八帧和独立文件往返十一帧均通过。Vulkan 完整探针退出 0，含 30 轮延迟与 18 帧重排。早期 DX12 试跑在第 22 轮后超时，退出后才采到解锁，不能推断运行时状态。最终版 DX12 两次运行前后均为锁屏、本地、单屏，第 188 帧和第 194 帧分别完成 26、29 轮后触及 60 秒上限，退出 4；后一次本项目未并发构建。保留原超时和失败日志，待解锁桌面完整复测。均为 T2 注入，不代表真实输入、双屏异 DPI 或热拔。
- [B4](../../docs/studio.md#跨行组合格式的链接成本)：11 项 Windows 直接导入与两批 22 份 map 哈希核对通过。仅 Markdown 和 Studio 增加，各 2,560 B。另九项以及 9 / 21 成员的两个无窗样例大小和归一化 PE 哈希与第 733 轮一致。两种 map 格式的拒绝夹具通过，不代表本轮重链 ELF。未启动 WSL2，尚未实测独立 Linux、macOS / Metal 或正式 SDK。

## 2026-12-23 · 735 · C5 原生粗斜体和共享测量

原始记录 `build/devtools/r5/c5-735/`，原位填列版在 `in-place/`。

- 解锁后以 SHA-256 核对第 734 轮原件，DX12 在原 60 秒内完成 30 轮延迟和 18 帧重排，退出 0。保留锁屏失败，不归因。见 `retained-state.log`、`retained-734-hash.log` 和 `unlocked-734-dx12.log`。
- [渲染器](../../docs/renderer-planning.md#rich-text-fonts)独立继承和重置字重、倾斜。按有效字体切分，颜色、链接和删除线不会拆断同字体连字。首版测试的 label 与 UI 构造函数同名，已改。随后复现整段粗体末尾仅追加普通字就会改变前方制表位，统一为段落制表位；另复现带肤色表情右半部点击可能退到字前，普通行与单元格现在按完整编辑停点判断，未改 TextModel。见 `rich-tab-red.log`、`emoji-red.log`。
- [正文、标题和表格](../../docs/markdown.md#粗体与斜体字形)共用测量规则，含离屏列宽、正反向拖选、预编辑取消及候选框。初版删除线只按差异区端点判断，粗体 B 遮住左缘，首次变化出现在 102 而非 94.73。保留范围、基线和最少变化量检查，另检查整条内部的连续墨色。原位版 Win32 Intel Graphics 150% DX12、Vulkan 各两次完整探针与文件往返。四个模板相关度均超过 0.99998，合成标志为 0，删除线内部 124 个像素色差 0。见 `bounds-dx12-probe.log`、`in-place/{repeat,final}-*.log`。属于 T2 程序输入与渲染帧读回，非物理设备验收。
- [B4 体积](../../docs/studio.md#粗体与斜体字形的链接成本)：初版另九项仍增加 1,536–2,048 B。原位填列、移动结果存储使全部窗口示例相对初版减少 1,024–1,536 B。对第 734 轮，Markdown 和 Studio 各增加 12,800 B，六个程序增加 512 B，三个增加 1,024 B。三组 33 个 map 哈希、直接导入和新增对象边界均已核对，见 `in-place/report-check.log`。实测为文件体积，未推断加速。
- 最终 Windows Release **567 个不同测试通过**：架构 323、独立头 133、Markdown 63、Studio 7，渲染与 UI 两组过滤共 41 次，其中 3 项重复；另有 2 项公开接口和 1 项 render_view。独立运行公开富文本示例的无窗自检和 Python 链接边界夹具。见 `in-place/{evidence-check,api-smoke,map-fixture-win}.log`。
- 两批无窗链接及第 734 轮基准各有两项：Markdown 249,344 B、笔记本 307,200 B，分别 9 和 21 个成员。初次用双文件校验器传入了三份文件，已改为分别对照上轮，两组归一化哈希相同，见 `in-place/headless-verified.log`。初版测试程序重链与原程序并非只差时间戳，两套均独立回放，不作二进制相同断言。本轮未复测 Linux、macOS、物理输入、异 DPI 双屏或拔屏；跨单元格格式与复杂文字排版待续。

## 2026-12-23 · 736 · C5 矩形多格格式化

原始记录 `build/devtools/r5/c5-736/`，无窗实链在 `c5-headless-736/`。

- [格式化](../../docs/markdown.md#矩形多格格式化)：先复现原有矩形直接拒绝（`rect-red.log`）。复用行内解析、可见内容比对及粘贴的整行复核；保留混合行尾、对齐分隔行和方向。单次提交与双向历史均只更新一个表格块。首次单作业构建在编译预览选区时出现 MSVC C1060，重建 Markdown 后恢复。随后发现新标记被末尾 ZWJ 吞入，在行级复核外补验标记内侧字素。再复现完整的双层粗体只能去掉一层而被拒绝；仅完整片段允许改试一次移除所有同款配对，并重新核对投影。见 `format-first.log`、`format-retry.log`、`format-edges.log`。
- `suite-win.log` Windows Release **530/530**（架构 323、独立头 133、Markdown 66、Studio 8）。矩形格式化 2,880 例：补齐 2,148，移除 732。另验 4,096 格、单行 64 KiB 与批次 1 MiB 及超一字节、十万行表头修改与全量解析一致。双栏检查字形、焦点和剪贴板；[浮窗笔记](../../tests/studio/journal_table_format_test.cpp)检查反向拖选、回停换组和跨窗口重做。
- `{trial,final}-*-{probe,roundtrip}.log`：Win32 Intel Graphics 150% DX12、Vulkan 各两次完整回放。矩形段 15 帧，7 帧读回中反复开关删除线，六格分别变化 61/48/66/51/102/51 个像素，分隔行与未选列采样为 0。另验 30 轮延迟、18 帧十万行重排、11 帧文件往返。运行前后均为解锁、本地、一台活动显示器。T2 输入和读回不代表物理设备、异 DPI 或拔屏验证。
- [B4](../../docs/studio.md#矩形格式化的链接成本)：初次 map 预检缺少 VS 的 LIB，换用 x64 开发环境后通过。对比第 735 轮原位版 11 项直接导入、22 个 map 哈希及新增对象位置，Markdown 与 Studio 各增加 2,048 B，其他九个窗口和两项无窗 EXE 的大小及归一化哈希不变。见 `pe-report.log`、`headless-compare.log`、`map-fixture-win.log`。未测正式 SDK。
- 另跑 Windows `table_range_scale_test --large`，2,048 / 4,096 列粘贴及字素边界保护通过（`scale-win.log`），不是格式化耗时对照。WSL2 首次预检路径变量展开错误；改用独立脚本后核对了构建副本、工作区清单哈希和临时内存限制可用。宿主可用提交额度随后降至 1,390 MiB，未启动 Linux 构建或窗口回放。仍待 Linux、ELF、macOS 和实体设备验证。

## 2026-12-23 · 737 · C5 预览按可见字素编辑

原始记录 `build/devtools/r5/c5-737/`。源码栏仍按原文操作。

- [回放](../../tests/markdown/visible_edit_replay_test.cpp)独立给出每个字素在源码中的范围，不借解析器生成预期。原先右移一格停在星号上（`visible-red.log`）；改为在去掉标记的正文中分段，原始选区和 IME 周边文字仍用源码坐标。先通过 4,320 组回放和 [Studio 浮窗](../../tests/studio/journal_visible_edit_test.cpp)，再接入预览选区输入、剪切与粘贴；`edit-suite.log` 为中间版 Windows Markdown 68、Studio 9。
- `first-*-probe.log` 是首版 Win32 Intel Graphics 150% DX12、Vulkan 结果，两个后端均核对 27 帧呈现、焦点、双栏投影、光标放置、5 次删除、6 次撤销、1 次重做和末块 ID。另验 11 帧文件往返。程序注入、单屏，未验证物理输入、异 DPI 双屏或拔屏。
- [边界测试](../../tests/markdown/visible_edit_edges_test.cpp)复现从源码切到预览后仍可往隐藏标记内打字（`edges-red.log`）。沿用格式和目标校验，合并无合法源码端点的跨样式字素，处理超宽回退与对齐行。中间版 `edges-trial.log` 三项通过。随后补入普通 Enter、IME 周边删除、占位符首字、标题和单元格尾空格等用例。首次合跑 `suite-first.log` 在 table_cost 与 Studio native 编译时报 MSVC C1060，单作业 `edges-full.log` 亦未输出测试结论，不能代替最终通过。Python 归档成员拒绝夹具通过（`map-fixture-win.log`）。
- 提交额度恢复后以 `MCPP_JOBS=1` 重建并执行 `edges-final.log` 3/3，再执行 `suite-win.log` Windows Release **534/534**（架构 323、独立头 133、Markdown 69、Studio 9）。其中 4,320 组可见字素回放分为有向选区 4,104 组、单字素 216 组。检查源码清单、测试登记与文档链接，见 `verify.log`。
- 首次最终版本回放 `trial-vulkan-probe.log` 停在首帧：命令行仅校验期望后端，Windows 渲染器工厂读取的是环境变量，未设置时自动选择。保留该失败，以同一 EXE 显式设置 `CGPUI_RENDERER` 和匹配的命令行参数复核两遍。见 `{explicit,final}-*-{probe,roundtrip}.log`。两后端各两次完整通过 27 帧可见字素回放、30 轮延迟采样、18 帧十万行重排及 11 帧文件往返。运行前后均为解锁、本地、单屏。没有把输入注入当实体输入或把状态检查当像素比对。
- [B4 体积核查](../../docs/studio.md#可见字素编辑的链接成本)：`b4/pe-report.log` 复核 11 对 PE、22 个 map 哈希、直接导入、四个新增对象与三个已有对象。相对第 736 轮，Markdown 增 18,432 B、Studio 增 18,944 B，其余九项归一化 PE 哈希相同。`b4/headless-compare.log` 两项无窗程序均运行通过，9 / 21 个成员、大小及归一化哈希不变。宿主可用提交额度仍约 1.6 GiB，未启动 WSL2 构建，Linux / ELF、Metal、实物操作和正式 SDK 仍待验。


## 2026-12-23 · 738 · C5 富文本换行

原始记录 `build/devtools/r5/c5-738/`，Windows 单作业 Release。

- [预览换行](../../docs/markdown.md#富文本换行)：先复现 `a**bc**d` 中从 a 后向右选一个字素后无法换行（`break-red.log`）。从正文投影分别删除断点另一侧，重解析验证两半；链接地址、代码反引号、任务前缀和行尾不按可见字数截断。首版 `break-first.log` 为 Markdown / Studio 过滤 8 项，`trial-*-probe.log` 为两后端试跑。
- `edges-red.log` 复现只选中粗体的全部可见文字仍被拒绝。随后区分物理整行和可见选区；现有安全接缝保持光标在原标记前，可退格撤去新前缀。首停点在整行标题前插入换行，不暴露闭合井号或围栏；阻止缩进段落意外转为列表和 CR / LF 意外合并。`edges-first.log` 为中间版四套 538 项。再补充标记外普通选区旁有格式时的续写和新行结构检查。
- `suite-win.log` 的功能测试全部通过，结构检查拒绝 92 行的 `editor.hpp`（537/538）。删去新增的两行说明，行为约束写在[用法](../../docs/markdown.md#富文本换行)中；原 90 行上限不变。直接重跑原结构程序通过（`header-check.log`）。
- `suite-final.log` Windows Release **538/538**：架构 323、独立头 133、Markdown 72、Studio 10。[独立回放](../../tests/markdown/visible_break_replay_test.cpp)对照完整解析和精确历史，10,584 例含空光标 504、正反向各 5,040。另验预编辑隔离、提交后定位右侧地址、浮窗转移和回停后跨组重做。
- `{explicit,final}-*-{probe,roundtrip}.log`：Win32 Intel Graphics 150% DX12、Vulkan 各两次完整通过。同一对 EXE 每轮验 23 帧换行、27 帧可见字素、30 轮延迟采样、18 帧十万行重排及另行 11 帧文件往返。运行前后均为解锁、本地、单屏。T2 程序输入和成功呈现不代替物理设备、原生输入法、异 DPI 双屏、拔屏或其他操作系统验收。
- [B4 示例链接](../../docs/studio.md#富文本换行的链接成本)：Markdown +7,680 B、Studio +7,168 B，另外九个窗口和两个无窗程序的大小与归一化 PE 哈希不变。[Arch WSL2 实链](linux-738.md)两项 ELF 都返回 0，文件和 GNU map 哈希与第 730 轮拆分后相同。随后 `suite-linux.log` 的 Studio 10/10，Markdown 探针因 GCC 嵌套类型默认初始化错误未编译通过，未用旧程序代跑。

## 2026-12-23 · 739 · C5 跨行富文本换行

记录在 `build/devtools/r5/c5-739/`。本轮不扩展公共头，首末行分别重建，单行和跨行使用[同一个结构校验模块](../../src/markdown/editor_visible_lines.cpp)。

- `lines-red.log` 复现旧实现拒绝跨行格式内选区，模型、双栏均失败。保留原先直接可剪的源码路径，只在重建标记时核对表格、围栏、列表层级和行尾。`lines-retry.log` 过滤 12/12，`trial-*-probe.log` 是初版窗口验证。随后 `title-red.log` 和 `bare-red.log` 复现清空右侧标题后无法继续输入；空标题有尾空格或闭合井号，或裸标题、列表标记缺分隔符时拒绝，左侧可保留空标题。
- `suite-final.log` Windows Release **542/542**（架构 323、独立头 133、Markdown 75、Studio 11）。[23,328 组回放](../../tests/markdown/visible_lines_replay_test.cpp)正反向各 11,664 组，[边界](../../tests/markdown/visible_lines_edges_test.cpp)覆盖 16 MiB 和超出一字节。[双栏](../../tests/markdown/visible_lines_workspace_test.cpp)核对预编辑、转义和链接切换，[浮窗](../../tests/studio/journal_visible_lines_test.cpp)覆盖一万块笔记跨组重做。
- `{explicit,final}-*-{probe,roundtrip}.log`：Win32 Intel Graphics 150% DX12、Vulkan 各两次，EXE 哈希一致。跨两项任务反选、链接和斜体保留、4 次撤销、2 次重做，共 13 帧。另验 23 帧单行换行、27 帧可见字素编辑、矩形 7 次像素读回、30 轮采样、18 帧十万行重排及 11 帧文件往返。解锁本地单屏，输入由程序注入；不代替实体键鼠、异 DPI 双屏、拔屏或系统输入法验收。
- [B4 实链](../../docs/studio.md#跨行富文本换行的链接成本)：两项 Windows 窗口各增 3,584 B，其余九项和两个无窗程序的大小及时间戳归一化 PE 哈希不变。`b4/pe-report.log` 核对 11 项导入和 22 个 map 哈希，`b4/headless-compare.log` 的无窗成员数仍为 9 / 21。
- GCC 16.2.1 的内嵌结构默认值最小复现见 `step-red.log`。探针每步显式给定重做标志，`step-green.log` 通过。Arch WSL2 临时副本同步 14 项，核对 3,227 份相关输入。首次预检未满足提交额度，未开跑。`suite-linux2.log` Release **86/86**（Markdown 75、Studio 11），完整复跑 10,800 组组合、17,420 组跨行格式、2,880 组矩形、4,320 组字素、10,584 组单行换行和 23,328 组跨行换行。此处不是第 731 轮的十套回归。
- 用[成对回放命令](../../docs/markdown.md#成对运行桌面回放)运行本轮生成的程序。`paired1-{x11,wayland}/` 的 WSLg 100% llvmpipe 软件 Vulkan 均通过，两份程序各自在两次运行中同哈希。验证了当前版本第 733–739 轮场景，不是逐历史版本重测。六格像素变化三次均为 `49 40 60 37 77 38`，对齐行和第三列不变。不能代签硬件 GPU、实体 Linux、macOS 或 T4/T5。

- `elf1.log` 中途停止，没有消费者报告。确认进程已结束后重新构建，`elf2/report.json` 两个无窗程序退出码均为 0，9 / 21 个成员、1,558,024 / 1,625,584 B、程序和 GNU map 哈希均与第 738 轮相同。五份库仅 Markdown 变化，三个换行对象只在库中，不在两份 map 里。这是工作区实链，不是安装版 SDK。

## 2026-12-23 · 740 · C5 成对运行桌面回放

记录在 `build/devtools/r5/c5-740/`；Linux 的窗口输出保存在前一轮程序对应的 `c5-739/paired1-{x11,wayland}/`。

- 将两次启动、后端选择、超时和二进制校验放到[运行器](../../scripts/dev/check_markdown_probe.py)，把设备、阶段顺序、帧数、局部读回和文件往返核对放到[独立解析模块](../../scripts/dev/markdown_probe_evidence.py)。运行失败保留日志但不写通过报告；新运行拒绝覆盖旧目录。默认不接受软件 GPU，允许后仍保留软件标记。报告只记请求的窗口协议，不将其作为真实操作系统或显示器证据。
- [日志测试](../../tests/ci/markdown_probe_fixture_test.py)和[命令测试](../../tests/ci/markdown_probe_command_test.py)不需要 GPU。`extra-red.log` 复现三类漏检：末屏行号越界、重做后六格像素变化向量不同、辅助步骤误标物理输入。修复后，`python-{win,linux}.log` 两端各 21 项通过，包含 11 项本次新增测试和 10 项既有 Markdown 成本夹具。
- Windows 重新编译并通过 `markdown_structure_test`。`win-{dx12,vulkan}/report.json` 各自的程序哈希均与第 739 轮两轮回放一致。核对四条路径的完整输出和文档链接。DX12 这次 18 个重排帧产生 32 次布局，而 Vulkan 有 18 次布局；按呈现帧验证，不将布局次数当成帧数，也不由此推断性能结论。

## 2026-12-23 · 741 · C5 跨行富文本输入与删除

记录在 `build/devtools/r5/c5-741/`。

- `edges-red.log` 复现跨行选区切入粗体与链接时无法替换。`merge-red.log` 复现初版错放标题后缀、误删只有隐藏标记与一个行尾的选区。`join-red.log` 复现两侧粗体无法合并；`heading-red.log` 复现裸井号与新正文粘连使标题降为段落。改为[首末片段共用提取](../../src/markdown/editor_visible_lines.cpp)，[合行单独复核](../../src/markdown/editor_visible_merge.cpp)。不拼两条临时行再裁切，不重置整份文档。两端本来就安全的原文替换和跨行原文复制不变。
- [回放](../../tests/markdown/visible_lines_edit_replay_test.cpp)双向各 22,032 组；[边界测试](../../tests/markdown/visible_lines_edit_edges_test.cpp)含 16 MiB、混合行尾、标题接缝、转义、地址、组合字素和结构保护。双栏和[浮窗笔记](../../tests/studio/journal_visible_lines_edit_test.cpp)另验输入法事件、剪切粘贴、所有权与撤销分支。`suite-final.log` Windows Release 结构 323、头文件 133、Markdown 78、Studio 12，共 546 项通过。
- `fixtures-red.log` 复现漏掉或篡改新阶段未被发现，补入[有序证据校验](../../scripts/dev/markdown_probe_evidence.py)，Windows 21 项 Python 测试通过。最终版 `{repeat,final}-{dx12,vulkan}/report.json` 对应同一对程序哈希。Intel Graphics 150% 每次完成[十四帧跨任务操作](../../tests/markdown/visible_merge_probe.hpp)和 11 帧文件往返。新阶段核对呈现和状态，不是像素等价或物理输入。早期 `win1-*` 不计入最终结果。
- [B4](../../docs/studio.md#跨行富文本输入与删除的链接成本) 相对第 739 轮 Windows Markdown / Studio 各 +6,656 B，另九项窗口、两个无窗消费者的大小和归一化 PE 哈希不变。`b4/{pe-report,headless-compare}.log` 及归档清单验证了新对象的实际归属。未测正式安装包。
- Arch WSL2 的 `python-linux.log` 21 项通过。发现裸标题问题、宿主提交额度紧张后，中断了本轮旧版 `suite-linux.log`（退出 130）。修复后 `sync2.log` 核对暂存区范围 3,233 项一致。`suite-linux2.log.preflight` 的 32 次采样最高 2,207,360 KiB，低于运行中 WSL 所需的 2,350,000 KiB 预检门槛；冷启动 `suite-linux3.log.preflight` 的 20 次采样最高 3,399,736 KiB，未达到 3,800,000 KiB 的保守门槛。两次都没有启动新构建。待额度稳定后依次补跑 Markdown / Studio 90 项、WSLg X11 / Wayland 软件 Vulkan 成对回放、无窗 ELF 实链。不能用第 739 轮替代。当前 Windows 仅一块活动屏，异 DPI 双屏、拔屏和其他操作系统原生验收仍未完成。

## 2026-12-23 · 742 · C5 跨字重连写与缓存命中成本

记录在 `build/devtools/r5/c5-742/`。

- `joining-red.log` 复现阿拉伯文三个字母中间加粗时首字形 2318 而非整词对应的 2251，`ui-red.log` 复现附标单独停靠。修复[字素共享分类](../../src/core/text_marks_internal.hpp)、方向和[跨样式连写](../../src/renderer/text/text_rich_joining.cpp)。`zwj-red.log` 又复现首列含前导 U+200D 时第 3 字节仍拿到孤立形。改为看最后一个连接基字，`zwj-fix.log` 通过。每侧最多借四列，不声称完整双向排版。
- [字形对照](../../tests/renderer/text_rich_joining_test.cpp)含组合附标、断连和连字，另验 1,024 个交替字母有 10 个窗口、1,014 次缓存命中。命中时只读当前片段，下一次查找前结束借用；未命中走原生分派。容量 0、1、3 验证禁用、逐出与命中，清空后结果仍有自己的字形和字体。双栏 36 组实测能区分词中形和独立形。Windows Release `suite-borrow.log` 结构 323、头文件 133、Markdown 80、Studio 12；`text-borrow.log` 另有渲染器与 UI 各 20 项。Python `python-win.log` 28 项。
- [交替样式成本](../../docs/markdown.md#交替样式绘制成本)使用同一测试源码。发现单成员、两成员和四成员测试构建重链的 EXE 不同，不能按路径合并。保留 `paired1.json` 和交换顺序的 `reverse.json`。按两版均仅构建 Markdown、同一筛选条件重新运行 `paired-same.json`。两种首测项静态重画各 29/30 对下降，四阶段两版计数一致。另测 `wide-221.json`，Windows 第 221 → 742 轮 120 对超宽行未见一致改善。其他项目在编译，结果不作门槛。
- Intel Graphics 150% 下四成员构建 `{repeat,final}-{dx12,vulkan}` 共四次回放同一对程序。单成员重链后 `same-{dx12,vulkan}` 另核对新的一对哈希。每次核对局部读回、14 帧跨行操作和 11 帧文件往返，不把既有拉丁字形读回当成阿拉伯文字形像素证明。第 741 → 742 轮 [B4 对照](../../docs/studio.md#阿拉伯文连写的链接成本)以 `b4-final/` 为准，非初版 `b4/`。11 个窗口及两项无窗程序的归一化 PE 哈希均有变化。
- `sync-final.log.preflight` 24 次采样最高 2,906,372 KiB，低于冷启动条件，未启动 WSL2 或改写 Linux 暂存区。仅检测到一块活动显示器；异 DPI 双屏、拔屏和独立平台原生验证仍未完成。

## 2026-12-23 · 743 · B2 Windows 桌面链接与外置符号

记录在 `build/devtools/r5/b2-743/`，最终数据用 `all2/{links,runtime}.json`；`trial1` 仅单程序试跑。`all1` 是加固前的完整对照。

- [六组实验入口](../../scripts/ci/studio_msvc.py)只用同次 mcpp Release 构建，诊断重链不覆盖目标树。核准 14 条链接边、1,577 个不同对象。每轮 84 个 PE 和 MAP、14 份独立 PDB。回放前后检查暂存区，链接记录可独立留存但不能拿旧报告恢复执行。没有改普通 Release 参数。
- `member-red.log` 复现两份 main.cpp 互换仍通过，改为按[成员完整相对路径](../../scripts/ci/size_tools/studio_msvc_inputs.py)检查。`report-red.log` 复现回放期间替换 links.json 仍被接受，改为比对写入时的摘要。`budget-red.log` 补出唤醒和驻留峰值字段的缺口，[回放校验](../../scripts/ci/size_tools/studio_msvc_runtime.py)还拒绝伪装成慢帧的无效行。Windows `studio-tests5.log` 共 168 项，167 通过（含新增 34 项），1 项 Linux 驱动链接测试跳过。`architecture.log` 323 项通过。
- `verify1.log`、`verify2.log` 分别复核当次原图与对象、全部 EXE、解压 MAP、PE 节、PDB GUID / age、探测地址、回放日志与读回。`compare.log` 复核两次相同输入；五组非 PDB 的 70 个 PE 跨轮归一化哈希不变，四个 PDB 大小有变化。[实测](../../docs/size-experiments.md#windows-桌面链接与外置符号)中 Studio 普通版 3,345,408 B，显式 REF / ICF 节省 0 B；加 PDB 版 EXE 多 512 B，外置 15,757,312 B。18 个公共名称均能恢复，不含行号。
- 两轮每轮 168 个 Windows 进程：DX12 / Vulkan 合计 132 次首帧退出、24 次位图或 SVG 进程（72 张同后端读回对照）、12 次 Studio 注入。最终一轮 Studio 分别 314 / 344 帧，均完成单槽 13 轮竞争、播放隐藏与恢复。非成对性能或物理输入验收。
- `wsl-memory.preflight` 22 次采样最高 3,377,360 KiB，冷启动门槛 3,800,000 KiB 未满足，未启动 WSL2。Windows 仍只检测到一块活动屏。保留第 741、742 轮 Linux 验证缺口和异 DPI 拖放、拔屏、其他原生平台缺口。B2 后续需隔离全图编译参数对照、源码行及崩溃栈、干净安装和分发验证。

## 2026-12-23 · 744 · B2 Windows 桌面全图编译参数与链接峰值

记录在 `build/devtools/r5/b2-744/`。只在 `build/` 下的新副本加 profile，未改发行默认值。

- [隔离入口](../../scripts/ci/studio_msvc_profiles.py)经仓库 wrapper 单作业构建。`prepare.log` 首次误报成员的宿主缓存；只豁免有对应 `build.mcpp` 的四种精确文件。`cfg2.log` 和 `pilot-config.json` 验证四组配置；实际 CLI `cli-config.log` 和 `build/b2p744/configuration.json` 另走完整配置流程，每组 1,579 条 C++、11 条 C、10 个目标、1,562 个不同对象。CLI 快照比试跑多一个结构测试文件，不能当成同一实建。
- `cfg.log` 暴露 PlutoVG 链接顺序的变化。`order2/order.json` 固定第 743 轮对象、库、工具和参数，先按原序重链，再只移位这 11 个对象。14 项原序重现；移位后 14 项归一化哈希全部变化，6 项各 +512 B。[顺序实验](../../docs/size-experiments.md#只改链接顺序的对照)不计入优化收益。
- [桌面实建](../../docs/size-experiments.md#windows-桌面实建)使用 `build/b2r744/inputs.json`（6,229 个文件，`822e70f5…a969`）。`ship-size.log`、`verify-size.json` 记录 `/O1` 1,994.700 s，逐条核验 1,584 条编译命令、1,577 个不同 COFF 的 18,998 次引用与 14 次原始链接。Studio EXE / 单文件 ZIP 为 2,875,904 / 1,371,767 B。`costs-o1.json` 另验 14 次诊断重链、MAP 解压哈希和进程峰值。Studio 的 Ninja 链接动作 858 ms，独立重链 973.04 ms，两者范围不同。
- `model-1.log` 和 `ltcg-red.log` 复现 `/LTCG` 正常进度被当成警告、MAP 的 CIL 合成归属未识别。`model-2.log` 三对象实测重链核对 1,128 个函数行，其中 16 个归属合成模块。`costs-red.log` 复现诊断文件后改仍通过，已加[复核](../../scripts/ci/size_tools/studio_msvc_costs.py)。`studio-4.log` 的 239 项中 238 通过，Linux 驱动链接测试跳过 1 项，`size.log` 另有 8 项通过。
- `stamp.json` 复核第 743 轮 28 个原件：仅链接时间戳不同仍会使其中 5 对 ZIP 差 1–2 B。新增[内存对照和节分账](../../docs/size-experiments.md#zip-时间戳对照)，14 对归一化 ZIP 差异为零。`stamp-o1.json` 重新核对本轮 14 个原件、ZIP 及哈希。`studio-5.log` 共 241 项，240 通过，仍跳过同一项 Linux 测试。
- `architecture3.log` 唯一失败为新增结构测试漏登记 CI 清单。补入[目标清单](../../scripts/ci/architecture-header-targets.txt)后 `architecture4.log` 324 项通过，增加链接成本和 ZIP 对照的结构断言后 `architecture5.log` 再过 324 项。
- `verify-release.json` 和 `costs-release.json` 记录同一隔离副本的全新 Release，墙钟 1,856.902 s，选中对象 176,003,575 B。`pair.json` 在重读两组命令、对象、原始 EXE、直接导入及两种 ZIP 后，对照 14 个目标，`/O1` 分别减少 11.17%–14.09%。Studio 469,504 B 中有 377,344 B 来自 `.text`。这是两组中间结果，不是正式四组验收。
- `ship-gw.log`、`verify-gw.json`、`pair-gw.json`：`/O2 /Gw` 墙钟 1,869.058 s，同序 14 项均缩小，Studio EXE 减少 42,496 B、ZIP 减少 16,526 B。`tables.py` 独立复核两个对照表 28 行和同一批 Release。`ship-lto.log.preflight` 的 24 次采样仅 1,132,248–1,640,204 KiB，未达到本轮 3,200,000 KiB 的保守启动门槛。未启动桌面 LTO，不记作编译失败；额度稳定后须在同一副本补验。
- `costs-gw.json.log.preflight` 16 次采样最高 1,608,268 KiB，未达到 2,100,000 KiB，`/Gw` 的独立重链峰值仍待测，不影响已经实建的 14 个原件和体积对照。
- 本轮 Windows 从锁屏切换到解锁，仍为接电、单屏。`paired-runtime-1.log` 预检时与预期的锁屏环境不符，未启动任何窗口。保留三组原件，待完整矩阵后验 DX12 / Vulkan 回放和解锁时配对性能。不以单屏、模拟输入或 WSL2 抵扣异 DPI 拖放、拔屏及独立操作系统验收。保留第 741、742 轮 Linux 缺口。

## 2026-12-23 · 745 · C5 四种连写文字、硬换行与无窗链接

记录在 `build/devtools/r5/c5-745/`。Windows x64 Release，mcpp 单作业。第 744 轮的 B2 实验源码、配置和原件保持隔离。

- `shape-red.log` 复现首字或词中形错误。叙利亚文、N’Ko 和曼达文的首字分别为 2337、2145、10475，而整词为 2395、1007、10474；阿德拉姆文中间字为 2059 而非 2085。`ui-red.log` 和 `workspace-red.log` 复现附标前错误停点。加入[同文字上下文判断](../../src/renderer/text/text_cursive_internal.hpp)和附标分类后 `shape-first.log`、`workspace-first.log` 通过。保留每侧四列、首字形簇归属与 U+200C 断连。U+0860 只作分类和缓存测试。
- `breaks-red.log` 复现换行被吞、下一行字节缺失和 CRLF 内停靠。`columns-first.log` 复现多个前导连接符误判方向。修复[硬换行](../../tests/ui/text_hard_breaks_test.cpp)后，三种行尾、五种前缀、六种后缀和两套后端共 180 组。另核对 14 种输入符号的全部 38,416 种四字符排列。TextModel 按逻辑字素列上下移动，不再按字节数落入多字节字符。
- `rejoin-red.log` 复现删行后光标留在重组簇内部。改为整次替换后校正，但 `ime-red.log` 又复现输入法删除和提交之间过早吸附。现在保留临时字节位置，[提交与取消测试](../../tests/ui/text_composition_seam_test.cpp)覆盖有无预编辑、前后删除、附标、区域指示符、CRLF 与历史。不是系统输入法验收。
- `suite-final.log` 首次四套回归 546 通过、4 失败，均因 UI 测试清单超过 220 行。合并相邻注册行，不改行数限制或删测试。`text-dx12.log` 首次编译新增帧读回时，Win32 宏遮蔽滑块的 `min()`、`max()`，调整测试的头文件顺序后通过。`suite-release.log`、`text-dx12-2.log`、`text-vulkan.log` 为缩减步进代码前的通过记录。
- [B1 对照](../../docs/sdk-packaging.md#grapheme-walk-and-pe-alignment)使用第 742 轮 `b4-final` 作基准。**本轮** `b4-final` 是初版，两个无窗消费者都增 512 B。`b4-compact` 合并首尾连接符分支，`b4-walk` 改解码视图未进一步节省，未采用。`b4-scalar` 为最终版，首字符也在同一循环解码后判换行；两项均运行通过，成员和导入未变。初版按代码节单独解释大小的断言失败，改为逐节核对 `sections-b4-scalar.json`：相对第 742 轮两者 `.text` 虚拟大小实际增加 176 B、文件占用不变，Notebook 的 `.pdata` 虚拟大小减少 24 B，文件占用少 512 B。不是正式 SDK。
- 最终 Windows `scalar-dx12.log`、`scalar-vulkan.log` 各 44 项（UI 23、渲染器 21）。`atlas-scalar.log` 要求全部 15 组原生字形通过。`pixels-scalar.json` 复核 Intel Graphics、`software=0`、无回退、两条路径各 15 组[读回](../../docs/markdown.md#四种连写文字与硬换行)。逐组基准与富文本的 RGBA 差异为零，孤立形与基准的墨迹差异 24–743 像素。不宣称两个后端的整帧逐字节相同。
- `suite-scalar.log` 最终 550 项：结构 324、头文件 133、Markdown 81、Studio 12。Markdown 回放含 32 组格式化与剪切、64 次有向选区核验，以及每种文字 12,000 个附标跨 CRLF 合并和历史恢复。`python-md.log` 28 项、`python-members.log` 1 项通过。四版无窗实链输入中只有 UI 库变化，最终测试后重读五份库的 SHA-256 与 `b4-scalar` 记录一致。
- `measure-pe-b4-{final,scalar}.log.preflight` 两轮各 12 次采样，最高分别 1,863,120、1,841,904 KiB。未达桌面重链 2,100,000 KiB、LTO 3,200,000 KiB 或 WSL2 冷启动 3,800,000 KiB；本轮 11 项桌面 PE 对照未启动，不是构建失败。`win-scalar.log` 接电、本地锁屏、单屏。保留第 741、742 轮 Linux 缺口，未验实体输入、异 DPI 跨屏、拔屏、独立 Linux 或 macOS。

## 2026-12-23 · 746 · C3 / C5 双向视觉坐标与 B1 体积

证据根 `build/devtools/r5/c5-746/`。保留 UTF-8、字形向量和源索引的逻辑顺序，不反转文档。左右键仍按逻辑顺序。

- `visual-red.log` 编译遇到指定初始化顺序错误；修复测试后 `bidi-red.log` 复现绘制位置、两侧点击与 Markdown 源栏字形错误。`levels-first.log` 复现希伯来附标多出一列。加入共享附标判定后 `bidi-second.log` 三项通过。`marks-red.log` 又发现文字下方误触链接，DirectWrite 的 U+05B8 在 1× 时中心 60.31，越过基字范围 22.81–48.28。修正簇内笔位后中心约 34.84。`emoji-red.log` 复现肤色表情后接 RTL 时误选左侧，改按表情自身的视觉范围判断。
- [段落解析和行级重排](../../docs/renderer-planning.md#implicit-bidirectional-layout)用固定 Unicode 15.1。`unicode.log` 全部 1,114,112 个码位、1,200 个边界、4,800 B 表。`python.log` 验 Markdown 与 SDK 102 项，含临时 ZIP/TAR.GZ 解包核对 Unicode 许可。不含正式发布、非 SDK 旧版归档验证。
- 区间表优化前 `suite.log` 四套 552 项（结构 324、独立头 134、Markdown 82、Studio 12），`text-dx12-final.log`、`text-vulkan.log` 各 46 项。`text-dx12.log` 是附标和空白点击修正前的初验，不用作最终结果。
- [无窗实链](../../docs/sdk-packaging.md#bidi-and-headless-links)对照第 745 轮 `b4-scalar`。`b4-visual` 两项均 +512 B，`b4-intervals` 恢复原大小；`sections-b4-intervals.json` 复核六个 EXE 哈希及节表。`measure-headless-b4-{ranges,compact,table}.log.preflight` 三次未达启动门槛。系统本次开机时间 14:24:08；恢复后重新检查进程和额度，未沿用断开的操作句柄。`win.log` 接电、解锁、非远程、单屏。
- 桌面 `b4-intervals` 的构建中断；确认原句柄和进程消失后以新目录 `b4-final` 重试。mcpp 报告丢弃未发布的编译单元。`b4-final/pe-report.log` 和 `comparison.json` 最终验证 11 个 [Windows PE](../../docs/studio.md#双向视觉布局的链接成本)、22 份 MAP 哈希和链接来源。相对第 742 轮的合计差额 +15,872 至 +22,016 B，直接导入不变；不是第 745 轮单独成本。
- 最终区间表版 `final-dx12.log`、`final-vulkan.log` 各通过 UI 24、渲染器 22 项。`pixels-intervals.json` 复核 Intel Graphics、无软件适配器、无后端回退。各后端 15 组连写字形、6 次希伯来附标中心检查、3 组[整行读回](../../docs/markdown.md#双向文字的绘制与选择)；视觉参考差 0，错误顺序和错误数字对照均有显著差异。输入和三种布局缩放不代替 T4 / T5。
- 最终四套 `final-suite.log` 552 项通过（结构 324、独立头 134、Markdown 82、Studio 12）。`win-dx12/probe.stderr` 在 `visible_break` 步骤 16 报 `focus or composition`、退出 4，未进行文件往返。随后 `{check,repeat}-{vulkan,dx12}` 的四次成对回放通过，`win-recheck.log` 用检查器重读日志，重验两份 EXE 摘要（`590c442a…`、`880d50b9…`）。Intel Graphics、150%，每次含 14 帧跨行合并、23 帧断行、11 帧文件重开。首次失败原因未定位；不是物理输入或真实 IME 验收。

## 2026-12-23 · 747 · B2 链接峰值与 Linux 补验

- `build/devtools/r5/b2-744/costs-gw.json`（`8954d77a…fa5d`）补齐第 744 轮 [`/Gw` 的链接峰值](../../docs/size-experiments.md#windows-桌面实建)。重读原有 `verify-gw.json`、14 个暂存原件和日志、解压前后 MAP。不是 LTO、运行或分发验收。
- `build/devtools/r5/c5-746/arch3.log` 核对 Arch WSL2 暂存区：冻结 4,312 项、同步 123 项后差异为零。`linux-2-python.log` 的 Markdown 夹具 28 项通过；`linux-2-test.log` 止于 18 分 10 秒构建完成，不计 Markdown / Studio 测试通过。`arch-747` 只有复核脚本和清单，没有十套测试通过记录。

## 2026-12-24 · 748 · C3 / C5 括号、镜像与分配成本

记录在 `build/devtools/r5/c5-748/`。Windows x64，mcpp Release、单作业。本轮以下为引入显式控制符之前的对照。

- `bidi-red.log` 复现 `א(1)` 两个括号都未镜像及加粗片段失去上下文，`ucd-red.log` 有 14,514 行不符。加入[配对与方向分段](../../docs/renderer-planning.md#paired-brackets-and-mirroring)后 `bidi-first.log` 通过。`unicode.log` 复核 128 项配对字符、428 个镜像映射，共 1,712 B。`ucd-final.log` 固定基向字素投影 91,592 行无差异，排除的 115 行没有算通过。
- `tabs-first.json` 与 `tabs-final.json`：连续制表符的 L1 回扫限定到上次重置之后；每次启动进程处理四行，排除第一次后取三次中位数。每行 4,096 个制表符由 606.7 ms 降至 55.7 ms。包含进程启动和管道，不是帧延迟。
- `fixed-dx12.log`、`fixed-vulkan.log` 各 48 项通过。Intel Graphics、非软件、无回退；每后端三种缩放 × 普通/加粗的括号读回与预期差 0，左右单独故意画反的对照至少差 123 像素。`ci-fixtures.log` 共 491 项，跳过 7。`arch.log` 结构 323 通过 1 失败、独立头 134 通过；像素测试入口 62 行超过 60 行限制，缩到 59 行后原 `renderer_source_structure_test.exe` 退出 0。

### 748 · 显式方向与隔离

- `controls-baseline.log` 以旧版逐字素复现 6 行。`Alef 1 - U+0308 1` 原为 1222，改按标量先解析 W1–I2 后投影为 1212；带 RLI 的 `A b C` 原为 00000，修正为 00200。`controls-first.log` 通过 6 项，另含 16,384 个未闭合 FSI、嵌入深度 125 / 隐式级别 126、嵌套隔离和控制符跨段干扰括号镜像的用例。
- [Unicode 逐标量验证器](../../scripts/dev/check_text_bidi_scalars.py)使用原始 15.1 两份输入及固定摘要。`scalars-first.log`、`scalars-final.log` 两次均通过 91,707 + 770,241 项标量 L2 和 91,592 项字素投影。后者单独统计，不加到官方行数；自动基向是显式调用 P2/P3 测试，不改默认方向。`cli-fixtures.log` 9 项 Python 离线夹具通过。
- `cost-red-2.log` 用交替方向段复现频繁申请整段缓冲区：输入四倍，普通 C++ 申请量为 14.86 倍。[限制分析结果数组](../../src/renderer/text/text_dwrite_analysis_win32.cpp)后降至 4.01 倍，`verified.json` 验 `all-dx12.log`、`all-vulkan.log` 中的请求字节数相同。5,120 个字形由 193,925,551 降至 4,862,383 B（−97.49%）；不是 RSS、DirectWrite 内部堆或延迟。以上两份日志分别通过 51、62 项，后者多 11 个结构测试。两次用 Intel Graphics，无回退，各验 6 组括号读回。
- `rich.log` 6 项含双栏粗体跨 RLO 的正反向剪切和恢复；`md-arch.log` 原单项结构通过。随后 `edges-red.log` 复现极窄行在零宽控制符前后多折空行，以及 Markdown 将 RLI 和肤色修饰符合并。`edges-first.log` 两项均通过。`cost-red.log.preflight` 和 `controls-red.log.preflight` 因其他构建正在运行未启动，不记作测试失败。
- `measure-pe.log` 首次重链后按对象检查失败。重读两轮 22 份 MAP 确认，9 个非富文本程序中来源为 `text_rich_measurement.obj` 的两行恰为 `std::vector<BidiShapeSpan>` 析构函数和对应展开记录。以原始修饰名同时核对函数和展开记录；只有 Markdown、Studio 应有 `measure_rich_text`、`append_rich_piece` 函数，不改链接选项。

### 748 · 最终回归

- `final-dx12.log`、`final-vulkan.log` 两端各 62 项通过（结构 11、UI 25、渲染器 26）；字素组合由 14⁴ 扩为 19⁴ = 130,321。`final-verified.json` 复核各端 35 条 Intel Graphics 非软件且无回退，括号六组正确参考均差 0 像素，单边错误对照差 123–491 像素。两端 5,120 字形累计请求均为 4,862,383 B。`scalars-release.log` 复验 861,948 项标量和 91,592 项投影无差异。`final-suite.log` 四套 553 项通过（结构 324、独立头 134、Markdown 83、Studio 12）。
- [两项无窗链接](../../docs/sdk-packaging.md#bidi-and-headless-links)按 `sections-break.json` 复核。`b4-walk` 只解决了前瞻开销，不是最终版。保留单独删除控制符的能力后 `b4-break` 较第 746 轮均 +512 B，实际变化库是 UI 和 Markdown。`measure-pe-final.log`、`b4-final/comparison.json` 验 11 项[桌面程序](../../docs/studio.md#双向视觉布局的链接成本)、22 份 MAP、13 个对象边界，直接导入不变，增量 +15,360–16,896 B。

## 2026-12-24 · 749 · B4 五程序实链

- [报告与比较](../../docs/component-lab-baseline.md#五个程序的链接检查)保留同版 schema 1；schema 2 核对 Windows x64 MSVC Release 的五个入口、两渲染后端、包与系统库、COFF、无嵌入证书表、暂存件与原件一致。`--maps` 额外验证重链和场景函数隔离，不运行诊断 EXE。Phase G Windows Release 添加了[独立步骤](../../.github/actions/component-lab-size/action.yml)，尚未运行远端 CI。
- `build/devtools/r5/b4-749/` 下的 `red.log`、`scene-red.log` 分别记录旧比较器/缺证书检查和串换场景输入的失败。`python.log` 暴露比较器的 AST 导入检查，`after-import.log` 又发现默认实参提前绑定旧的 Studio 消费者集合；改为调用时取值。`final-python.log` 运行 10 + 12 + 6 + 241 项，268 通过、1 跳过。`architecture.log` 11 个现有结构程序重跑均为 0。
- `build/size/20261224T051234.607934Z`、`20261224T051436.836636Z` 两次本地增量实建。`verified.json` 复核这两次和 M2a、M2b 共 20 个 EXE、20 份单文件 ZIP 与新两次 10 份 MAP。`compare.json` 返回 0，五项归一化哈希相同，`historic.json` 返回 1 仍有 `hello_window` +108,032 B；`mix.log` 返回 2，拒绝拿旧报告和新报告混比。没有同版历史 MAP 和对象，不推断历史归因。

## 2026-12-24 · 750 · M1 虚拟滚动定位

- [Driver::scroll_to](../../docs/frame-observation.md#定位虚拟列表)只通过当前帧父索引与 TestApp 公共路由工作。Win32 Release `build/devtools/r5/m1-750/scroll-first.log` 测试驱动 6 项通过，十万行树样本 15 次滚轮、末帧 12 个节点。覆盖已预载但不可见、末次滚动后才可见、同名、遮挡、指针捕获、拒绝及容器变歧义。`scroll-arch.log` 新模块结构守卫通过。只记 T1。
- `build/devtools/r5/arch-747/a750.log` 对照 7,907 项 Linux 广范围输入，私有旧暂存区多出 10 项，另有 136 项差异含两份第三方 README。审计拒绝同步，未删除旧文件。保留第 731 轮十套验收缺口。另为文字、Markdown、Studio 和测试驱动冻结 4,394 项，完整包含第 746 轮 4,312 个路径，不作为广范围同步成功的证据。
- `build/devtools/r5/m1-750/f750.log.preflight` 的 12 次预检均检测到其他作业，未进入定向审计、同步或测试。后续先用 `focused.ps1 -Revision 750 -Stage audit -Run <新名称>` 重验冻结清单，仅在无过时项、逐项复核差异后允许同步。Linux 暂存盘在 E:，日志和编译数据库在 D:；D: 可用约 1.5 GiB，暂不开始新的 Windows 全图或 LTO 实验。脚本语法检查、Phase G YAML 解析、文档路径和 `git diff --check` 已通过。

## 2026-12-24 · 751 · I2 同帧 Grid 轨道检查

- [采样](../../docs/frame-observation.md)随主副窗实际布局记录动态 Grid，默认预算为零。重测替换旧值，最终按节点顺序绑定，不二次布局；预览投影不携带轨道明细。`build/devtools/r5/i2-751/` 下 `observation-limits.log` 5 项、`panel-first.log` 1 项、`guard-2.log` 两项通过；`existing-guards.log` 另重跑 11 个既有程序。`markers-red.log` 和 `source-red.log` 复现隔离漏检及正控失配，修复后 `source-green.log` 7 项、`header-fixtures.log` 16 项通过，`sdk-headers/verified.json` 核对 460 个头文件副本和包含闭包，非发布 SDK。
- `native-first` 和 `guard-1` 因其他作业未通过预检。`native-2-build.log` 五包构建成功，首次核对误将 DLL 部署位置当作原始输出；按 result.json 和 placements.list 复核两处哈希一致后重用该次构建。`probe2-artifacts.json` 验 8 EXE + 1 DLL，`probe2-verified.json` 验 [Inspector](../../docs/frame-inspector.md#i2-grid-轨道检查) 新旧两入口在 Windows Intel Graphics DX12 / Vulkan 均无软件回退。Grid 各两窗三个交点共 12 个像素，另验面板 F6 命令、Progress 25% / 75% 和时间线。只记 T2，不代替工具窗像素、输入设备和异 DPI 双屏。
- [B4 五程序](../../docs/component-lab-baseline.md#i2-grid-关闭时的五项对照)：`maps-751.log` 实建，`compared-751.json` 比较第 749 轮末版，十件 EXE、ZIP 与 MAP 逐一核对。初查按对象名误报，复核 `GridElement` 类型描述和标准库函数及展开名后，未发现轨道采集专用符号。`.tls$` 行各为 625 B，导入无变化，EXE −512 至 +512 B。不冲销 M2a 历史超限。
- `m1-750/f750b.log` 审计 74 项差异，`s750c.log` 同步后主机新增测试，未通过末尾主机复验。新冻结 4,524 项含旧 4,394 条路径，`a751.log` 核对 51 差异、0 过时，`s751.log` 私有备份后同步并复验 0/0。`python751.log` Arch WSL2 72 项通过。`grid751.log` 单任务编译到 145/648 后，宿主提交余量降至 331,504 KiB；`grid751-monitor.log` 只向核实的本次 ninja 发 SIGINT，退出 1，源文件复验无差异。没有执行到 Linux C++ 测试。冻结输入再变须另立清单；不替代第 731 轮十套广范围验证。

## 2026-12-24 · 752 · C3 / C5 视觉光标与方向键

- [共享接口](../../docs/renderer-planning.md#caret-affinity-and-visual-movement)在命中结果末尾增加亲和，保留四参数定位；公共调用方和库需统一重编。`build/devtools/r5/c5-752/ui-bidi.log` 重编 380 步，Windows Release UI 两项通过；`renderer-first.log` 再编 325 步，单行和跨行两项通过。软折行处理基于已有行、列、度量和布局原点；验证同字节异坐标、同坐标异字节、方向控制、数字、空行、错参及选区外缘。不是 GPU 像素验收。
- [Markdown](../../docs/markdown.md#双亲和光标与视觉左右键)把亲和绑定到当前修订、栏位、逻辑锚点与头，不把渲染状态带入编辑器历史。普通左右键区分视觉边缘与逻辑回退，纯 LTR 内部复用原有移动。表格预览按格处理；Ctrl、矩形、预编辑与超宽原文保留旧路径。`markdown-first.log.preflight` 与渲染器构建重叠，预检拒绝，未执行测试。
- `sdk-headers/verified.json` 核对新复制的 462 个头文件与包含闭包，较 751 新增两份、另改两份。Windows 离线夹具 16 项头文件、9 项双向语料、28 项 Markdown、7 项 Inspector 隔离通过。`existing-guards.log` 只重跑 8 个原有结构程序，不能抵作新守卫的构建结果。
- `markdown-2.log` 通过 8 项，含 [边界与折叠](../../tests/markdown/rich_bidi_boundaries_workspace_test.cpp)、[双栏视觉步进](../../tests/markdown/rich_bidi_navigation_workspace_test.cpp)、64 次点击与 64 次拖选、四种文字 32 组格式化与剪切往返。`suite-first.log` 重新构建后通过 560 项（结构 326、独立头 136、Markdown 85、Studio 13），包括 Grid 观测、[视觉模块守卫](../../tests/architecture/ownership/markdown_visual_structure_test.cpp)和 [Studio 并排图表焦点](../../tests/studio/stream_rtl_focus_test.cpp)。`verified-windows.json` 按测试名和日志哈希核对，加上 UI 和 Renderer 共 564 个不同程序；不重复计入 8 项。测试采用 TestApp 事件和绘制命令，不含物理键盘、系统 IME 或独立桌面验收。
- `manifest-752-6074b85ad7f355a5a7a36382d0a3da283fda1a87ea2582a63aecc7bc9e3bf69d.json` 冻结 4,543 个定向输入，包含 751 的全部路径。另有主机构建，D: 余量约 1.76 GiB，未启动本版 Linux 同步、长编译或 11 程序重链。后续先以 `focused.ps1 -Revision 752 -Run <新名称> -Stage audit` 再审计，需核对差异并备份，旧轮 PID 和工作范围不可复用。第 751 轮五项体积数据不代表本次视觉光标改动。

## 2026-12-25 · 753 · B4 复核与通用文本输入

- 第 752 轮[桌面链接](../../docs/studio.md#双向视觉布局的链接成本)与[无窗对照](../../docs/sdk-packaging.md#bidi-and-headless-links)已补。此前两次电源预检退出，一次等待未就绪；在交流供电、无冲突任务及三次可用提交额度达标后，`build/devtools/r5/c5-752/b4-new.log` 实建，前后校验同一份 4,543 项清单。对照第 748 轮 `b4-final` 与 `b4-break`。核对 22 份桌面 MAP，11 个直接导入列表不变；8 个文件等大、日期 +512 B、Markdown 与 Studio 各 +15,360 B。两项无窗消费者实跑，大小、导入、9 / 21 个保留成员与归一化哈希不变。原始记录 `b4/{pe.json,comparison.json,headless/report.json}`。不将版本间全部差额归到光标，不抵 M2a 或后续输入框接入。
- 第 753 轮 `build/devtools/r5/c5-753/red.log` 先在旧实现上复现三项失败：方向交界的候选框侧别、纯 RTL 边缘误作逻辑步进、副窗点击未建立正确的选区与候选框。通用输入改动在旧版复核结束后才并入。SDK 副本 `sdk-headers/verified.json` 核 463 份头文件与包含闭包，新增副窗声明叶，另改四份；不是发布 SDK。旧结构程序重跑八项的 `old-guards.log` 不计作新版构建。
- [通用输入框](../../docs/native-text.md#visual-arrows-in-text-inputs)通过同一套视觉停点处理点击 / 拖选、左右、Shift、选区收拢和候选框。预编辑暂时接管，未写入就取消时恢复原边。显式命令、方向键前缀、无布局或绑定到另一模型分别保留对应行为。动态副窗依附自己的元素宿主；[键控叶失效](../../tests/ui/text_window_binding_lifetime_test.cpp)在释放状态前取消预编辑、撤销绑定。[剪贴板](../../tests/ui/text_clipboard_reentrant_test.cpp)跨回调再核对焦点、模型、文本、选区与修订；写出后若目标已变不继续删除。主副窗读写两方向各八种情况，另测两个副窗交错拖动与焦点释放。
- `green.log` 29 项通过，含 3 项红测；期间主机时间跳变，不能用耗时估算性能。补入 CRLF、软折行默认侧、绑定生命周期、剪贴板重入用例并复验。冻结 `manifest-753-68be3d021e82a1f1cc83a9f03f1935fc3db03b42e26e210069332dd3a4c6d8be.json` 共 4,556 项，含 752 全部路径。`green2.log.preflight` 因其他编译未启动；`ui-and-guard.log` 以 Release 单任务重编，31 项 UI + 10 项文字结构全部通过。`verified-ui.json` 复核程序名、41 份 EXE 与日志哈希；六组 Python 共 39 项通过。未以旧版数据替代。
- `prebuilt-ui_source_structure_test.log` 对应的旧可执行程序返回 136，旧守卫仍要求测试剪贴板绕过窗口上下文。当前守卫逐项要求剪切、复制与粘贴均委托到上下文；源文本复核该分支的 16 个表达式及行数通过，不能代替重编。`isolated-guards.log.preflight` 因其他项目构建未取得空闲窗口，未启动独立结构复验。D: 余量低于常规构建门槛，未执行本轮新 B4、常规完整结构与独立头套件或 Arch WSL2 同步。WMI 仅见一块活动显示器；模拟事件不代验真实输入法、异 DPI 拖放、拔屏及独立操作系统。
- 追加 `isolated-guards-2.log.preflight` 仍未取得空闲窗口；未运行编译。两份预检记录均保留，下一轮以新名称重试。源码清单复核、44 项文件行尾、六个新增 UI 测试登记、结构测试登记及八份文档 922 个本地路径通过检查。

## 2026-12-25 · 754 · Windows 隔离复测与超宽行方向上下文

- D: 低于常规与 B4 重建门槛。未清理用户文件，在 E: 本地 NTFS 上另建仅当前账户访问的工作目录，路径记录在 `build/devtools/r5/c5-754/workspace.txt`。`snapshot.py` 读取工作树实际字节（含未跟踪输入），不带 `.git`、构建目录或个人配置。第 753 轮 8,137 项 SHA-256 `b39a2c850b7077b1a99728518d745489dcf7d8d63039ab36f1d54d877d8c8c64`，另核冻结清单 4,556 项。绝对路径变化，不能拿这个副本的 PE 差额直接归因于源码。
- 第 753 轮隔离重编：独立空 mcpp home 离线没有初始化提供程序，`guards1.log` 未编译。改用已安装的 mcpp 和离线工具链，在 E: 独立目录中通过 `scripts/dev/test.ps1` 运行九个指向真实源码的包装入口，全部通过（`guards2.log` SHA-256 `4614b0858c3b7fca3f0101113f31bf2bf7743e992f966b150613c5ea9e1eec4b`，`guards2-verified.json`）。含旧版报 136 的 UI 源码守卫、架构登记、运行时隔离及按窗输入。此次设置缓存路径的参数被 mcpp 忽略，后续隔离验证改用 `MCPP_BUILD_CACHE=local`。未用这些程序替代完整结构和独立头矩阵。
- 第 754 轮新增 [TextBidiWindow](../../docs/renderer-planning.md#horizontal-bidi-windows)，不保留整行，也不为整行构造字形。普通段尾和软折行继续执行各自的 L1，水平裁切不再额外重置末尾空白。[Markdown](../../docs/markdown.md#超宽行的方向上下文) 共享局部方向级别，绘制直接消费测量，选区和指针使用相同坐标。64 KiB 上限在扫描前检查。预编辑草稿、跨片视觉按键与超限行不是本次已解决范围。
- 首次隔离 Renderer Release `focused1.log`：5 项通过、1 项未过。新用例把 U+0483 当成已合入前一个字素，但现有分段表单列此符号，整段既有固定预期及 `--scalars` 均为 `112110`。将窗口的预期由 `21` 更正为 `211`，增加独立原生镜像、混合方向、缓存、非法 UTF-8 用例，并推迟多段拼接所需的分配。首次构建的 `corpus-initial` 保留原件：离线 Unicode 15.1 逐标量 861,948 项及固定基向字素投影 91,592 项通过。语料验证共享 L1 / L2，不是窗口测试或设备验收。
- `manifest-754-84403f86679623231c221698bda4368a7d0dd44c8032be84f2b8ecf18f1dfef0.json` 冻结 4,564 项，包含 753 所有路径。隔离副本 8,143 项原始字节清单 SHA-256 `277b30ed2a68725a455ed74a5dc3ed2fb64dd0ec856727362afb5ee3957bfc27`，两版副本分别复核通过。`sdk754-final/verified.json` 校验 465 个头文件与包含闭包；Markdown 28、双向语料 9、SDK 头 16 项 Python 夹具通过。三个新入口登记、32 个变更文件行尾检查通过。`prepare-b4.py` 仅核对两个无窗消费者配置重定位并准备第 753 轮隔离脚本，未重链；仍缺两版 B4、Arch WSL2 及独立设备矩阵。WMI 仅报告一块活动显示器。
- `focused2`、`focused3` 两次未取得连续空闲样本；`focused4.log` 以独立 Release 包装入口重编当前工作树用例，7 项 Renderer、5 项结构及 1 项独立头全部通过；`focused4-verified.json` 复核程序名、源码和 EXE，日志 SHA-256 `28791948e0d3caac3a8bf9622bd44f6f3f88f1a6907a34a7816909042c1e5d27`。包括窗口字节边界、切片外隔离与括号、片尾空白、单段镜像和多段重组。另核架构 327、独立头 137 项发现清单与 CI 一致；Markdown 登记 86 项。计数不等于运行。
- 随后的 `md3.log.preflight` 因可用提交余量不足未放行，现场一度只有 252,688 KiB，D: 仅余约 635 MiB。未编译 Markdown / PaintList 集成，也未实跑 [TestApp 双栏用例](../../tests/markdown/wide_bidi_workspace_test.cpp)。资源恢复后先 `python -B build/devtools/r5/c5-754/snapshot.py 754 verify` 核副本；`trial.ps1` 的 `md754` 仅编译 19 个单元，`p754` 仅供行与 PaintList 定向检查。仍以 `754` 副本中 `scripts/dev/test.ps1 --profile release -p tests/markdown wide_` 等真实套件结果为准，勿借用旧对象或覆盖记录。

## 2026-12-25 · 755 · Markdown 预编辑方向与候选框

- 第 754 轮副本再次核对 8,143 项原始输入和 4,564 项冻结输入。`wide754a.log.preflight` 共记录 112 次，提交余量低至 85,000 KiB；预检 PowerShell 报 `Stack overflow` 退出，未生成编译日志。没有实跑第 754 轮 `wide_`。
- [三段方向解析](../../src/renderer/text/text_bidi_display.cpp)按替换后的逻辑段落处理片外覆盖、隔离和括号，先检查总预算和 UTF-8，跨段沿用原有字素状态，不连接整段或持有借用视图。[布局快照](../../include/cgpui/ui/text_composition_layout.hpp)复用测量与折行，绘制命令仍自持文本和行。普通输入框的组合绘制、[Markdown 活动栏](../../src/markdown/workspace_preedit.cpp)和表格使用同一接口。选区跨片时剔除被覆盖的控制符；平台仍获得原文切片，起点框与候选框分别比较，只有内部光标改变也刷新。
- 目录 `build/devtools/r5/c5-755`。`manifest-755-b42d6449e856e5037f448a952149ac2aa94cfc00f2229da2d10f838b7cd57d89.json` 核对 4,578 项，涵盖第 754 轮所有路径。E: 新副本 `755.json` 源文件 8,154 项，原始字节清单 SHA-256 `9b91cbf514e5f63c5bd11ad0d51dae530f6f0cfe1e1885aabb62e7e048ff9b5a`，与工作树分别复核。`sdk755/verified.json` 验证 466 个 SDK 头和包含闭包，较上版新增一个头，另改两个。Python 夹具 Markdown 28、双向语料 9、SDK 头 16 项通过。结构 328、独立头 138 与 CI 清单一致，Markdown 88；发现数不是运行数。
- 独立对照 `755-icu-reference.json`：本机 Windows ICU 72.1.0.4 比较 12 组分段预期、4 组跨片反选的方向奇偶，15 组一致。`א(1)\u0483a` 的右括号后组合标记不同，另核 Unicode 15.1 `BidiCharacterTest.txt` 第 85–88 行，系统 ICU 在四组也都给出与标准相反的末位奇偶。未按该系统实现改写预期。此对照没有调用新版 C++，不算 Unicode 回归通过。
- `focused755a.log.preflight` 120 次可用提交余量 282,792–2,133,884 KiB，始终不足 3,100,000 KiB，预检拒绝，未开始编译。D: 仅余约 408 MiB，另有项目在编译，WMI 仅一块活动屏。未启动 WSL、未清磁盘、未停其他进程。待资源恢复，先 `python -B build/devtools/r5/c5-755/local-manifest.py --check 755` 再单任务运行 `trial.ps1 focused755b t755 ./guards all 3100000 120`（当前工作树 61 个实现单元、20 个测试入口）；`md755` 的 22 个单元仅编译。另用 `snapshot.py 755 verify` 核对 E: 副本，跑完整工程 `scripts/dev/test.ps1 --profile release -p tests/markdown wide_`、表格与 UI、结构、独立头及新版两套 Unicode。B4、无窗、物理 IME、异 DPI 拖放拔屏、独立 Linux 与 macOS 仍待测。

## 2026-12-25 · 756 · Windows SDK 归档选项与解包成本

- 修改前复核 755 工作树 4,578 项，隔离副本核对 8,154 + 4,578 项。新建 `tf755` 只引用第 755 轮 E: 副本，不随本轮脚本变化。`focused755b.log.preflight` 135 次提交余量 693,360–1,684,448 KiB，未达到 3,100,000 KiB，未启动编译。资源恢复后优先 `python -B build/devtools/r5/c5-755/snapshot.py 755 verify`，随后用同目录 `trial.ps1 focused755c tf755 ./guards all 3100000 120`，另验完整工程。勿要求当前脚本仍匹配旧清单或用新旧对象混链。D: 余量仍低于原仓库重建门槛，WMI 一块活动屏，未启动 WSL。
- [Windows SDK](../../docs/sdk-packaging.md#optional-windows-sdk-compression)可选 `-ZipMethod deflate-9`，独立输出；默认、Phase J 应用仍为 stored。SDK 组件、脚本的干净工作树前置条件、清单和安装路径规则不变。通用归档器以 1 MiB 分块写 ZIP。`sdk756tests.log` 中 `sdk_*test.py` 109 项通过，含写包、旧字节对照、2 种 SDK 目录、组件与 SHA-256 旁文件。用 Windows PowerShell 对同两项路径与旁文件测试另跑通过。只执行参数段及归档段，不是整包工作树构建。Windows 主机上以相同夹具对照第 755 轮归档器，Windows/Linux/macOS 目标各 Debug / Release 共六组默认 CLI 归档和内容清单哈希一致，不代替其他 OS 原生验证。
- 第 704 轮 `stage` 两组各缺 265 个文件，首次核对拒绝，未拿当前源码补齐。原始 ZIP 与当轮实际消费的 `Local SDK` 完整保留。以 `offscreen.json`（SHA-256 `fcaf255afaf89ed3a74217a8744e06a857e100737ac2118507f11184d22ca507`）逐一核对两棵安装树的 472 / 486 项，再用[配对工具](../../scripts/ci/sdk_zip_benchmark.py)各做 4 对交错写包与解压；四个 ZIP 各次分别复现 704 与 720/721 的历史 SHA-256。离屏下载 159,100,044 → 26,922,749 B；打包中位 411 → 17,490 ms，Python 热解包 241 → 485 ms。另测离屏两种写包的 Python 跟踪分配峰值 3,146,311 / 3,010,967 B，不等同系统内存；单项最大 93,689,226 B。
- 系统 bsdtar 3.8.9 与 PowerShell 7.7.0 Expand-Archive 各验基础 1 对、离屏 4 对，共 20 次，内容全部一致。离屏中位 238 → 298 / 1,046 → 1,147 ms，含进程启动，不含逐文件核验、清理；共享宿主有其他任务，不是隔离性能门槛。模块对象版本 0.0；同目录清单版本 1.2.7。压缩确实增加写包与解压时间，保持显式选择。未改变已发布资产，未证明 EXE、安装体积、独立干净构建或跨机器成本。
- 本轮校验入口 `python -B build/devtools/r5/b4-756/verify.py`，记录 `record.json` SHA-256 `f37239e8ad4c850782f44f09c0ab1428337a569e3105a40aed5e95c5c78ad01c`。E: `zip756/benchmark.json`、`zip756/summary.json`、`zip-native756/report.json`、`sdk756tests.log` 分别记录原始时间、峰值、外部解包和测试；清单完整性、脚本边界、登记（结构 329、独立头 138）已审查。[新增 ZIP 结构守卫](../../tests/architecture/ownership/sdk_zip_structure_test.cpp)仍须与既有 C++ 矩阵一起编译实跑。

## 2026-12-25 · 757 · Vulkan 逐图像局部重绘接入

- 第 755 轮隔离副本 8,154 项原字节、4,578 项定向输入复验一致。`focused755c.log.preflight` 75 次提交余量 273,476–1,740,312 KiB，PowerShell 在 Get-Process 预检中报内存不足，未启动 mcpp。新增轻量第一道预检（通过后仍需原 WMI/进程门槛），`win757a.samples` 64 次仅 199,480–1,087,048 KiB，未进入 `focused755d`。D: 余约 455 MB，WMI 一块活动屏，未启 WSL。更改性能计划与矩阵前复核第 756 轮记录哈希及 20 次解包证据，未改旧记录。
- [P6](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#p6按交换链图像局部重绘) 默认关闭。普通 WSI 建链才锁存开关和禁止裁掉遮挡区；第二个兼容通道从 PRESENT 布局开始，局部清除且逐绘制取剪裁交集，完整视口和全图读回不变。捕获上传后的实际网格，比较顺序、有效范围、顶点及相对拓扑；按真实图像索引消费旧槽，只有正常呈现并完成可能的读回才发布。未支持帧不留历史；提交/录制/获取/呈现失败以及重建均有失效路径。未改公共头。
- [几何](../../tests/renderer/vulkan_damage_geometry_test.cpp)、[历史](../../tests/renderer/vulkan_damage_history_test.cpp)登记在 Win/Linux；[Windows 像素回放](../../tests/renderer/vulkan_damage_pixel_test.cpp)跟踪真实 acquire、renderArea、提交和呈现，每组初始、改尺寸、受控丢设备三段各 40 帧，要求局部确实出现且逐字节一致。另在局部组检查 6 帧无捕获、随后一次真实捕获。这里只是用例设计和登记，不是 120 帧通过，更不等于物理设备验收。
- 脚本审查 `python -B build/devtools/r5/p6-757/check.py`：22 组所有权断言、借用字段、剪裁转发、10 处行数、各平台登记、结构 330 与独立头 138 的矩阵对应和定向 diff；没有执行 C++。E: 私有目录 `E:/cgpui-01a2a94fed/757` 和工作树 8,173 项原字节相同，`757.json` SHA-256 `42491342bb9c4d0828457add30875b2ccc6491899879e4c426b796cae8a2e36b`。相对 755 有 51 项变化，含 756；见 `build/devtools/r5/p6-757/since755.txt`。当前清单不包含持续更新的 .planning。
- 资源恢复后先复验 `python -B build/devtools/r5/p6-757/snapshot.py 757 verify`；同一时刻只跑一份构建。可用 `build/devtools/r5/c5-755/trial.ps1 damage757a 757 tests/renderer vulkan_damage_ 3200000 120` 通过正式脚本在隔离盘执行，再跑两个结构守卫、原有捕获/重建和 755–756 各组验证。不把脚本、受控故障、读回或软件适配器视为硬件、真实丢设备或跨平台结果。P6 仍欠 GPU 时间、额外拷贝、显存、无捕获交错性能及体积对照。

## 2026-12-25 · 758 · Vulkan 局部重绘性能探针

- 第 757 轮 `check.py pin` 45 项及隔离副本 8,173 项已复核。旧 `snapshot.py` 原只接受 `verify`，已在本地校验脚本兼容文档中的 `757 verify`。`win758a.samples` 133 次，4,264–2,340,792 KiB；宿主工具断连后确认原句柄消失，未进入编译。`win758b.samples` 后续达到门槛，重新验冻结副本，WMI 连续三次可用提交 3,337,856 / 4,209,876 / 4,243,068 KiB，交流供电、无冲突后启动 `damage757a`。这是 **757** 的 Release 测试，不是 758 性能构建。
- 05:55:36 起 E: 私有目录 `E:/cgpui-01a2a94fed` 的 `damage757a.log`，命令句柄 `11810`；MSVC 19.44.35230，编译上限 1，`damage757a-commands.json` 1,500 行中 8 条本轮相关编译项均匹配 757 原字节、/O2、/MT。此处只登记启动和编译库预检，不计测试通过。后续先查句柄及原生进程；`python -B build/devtools/r5/p6-758/native757.py damage757a inspect` 只读 Ninja 进度。终态成功后复核 757 清单并去掉 `inspect` 检查三项精确测试名、可执行程序和日志；构建存活时不并行启动其他构建或 WSL。
- [第 758 轮探针](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-758-轮windows-vulkan-性能探针)只在 `tests/renderer` 注册独立 `lab_vulkan_damage`。真实图像索引和提交命令记录相连；复用也重放查询，原有下一帧围栏等待后取数。记录有效位和时钟周期、GPU 区间、CPU 阶段、实际区域、复制、映射、私有提交及 DXGI 两段采样。逐像素验证和计时分进程，先全量/局部各 1,320 帧，再 6 对 AB/BA 交错，各 120 预热、1,200 正式。转发、围栏后读数和采样有开销，不是纯着色或无插桩收益。
- [日志解析](../../scripts/dev/vulkan_damage_samples.py)、[统计](../../scripts/dev/vulkan_damage_summary.py)和[采集驱动](../../scripts/dev/measure_vulkan_damage.py)的 12 项 Python 合成测试在工作树及冻结副本各通过；后者 `fixture758.log` SHA-256 `6b7f9c1489180b1d4ce00118a0146b6f394a7dc1984506a66345e031b0ec9609`。仅测试协议、失败留档、进程次序与统计，不冒充 GPU 数据。实际宿主准入读取一次：本地解锁、交流供电、主屏 2560×1600、144 DPI、240 Hz、一屏，不能代替跨屏拖放。
- `python -B build/devtools/r5/p6-758/check.py` 脚本核对 18 组边界、Windows 构建登记、331 个架构与 138 个独立头的矩阵对应。工作树和 E: `758` 原始字节 8,194 项一致，`758.json` SHA-256 `ae8e731ecae474a1126338991845c349d4d4f7fc2c20cc318f8923ceed9e8aec`，相对 757 变化 24 项。正式运行前先 `python -B build/devtools/r5/p6-758/snapshot.py 758 verify`；须单独编译 758 的探针和架构守卫、按同版记录核对链接输入与身份。尚无 758 实测 GPU 数字。真实设备掉线、双屏、无插桩对照、原生跨平台和第 755–757 轮未验证项仍保留。

## 2026-12-25 · 759 · Markdown 跨片视觉导航与 P6 无窗回归

- 第 757 轮旧句柄 `11810` 曾确认存活，06:05 再查时已不存在，原 mcpp 及 Ninja 也不在。原 `damage757a` 的 Ninja 仅记录 1,318 条依赖扫描，无对象和运行结论。未归因为某个编译错误，也没有拿后续定向版替代 WSI。以下均用私有目录 `E:/cgpui-01a2a94fed` 新建独立副本，mcpp、MSVC 19.44、/O2 /MT、并行上限 1，预先检查交流供电、可用提交及构建冲突。
- [视觉导航索引](../../src/renderer/text/text_bidi_navigation.cpp)借用 64 KiB 内物理行解析字素和方向，与测量路径共用 L2、奇层遍历、重合停点及两侧亲和。按字节和亲和常数时间查找，不整形整行。[双栏](../../src/markdown/workspace_wide_navigation.cpp)缓存最近一次行首和修订，处理同一行扩选、折叠、跨行以及尚未重绘的连续按键。超限与普通 LTR 内部仍走逻辑字素。未改变编辑模型、撤销记录、IME 周边文本预算或物理验证要求。
- 本轮临时证据脚本在 `build/devtools/r5/c5-759`。首轮冻结 8,202 项 `759.json`，`focus759a.log` 21/22，单独运行 UI 结构检查同样返回 116。第 755 轮改用共享字素游标后把核心换行函数写成了未限定名；只在该模块恢复显式命名空间，不降低守卫。独立冻结 `759b.json` SHA-256 `71085a7f73671063d281fafb522d2d2b411e99aa8f3fb6e7682e080bde1df4e5` 与前一份仅一个实现文件不同。新建 `tf759b`，62 个生产单元与 26 个测试全部通过（`evidence-b.py tf759b focus759b`），含[两个窗口解析入口](../../tests/renderer/text_bidi_display_test.cpp)、[方向导航](../../tests/renderer/text_bidi_navigation_test.cpp)、预编辑布局与绘制、独立头和第 756–758 轮四项结构守卫。
- `corpus759b` 用这次重编的两个测试程序及 748 缓存的原始 Unicode 15.1 文件，通过 91,592 项字素投影和 91,707 + 770,241 项逐标量 L2，均为 0 失败。另建 `vk759`，23 个生产单元和两个测试的 .cpp 均与 757 原字节相同。[几何](../../tests/renderer/vulkan_damage_geometry_test.cpp)、[历史](../../tests/renderer/vulkan_damage_history_test.cpp)无窗 Release 2/2（`evidence-b.py vk759 vk759a`），未调用 WSI、读回或 GPU 计时。
- [接缝处理](../../src/markdown/line_window.cpp)补上前后两簇不能同时装进窗口时的上游优先，切栏同字节可换片；拖选期间仍固定投影。[最终版](../../tests/markdown/wide_bidi_seam_workspace_test.cpp)冻结 `759c.json` 8,203 项，SHA-256 `fe4890c598644d0aeeb4f985da97dc63d1eabe10e17b1922e5b9881cb1dcf3d7`，相对 758 改动 33 项。与 759b 相比没有改变渲染器源码、头或测试，复编了改动过的 Markdown 守卫。`model759c.log` 6/6（四项模型和窗口索引、两项结构），三组合计 32 个不同测试名。另 `verify-units.py` 核对工作区 18 个生产单元及 9 个宽行测试编译成对象，仅编译。468 个独立 SDK 头及包含闭包通过；759c 副本 28 + 9 + 16 + 12 项 Python 夹具通过。
- 07:02 用 `snapshot-c.py verify` 复核后在 `759c` 通过双重预检启动 `wide759a`（句柄 `77139`，`trial.ps1 wide759a 759c tests/markdown wide_ 3200000 90`），主工程 `scripts/dev/test.ps1 --profile release -p tests/markdown wide_`。首阶段 1,397 条编译命令中 68 个 Markdown 及 3 个共享文字单元匹配，不把登记或扫描当作 10 项执行通过。用 `python -B build/devtools/r5/c5-759/full.py wide759a inspect` 查看进度，成功后重验冻结清单并去掉 `inspect` 核对测试名、程序和日志。未验证的全工程、其余平台、真实输入、原生 P6、性能与体积继续按主计划执行。

## 2026-12-25 · 760 · Core Text 分段与跨行预编辑

- 759c 的 `wide759a` 在主机时钟 07:22 至 13:43 之间两度出现长时间观察间隔。再次核查主 mcpp 50632、第一阶段 Ninja 44800 仍在运行，沿用原句柄，未启动并行构建。14:01 退出 0。主工程 Windows Release `tests/markdown wide_` **10/10**，测试运行 3.35 秒；不拿包含观察间隔的总时间做编译性能数据。复核 8,203 项原字节、1,487 条编译命令中的 81 项、Ninja 产物及 10 份程序，`wide759a-verified.json` SHA-256 `5f412ee060d1c61ae150cef43f6f7eb2cfbfcacbe3aca9dde736d4fb0da61afc`。不包含第 760 轮以后的用例。
- [Core Text 游标](../../src/renderer/text/text_coretext_items.cpp)按共享段方向和预先定向的片段划分，复用 UTF-16 和绝对 UTF-8 偏移，隔离控制符与 tab，保留同簇字形顺序。苹果平台有方向时用强制定级的排版器，无覆盖仍用普通行 API。Windows/Linux 只在测试编入可移植游标，不链接 Core Text。原生字体、镜像与非单调字形簇仍须在 macOS 验证。
- [预编辑](../../src/markdown/workspace_preedit.cpp)在原文窗口替换跨行选区时，按行索引直接取两端未删除内容。不扫被删除的中间行、不扩大 IME 周边文本；两端原行和拼接后的段落仍各有 64 KiB 边界。[双栏测试](../../tests/markdown/wide_preedit_join_workspace_test.cpp)覆盖 CRLF 正反选、候选框、取消、提交撤销及边界。
- `build/devtools/r5/c5-760` 的 760b 版校验 8,209 项，较 759c 有 22 项变化。`E:/cgpui-01a2a94fed/760b.json` SHA-256 `d01bd2941637e79776208096345b3b25d751f823f3eacdc620129f0c897349a9`。结构脚本和矩阵登记 332/139；冻结副本 `fixtures760b.log`（`31279ac414b69de54ec99e49a40c8f3f4fa0a40a11a370111db8af7ca1b821c4`）50 项 Python 通过，实际 Apple clang 模块导入跳过。未将 760b 视为已编译。

## 2026-12-25 · 761 · P6 计时对照与跨组复算

- [Windows 无转发计时](../../tests/renderer/vulkan_damage_plain_test_support.cpp)逐帧检查公共 diagnostics 与预热后实际减少，计时不读回、不插入查询或转发 Vulkan。两组独立执行像素前置，并分别作全绘与局部的 AB/BA 配对。默认仍关闭。采集边界与复现命令见[性能计划](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-761-轮vulkan-无转发对照)。
- [逐帧检查](../../scripts/dev/vulkan_damage_samples.py)按实际图像历史推算四边和绘制数，拒绝冷图像、当前或前次局部命令的错误复用、超出 32 个记录槽及 CPU 六阶段与墙钟矛盾。无转发组没有图像索引，只排除与当前帧位置不相容的提交数。两组均检查已报告的关闭失败，允许 Windows 诊断前缀使用非 UTF-8 本地编码，不放宽协议字段。[比较器](../../scripts/dev/compare_vulkan_damage.py)复算原始文件、退出回执和两份报告，检查设备、主机、环境及输入身份。只在各自组内配对，不做跨进程逐帧相减。
- 私有目录 `761.json` 8,212 项，SHA-256 `dd9990a7d4c9bb397b452806a46a8929bca1e5df7f7bee29344483a20d163de7`，初版 19 项 P6 合成。最终 `761b.json` 8,215 项，SHA-256 `4639b86f8dc82f2d07b119ac3bc4d1f46a071993119530e0a5890f0696d76f55`，较 760b 变化 18 项，含下一轮 Markdown 新测试与登记。校验脚本在 `build/devtools/r5/p6-761`；`fixtures761b.log`（`779cf90759c3d7832c53c5635483dad2ac3a59c231ac0b59a8e5156f3b57c02b`）冻结副本 Python 9 + 28 + 28 + 1 项通过、Apple clang 1 项跳过。P6 28 项均为合成协议，不是像素、性能或物理设备结论。
- Windows 定向 Release 用 `761b` 重新编译 63+28、23+2、18+6 三组。28 项文字、预编辑、Core Text 可移植入口、结构与独立头，2 项 Vulkan 历史及几何（含 3,600 对位置），6 项 Markdown 模型与结构均通过。其中 2 个结构程序重叠，共 34 个不同测试名。回执 `focus761b`、`geom761b`、`model761b` 分别为 `abb366934eab55b8a20ed5ac08f14f4225996133ed44b2074509736d273dfd8d`、`7783a0d57316ac5b53a278f8681c68aabec2fb98f7d240cd348ae2c5d01ad1d1`、`cfe786199a40295689aa1f11b1ea6e84dc1cd8557b9a9c49f0a3970612c236a3`。第三组运行时工作树的 Markdown 结构守卫已更新，原始跨树核对拒绝；复核 761b 自己的源码及输出后只为冻结版登记，未进下一步的 29 项仅编译。新版守卫另测。

## 2026-12-25 · 762 · Markdown 可编辑的视觉边界与跨行草稿

- `build/devtools/r5/c5-762/red.py` 用 759c 的 1,393 个链接对象和新测试做诊断，`red762a.log` 和独立重跑均复现双栏问题：列表标记展开后超出 3,840 B，Shift+右从 3,840 错去 3,842 而非 8,642；包含肤色修饰符的选区向左折叠，短行和超宽行都落在 3 而非 5。
- [导航](../../src/markdown/workspace_visual.cpp)对生成标记或宽表导致的原文投影也按原文进出。普通字段与[跨片索引](../../src/markdown/workspace_wide_navigation.cpp)遇到 Markdown 不可编辑的字素中间位置时，从选区视觉外侧向内找可用停点，不越过选区边界。[回归](../../tests/markdown/wide_bidi_stop_workspace_test.cpp)含双向 Shift。诊断 `iter762a` 重编三个工作区单元，其余 1,390 个 759c 对象按清单核对；6/6，包括第 760 轮超宽预编辑、已有双栏导航和接缝。
- [只替换 CRLF](../../tests/markdown/preedit_break_workspace_test.cpp)在短行、文末空行中复现方向错误，`iter762b.log` 及独立重跑均为 8 组失败。此前只对 literal 切片接入上下文。[预编辑](../../src/markdown/workspace_preedit.cpp)对未变换的短行原文也取合并后方向，保留同一长度限制。预览表格与变换后的字段不拼接原文字节。`iter762c` 1/1，含 8 组正反向与两种隔离反例。三份为 mcpp 定向诊断重链，不是整版编译或系统输入法。
- 新副本 `762.json` 8,216 项，SHA-256 `0e3f51af251107ba9f7135104a7dd70f4f8244661c2079f76765c83522b7ad6e`，较 761b 九项变化。14:13 到 15:33 主机时钟出现观察间隔，确认同一份冻结任务继续后校验完成。`check762` 新版 6 个结构守卫全部通过，回执 `56746a85c90129bef44d4caeaab0ef319dd0566b9d37d3e4bcb422230ae0b8fd`。
- 15:36:51 完成两道资源预检后，用 `gated-b.ps1 probe762a 762 'tests/renderer,tests/markdown' all 120` 启动主工程 Release 两个成员的程序构建（句柄 82119，mcpp 49748，单任务），1,445 条命令里 21 项定向输入与冻结清单吻合。只读进度 `python -B build/devtools/r5/c5-762/native.py probe762a inspect`。此处不算已链接、WSI 或主工程回归完成。没有同时开启其他编译、WSL 或性能采集。

## 2026-12-25 · 763 · R0 静态树与主题切换

- [独立成员](../../tests/performance/static_theme/mcpp.toml)注册一个原生程序和两个无窗测试，不改五个发布入口或 Phase J 基准。固定 400×240，根与 40×25 个叶子共 1,001 个节点，每轮申请相同形状的连续帧，恒亮或逐帧亮暗切换。测试覆盖节点、命中、矩形颜色、退回动态路径和重复绘制。色板在计时前生成，不声称读取系统外观通知或空闲性能。
- 运行时先 `render_static` 再由 `begin_frame` 判断准入，DX12 及 Wayland 允许未绘制重试。场景只在成功帧回调后前进，单列每帧建树尝试数。普通路径不安装观察器，四段 UI 时间只在开启后读取同一帧；两条路径都不请求读回。首帧、120 帧预热与 1,200 帧正式数据分开，先差分相邻回调再按奇偶分组。见[指标与命令](../../docs/component-lab-baseline.md#静态树与主题切换)。
- `build/devtools/r5/r0-763`，`763.json` 8,229 项 SHA-256 `d65258a0652d95db0088df42df9ca125d69a3a101860e9644b26c910aeda4e9a`，与工作目录原字节对照成功，较 762 变化 17 项，无公共头、生产包及 src 变化。结构脚本检查 11 个直接入口与 4 个隔离边界、矩阵 333/139。冻结副本 `fixtures763.log`（`7005b6adc6299ba8fc7a6e389d9b2a646c433bb9340eab31c17284351ebefb75`）8 项主题采集及统计、8 项体积工作区、9 项文字、28 项 Markdown、28 项 P6、1 项 Apple 工具链夹具，共 82 项 Python 通过；真实 Apple clang 1 项跳过。不将 762 的程序计入 R0 新版 C++，仍待场景、轨迹、守卫、原生计时及 P0 其它条件。

## 2026-12-25 · 764 · 原生采样隔离与证据复算

- `probe762a` 于 16:14:58 完成，原主工程 Release 38 分 06 秒，退出 0。重验 8,216 项原字节、1,445 条编译命令及 5 个程序的链接对象；Vulkan 探针 1,365 项，四个 Markdown 程序另计。`probe762a-verified.json` SHA-256 `d0f84488860c5158cf9a5d13c1ae1cacf1060589880c66bd65c56c4ec9212dab`；五程序回执 `probe762a-all-verified.json` 为 `1822384a2653eb5224e26499e0ed033b821cdb742821ad7a46ba065c5b736eb2`。五个程序和原编译数据库另在 `E:/cgpui-01a2a94fed/probe762a-saved` 逐件对照保留，不把构建记为测试通过。
- 计时进程超时 240 秒，比普通可见测试的排队上限 300 秒短。R0 和 P6 现在先申请[非阻塞桌面租约](../../tests/support/win32_desktop_test_support.cpp)，忙时退出 6，P6 同线程跨过两次像素验证。普通测试仍可排队。[R0 双组复算](../../scripts/dev/compare_static_theme.py)按固定顺序复核输入、退出码、原始字节及每组统计；[与 P6 共用的检查](../../scripts/dev/benchmark_evidence.py)区分 false 和 0，拒绝重复键，哈希与解析使用同一份日志字节。
- `764.json` 8,233 项，SHA-256 `edcb3737d96983542d30dd63f259ce53a0690652109b8850f22b51441560ce09`，较 763 变动 22 项。冻结版 `fixtures764.log`（`35cff7bd069e7b6ca29f89bd5290a047256cdfc05b3ea33a3cdb47114d827fba`）主题 13、P6 29、图表 25 项通过。mcpp 的用户目录改到 E: 私有 `profile764`，显式引用已安装的 xlings 和工具注册表，没有改全局配置或清理 D:。两道资源预检后 `theme764a` 定向重链检查 1,323 个不变输入，Windows Release 场景、轨迹、桌面租约及三个结构守卫 6/6，另编译探针；回执 `4826a2f64dfad2bd7b1d801e919f2c18dc433eb11c81850a7585ad5c84351182`。这不是新版全工程构建或 GPU 计时。
- 16:17:33 启动原 762 副本 `damage762a`（`gated-e.ps1 damage762a 762 tests/renderer vulkan_damage_ 120`）。同输出目录和编译数据库下 mcpp 重做扫描与编译，独立保留程序阶段图和数据库，不能按缓存命中或测试通过统计。

## 2026-12-25 · 765 · P0 两扇窗口同时被挡

- 在原有单窗、并排、B 盖住 A 之外，新增明确选择的 [occluded 试验](../../docs/preview-reload-latency.md#第-765-轮两窗同时被挡)。只在临时 Win32 预览主机中创建同线程[实色窗口](../../tests/support/preview_occluder.cpp)，不激活、不读取桌面像素。握手后每个请求前后复查原几何、DPI、遮挡和相交顺序 A → B → 遮挡窗。主动失败先清理窗口与管道；不登记第三个渲染目标，原有 400 ms 门槛不变。
- `765.json` 8,238 项，SHA-256 `c6731caccc6bbeb9c6e139d67ec4418f3bd8bc8c902b4794049ddb72bcbe9a70`，较 764 变化 15 项。新版[比较器](../../scripts/dev/compare_preview_reload.py)按同版接受三组或四组、拒绝混用，不给旧三组补造第四组。`build/devtools/r5/p0-765/check.py` 静态核对 22 处和两组隔离约束；逐条复算第 732 轮原始 DX12 / Vulkan 各 1,878 个请求，与旧两份比较报告一致。`fixtures765.log`（`2041b4d1f8abb517763977a5ce237e05439c4b597132f2760bb476355ffbea11`）154 项 Python 通过、1 项显式 clang-repl 跳过。新临时主机编译、C++ 结构及四组原生实测仍待执行。

## 2026-12-25 · 766 · C1 非普通窗口恢复

- 原拓扑变化只处理当时可定位的普通窗口。复用原主窗 750 ms 轮询的[延迟定位](../../examples/dock/deferred_placement.cpp)逐窗记录运行时身份，显式重载和只做拟合分开。空枚举不消费请求，也不拿旧输出给新窗指定位置；恢复普通后在无捕获、无新拖动时处理一次，失败不循环抢回。Ctrl+0 与 Studio 切组成功后取消旧目标和原拖动。X11 单独读映射状态和 EWMH，其他平台保留原能力边界。
- `E:/cgpui-01a2a94fed/766baseline/inputs.json` 保留测试缝与旧逻辑共 59 项（`4e232d2e87f32047d757a7d68c6a4d27fa4169d8c115c96273b3382b4ede6fb0`）。`766.json` 8,243 项 SHA-256 `3c71559fe984d6e39e2796ce07a9936d198cec747f05817da2d4726193f3028d`，较 765 变化 22 项。原日志及私有 Xvfb 启动器 Python 18/18，`fixtures766.log` SHA-256 `04c41f2be0cc8022579729c796d87a3e3739cfb3146c929731e879fbdf190a41`。不计作实际 X11 连接或模拟拔屏测试通过。

## 2026-12-25 · 767 · C1 只读窗口状态与请求观察

- [手动日志 v3](../../docs/dock.md#双屏手动观测)按窗记录状态和待办，X11 查询失败、非活动或无能力时不误报已最小化。读与定位共用桌面适配器，不读用户文本、不增加输入。新增[相邻样本计数](../../scripts/dev/dock_manual_placement.py)，用 Dock 编号和运行时编号同时匹配；失活、重开、未知状态、尾行和混拼分开检查。v3 摘要不转发窗口编号或坐标，待办清除不能当成成功移动。
- `767.json` 8,245 项，SHA-256 `303b635a15431ff9066618ccee5a0f772505771170096597777ea74de563b72f`，较 766 变化 23 项。冻结版 `fixtures767.log` SHA-256 `e91ffa07996c65f3333cecdf4c692b759edb529eefbb00fc79e39029fb193a45`，24 项 Python 通过。用新脚本复算 `m4-manual-*-13.log` 及 `m4-linux-05/manual-*-15.log`，共 10 份 v2、15 个实时样本，结果与原 JSON 相同。C++、X11 窗口管理器和原生桌面状态变化另测。16:50 主机仍为 Windows 11 本地单屏 2560×1600，144 DPI；未签收真实异 DPI、拔屏、独立 Linux 或 macOS。

- 复核时发现旧版无 RandR 的 X11 根工作区也可能返回非空但零宽的列表。767a [统一有效性检查](../../examples/dock/outputs.cpp)让恢复、手动观测和命中诊断在排序前共同拒绝整批异常输入；父窗临时不可见且没有 HIDDEN 时不推断为最小化。增加零宽、非有限坐标与缩放、单边无效、运行时重建的回归。767a.json 8,246 项 SHA-256 `35dc8a311858c5b12018a430b39c8a01f997101cdf9907e611948673aaa1c50b`。check-a.py 静态核对 12+10 个结构条件、成员、202 处引用和 10 份旧报告。暂不计 C++ 通过。

## 2026-12-25 · 768 · P6 主工程 Windows 逐帧验证

- `damage762a` 的程序阶段于 16:54:50 完成（37m19s，观察回执 `ad1f68747c2468dbfb4ed69f7163d7edbfd702d824dab2a148244fb07f90288f`）；主工程 Windows Release 三项测试全部通过，运行 2.43 秒。最初私有审计脚本只查基础与 Windows 专属测试，漏掉 Windows / Linux 共用分支，预期数量断言拒绝。修正所属条件并加入三项、十六项、两项及九十三项独立数量断言，原日志不改。1,595 条编译命令和链接图核对三份产物、1,367 项不同链接输入，`damage762a-verified.json` SHA-256 `3bf488384211a2fa294068e86ecc16d90ecf5cab045cfc37e2ad8efde946f6ef`。
- [逐帧回放](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#p6按交换链图像局部重绘) Intel(R) Graphics、software=0、simulated_loss=1。全量与局部各 120 帧相同。64×64、96×80、重建后 96×80 三阶段均轮转三张图，局部更新面积分别为 44.91%、36.78%、36.78%，合计 38.49%。恢复后另验 6 帧不读回再捕获。不是速度收益、真实拔卡或物理出光测量。
- 定向重链前单独核对 1,317 项当前主工程对象及先前 6 项未重建对象的链接记录、原始源文件和哈希，隔离副本 `docklib767/objects.json` SHA-256 `48d8ed543a39ed874ea3fe0371a3885ed7631195b7c884bb8a6301879e7fcdd0`。不在编译过程中复用被改写中的对象。

## 2026-12-25 · 769 · Windows 计时程序占用拒绝

- [独立检查](../../scripts/dev/verify_benchmark_lease.py)先以非继承句柄取得与 C++ 相同的会话互斥体。受检程序必须逐模式在 5 秒内退出 6，标准输出为空，只有一行明确的忙提示；不把错误参数、创建失败、排队超时或附带计时信息算作拒绝。每次启动前后复核文件字节，失败清理并返回错误。实际测试需可信本地程序，与正式采集分开。
- 17:07 核对原 `theme764a-verified.json` 及静态主题程序 SHA-256 `7e4c82e299e40f73254e2e88f4ecbef0ba04cbf273b9daa9e74989591bf68992`，真实父进程持有租约时，DX12 / Vulkan、恒亮 / 交替、普通 / 观察 8 种参数均如预期拒绝并退出 6。`theme764a-held769.json` SHA-256 `7323a27bccc9c964d8e5b182e8a707697ed8909194b7df15941b859015177abb`。这是第 764 轮定向程序的跨进程拒绝，不是完成渲染、全工程或性能测量。
- `769.json` 8,248 项 SHA-256 `4e01fd5166a467c1232013462f655590011d0b1c3aa31866efcb96d6cbfadb8b`，较 767a 五项变化。冻结版 `fixtures769.log` SHA-256 `9842edad8372e5c6a50ea860149aeb7cafbc61ff0ee75b64d787ab24d56e23fd`，租约 6、Dock 24、静态主题 13、P6 29 项 Python 共 72 项通过。新版 P6 另备独立重链输入，未拿旧程序冒充已验证。
- `recovery762a` 通过第一道检查，但第二道 120 个样本仅一个满足可提交余量 >3,200,000 KiB，最低 772,616 KiB，另有其他工具链活动。未启动 mcpp，无测试结果，不计作回归失败或通过。等待稳定后用新标签重跑。

## 2026-12-25 · 770 · Dock 延迟定位红绿对照与四次原生预检

- 同一批只读的 1,323 个 Windows Release 库对象，定向重编 Dock 与工作区。旧逻辑 `red766a` 在最小化、模拟拔屏和空枚举后恢复普通状态，下一次有效枚举未发出预期定位请求，第 71 行失败。原样留证 `red766a-verified.json` SHA-256 `5bb81c6c2dbdf592116467118487c8a66ecffc944d76f8217abf74a33025e91b`。首次新版 `dock767aa` 只做资源检查，未启动构建。
- `dock767ab` 两道资源检查后，按 767a 冻结输入编译 30 份支持代码、十个 Dock 测试、三个 Dock 结构守卫及一个预览重载守卫，14/14；另链接手动程序。包含三种状态、无效枚举、快照、拒绝不循环定位、复用 ID、切组、捕获、分隔条重置及可移植 X11 状态判定。15 份程序回执 SHA-256 `72a32f711b206762ed8eb4495d476d34377cf852fe6dd0d9137325eba5bf024e`。同时编过第 765 轮遮挡窗和布局检查，不把编译视为完整的四组性能实测。未构建整个 Studio 或 Linux XCB 适配器。
- `build/devtools/r5/c1-767/preflight.py` 对 `lab_dock_manual.exe`（`02f6536c019929eaec9d018e6262e1262076502611f2479a5e8c86786946d0e3`）做[单屏 v3 预检](../../docs/dock.md#双屏手动观测)。本地 Windows 11、Intel 硬件、144 DPI，DX12、Vulkan 各跑默认与离屏文件恢复。4/4 退出 0，按原日志检查状态、面板归属、呈现、目标尺寸及窗口原点，`check767a/receipt.json` SHA-256 `f187b0012c15fc175850e88456a08ecf3971625a593169bbfbd9732608e4e300`。全部为 preflight_only，未注入操作、未签收物理显示或输入。

## 2026-12-25 · 771 · P6 Windows 硬件 Vulkan 交错采集

- 新版占用检查：`lease769a` 私有诊断成员漏传 Vulkan SDK 的 Include，MSVC C1083，未产出。对照实际主工程编译库加回 Vulkan 1.4.341.1 包含目录、两个静态库定义与包含目录，未改主工程配置。`lease769b` 隔离 1,326 项生产对象并编译 43 项输入，Windows 租约、结构、历史和几何 4/4；新版程序五种模式持有互斥体时都只输出忙拒绝，退出 6。`lease769b-held.json` SHA-256 `f2993461143b4ad7f95d8046ea34a9e368668c0d695f2925fe3b10a2783dbe29`。
- 宿主余量回升，重新通过资源预检。主工程 762 版 `recovery762b` 16/16、`capture762a` 2/2。回执分别为 `a4160cf737b5a5b30745cd843773ca2c433399d37da45cd8ef57fde55498d978`（1,380 个对象）、`9fba450875a0f9c32f49ae87c19f6430835b782a1d7f674d238b617a17ebe0ac`（1,366 个对象）。受控恢复不是真实掉卡。测量使用同一完整工程 `damage762a-program` 保存的程序、图和数据库；重新逐项核过 1,365 个链接输入，其中 1,364 项和三项功能测试共用，回执 `16828a21a21954cae04998a35df50fdb79646b7e15758e4e759e74faeb6fb48f`，不是旧 `probe762a` 或新版定向租约程序。
- [组内差与读数](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-771-轮intel-vulkan-交错实测)。`measure762a-profiled/report.json` SHA-256 `1ef98083234ee09e4c857f3107657eefc78d69461117c53772351cde21470e3f`、`measure762a-plain/report.json` 为 `4b66aa08d75ea65c475d611d977cdd944944f12a05a993323bc325111663acd0`。762 和 769 两版脚本分别从 26 份进程原日志重算，比较输出字节相同，SHA-256 `36c2ac107efa00b594805394bce9143135918ddcfdee8c621db30c27a326140c`。每组 6 对，合计 36,960 帧，正式计时 28,800 帧。无转发 P95 和 P99 六对全部降低，P50 仅两对降低；插桩组更新面积 3.21%，但 CPU 录制 P50 逐对中位增加 64.4 μs，命令复用从每进程 1,200 帧降到 0，默认仍关闭。未独立验证系统负载和遮挡，不外推其他场景或平台。

## 2026-12-25 · 772 · C5 组词锚点与候选光标

- 主工程 Windows Release `markdown762a` 运行 27.34 秒，92/93。含双栏跨行、字素停点、短行预编辑三项通过。保留唯一失败 `rich_font_workspace_test:142`，对 93 个程序、1,486 个链接对象和日志核验，`markdown762a-with-failure.json` SHA-256 `ae3698b296576a681aa30dcfcd83043bada91059a3166fddfe5eb25b05331bbd`。
- 相同的 1,393 个支持对象定向重链。旧测试重复三次在同处失败；`font772a` 字节 17/17、组词起点 763、绘制光标与候选位置均为 777。按[输入法契约](../../docs/ime-composition.md#candidate-placement)只修改[测试](../../tests/markdown/rich_font_workspace_test.cpp)，两种排版后端的正文、标题、表格各移动一次草稿光标并取消。首次修改的无符号下标触发 MSVC C2397，改用 int 后 `font772c` 1/1，运行 0.21 秒。私有副本经文本模式写出 182 行 CRLF，另逐字节确认仅换行不同于工作树及 773 的 LF 文件。不把重链补成整套通过，也不签收实物 IME。

## 2026-12-25 · 773 · P6 跳过局部空剪裁的状态设置

- [调用序列](../../tests/renderer/vulkan_frame_damage_recording_test.cpp)替换七个私有 Vulkan 导入并自动还原。`red773a` 首个空交集仍发 `PvSip`，失败回执 SHA-256 `f2af796018f966ed368ca20910be21febe8554fe95382be5cac7620ade199a5f`。改为变更管线与几何绑定前计算一次剪裁，局部空交集保留上一组状态，非空复用结果。未增加包围盒剔除或修改默认值。
- `773.json` 8,249 项，SHA-256 `c3a964f307ec0833c577fd9c54cf632ff050ce4d147bcacf125998a0bc9a68e9`，较 769 变化九项。重编三项生产对象、14 项测试，配 1,323 个未变对象，`green773a` 14/14，回执 SHA-256 `3d30a11abc812a8b26760fffadc84bb3d84098c5953a73b300ace3f76d63def0`。不是完整工程或性能验证。独立 Windows 主工程 `probe773a` 于 17:56:21 启动，未包含后续 I2 变更。

## 2026-12-25 · 774 · I2 同帧 CSS Flex 检查

- [采集契约](../../docs/frame-observation.md#同帧-css-flex-行与子项)和[双窗面板](../../docs/frame-inspector.md#i2-css-flex-检查)均默认关闭。通过借用的布局观察器记录实际放置，不重算布局。子项稳定排序，按最终边框、滚动和反向轴平移。预算不足舍弃整个容器，不丢普通节点。保留复用的基线测量，抑制内在试排与折叠子树。按同步放置区间清退旧记录，防止切换折叠时试排占用其他项的行、轨道和线名配额；未承诺自定义主机脱离父级单独试排或丢弃上下文时可恢复全部明细。
- 检查窗支持 `--flex`、F6、路径、上级与切窗。点行内间距只选行，行间只选容器。`--flex-smoke` 和 `--grid-smoke` 共用票据、目标像素、适配器和无转发检查。新增 3 个 UI 用例、面板用例、结构和独立头。`774.json` 8,270 项，较 773 变化 72 项，SHA-256 `6ea964a774de51b128a1ae3fdee46c0ded50fd7dc5a3c750fef525abe4dafc0f`。冻结版预览隔离 Python 夹具 7/7；静态核对 32 项 Flex、26 项 Grid、14 项编辑器结构检查及 334/140 两清单，不计为 C++ 运行。布局输入、观察限制和帧结构有变化，必须完整重编，不混用 773 对象。

## 2026-12-25 · 775 · P6 混合图层逐图回退检查

- [独立 Windows 回放](../../tests/renderer/vulkan_damage_mixed_test.cpp)在 64×64 和 96×80 下分别对照默认全量与显式局部。固定清屏、选区和每帧移动的光标，穿插文字、图像及两者并存。按实际取得的图像编号确认已局部、混排全幅、重建基线全幅和重新局部四段。另核对文字墨迹、图像内点、光标宽度和两侧选区、提交资源及全帧 RGBA。单通道回放不包含 Backdrop 或可编程效果。
- `775.json` 8,271 项，SHA-256 `0c5c3fc98644041ed50d9fb12a31e5423534adfdc9b0334386622dddd58d87f9`。较 774 只新增回放、更新 Windows 登记、结构守卫和专项计划。静态核对 23 项 P6 模块检查，原生运行另记。

## 2026-12-26 · 776 · Windows 同版接续、计时占用及混排实测

- 第 773 轮构建 `probe773a` 于 25 日 18:35 在 `text_dwrite_fonts_win32.cpp` 报 MSVC C1002 和 mcpp 事务损坏，随后可提交余量仅 564,264 KiB。原日志 SHA-256 `ee6051fffa1b2c9662a9126a09dba7943464f4522a745d578e5be871f61a470f`。保存原图、日志、失败尝试和 1,227 个对象的哈希，回执 `140d8d6eebbfb34281cf804ccc35d1e60e0f074e08ee18f77344ce19f4d93ed5`。2,854 次尝试均有七种记录，未见零长事务文件，无手动清理。再过两道余量检查后 `probe773b` 同目录、同一份编译命令、无源码与系统配置变更，mcpp 自行接续 426 项，8m48s 完成。DirectWrite 编过，既有 1,227 对象字节均未变。
- 第 773 轮输入再核 8,249 项。[五成员](../../mcpp.toml) Windows x64 Release、/MT、/O2、/DNDEBUG；按输出路径而非源路径检查 1,637 个对象和 11 个程序。`probe773b-program/receipt.json` SHA-256 `26673d715b7dd8c9af78b1750f88a5529b63b91317944b76ad002f1720839ae1`。独立保存原图、日志、命令库与程序。`held773a-held-r0.json`（`e0912a33fe59efa35344e399221dbc980056c161507774265a0fcb6016bfbdf0`）和 `held773a-held-p6.json`（`6e171a6c49b67e7070c544c39ec5b971374b93040b05a06a91559b4496dcffad`）分别验证 8、5 种占用拒绝。锁屏时未开始桌面性能采集。
- 私有重链初查发现第 775 轮和第 773 轮存在 UI 差异，未启动编译。将头和支持对象均固定至 773，逐项校验并列出未采用的 14 项 UI 源和 5 项公共头变化；新回放仅使用 773 中未改变的渲染测试接口。`mixed775a` 定向重链 1,364 个对象，4 项结构与 1 项[混排回放](../../tests/renderer/vulkan_damage_mixed_test.cpp)通过，回执 SHA-256 `c86cdc96ddcedc5cb2034d610a70eaba3f5ecf872c4b095475220f9351ee917b`。Intel(R) Graphics、LUID 77103、software=0，64×64 和 96×80 各 70 对帧，三张图，文字、图像和两者同帧各三次完整回退和恢复。不是 775 全工程或物理输入验证。

## 2026-12-26 · 777 · 773 版 Windows 主工程四成员回归

- `suite773a` 同一主工程、Windows x64 Release 单任务，总耗时 465.77 秒。按成员清单逐项核对，Dock 10/10（1.35 秒）、Markdown 93/93（26.00 秒）、Studio 13/13（5.05 秒）、静态主题 2/2（0.36 秒）。[上次失败项](../../tests/markdown/rich_font_workspace_test.cpp)运行 0.26 秒通过，[跨行预编辑](../../tests/markdown/wide_preedit_join_workspace_test.cpp)运行 0.85 秒通过。未签收实物 IME、跨屏或拔屏。
- 1,754 条命令，118 个测试程序均有运行与链接记录，1,701 项不同输入中的 1,583 项与第 776 轮程序构建的输出路径、源文件和对象字节均一致。`suite773a-tests/receipt.json` SHA-256 `bc58cc7861cedd1fdb83f59bf2f7e2f62e6f93e4464593b4f3ca8c44c59ae920`。此版本不包含后续 Flex 观察和新版混排测试。

## 2026-12-26 · 778 · 第 773 版 Windows 渲染器和 P6 复测

- 主工程 Win32 x64 Release 共 23/23。每组与第 776 轮程序核对 1,364 个共同对象。历史、几何和逐像素 3 项：三阶段各轮转三图，累计局部面积分别 73,577/163,840、113,001/307,200 和 113,001/307,200，120 对帧一致；受控失效后另测 6 帧不读回再捕获。录制 1 项，受控恢复 16 项，捕获 2 项（实际 Vulkan，Intel(R) Graphics，LUID 77103，无回退），租约 1 项。最初的捕获预检遇到其他编译，未启动该次测试。
- `E:/cgpui-01a2a94fed` 下 `{damage,recording,recovery,capture,lease}773a-tests/receipt.json` SHA-256 依次为 `ac6b4f0caa92cc7c7b0bd3653c6b5d36e883052909b90643656002c356be724b`、`8259a843bdd89cf9b0bd61e868c1c042c73725bf8823629dfe8f0552a71eb3ae`、`497e52580d61c8643f720560afd0dc5553f2dcc543b403005c211b9a8646621a`、`5eae5a9475ed28e42f2a3446bf24b2cb503834370d88227d0b6229fcfdf7f0ea`、`89181281a79e9c2d48be80cc9d9eb5b0a4547762a984ce3b36fd4d3bc18be265`。
- `measure773a` 最后检查时内存不足，未计时。`measure773b` [两组各 6 对](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-778-轮空剪裁改动后的交错复测)完成，含逐像素和预热共 36,960 帧，正式 28,800 帧。无转发 P95 / P99 逐对下降 1.74% / 11.66%，插桩 CPU 录制 P50 多 53.45 µs，实验仍默认关闭。`measure773b-{profiled,plain}/report.json`、`measure773b-comparison.json` SHA-256 依次为 `ddf0915bca737dfc619a3e60e4e77e245526eaceddee0b1f303fd5f267994319`、`5a7bf2d917c2f3ae5ffaa3ed31d5be8d5b2fa9ec528940b1565b5847ca3c0208`、`159b1abe9db1ffb925cbb7ac987f2ba05471b56ba83e8cd7b1241db6ef809963`。从原始日志复算，非跨版本交错对照，非物理出光测量。

## 2026-12-26 · 779 · 第 773 版 Windows R0 静态主题

- [同一程序两后端](../../docs/component-lab-baseline.md#第-779-轮windows-静态主题实测)，分别按普通和观察设置各 6 对，48 个进程各首帧 1、预热 120、正式 1,200，共 57,600 个计时帧。切换减恒亮的回调间隔 P95 成对差中位数：DX12 普通 −0.08875 ms，观察 +1.33950 ms；Vulkan 普通 −0.31205 ms，观察 +0.30805 ms。不跨组相减；DX12 有多次准入，不能把重试算成失败提交或把间隔差解释成建树耗时。
- `theme773dx-{plain,observed}/report.json` 和 `theme773dx-comparison.json` SHA-256 依次为 `d2502c290d5cff94b47cfe034f652c1ab2f21468348f80942af26623683b7a11`、`6fd1b49abb4b28592c5aad139f1892e68379ead5ac9dc5b63c0e4c709a3dd425`、`6df632a08b305473e8b5586863fc3eb6f8f161110e4d285bc32c6d6df6f8bf5e`。相应的 `theme773vk` 三份文件为 `8c7c1527f927488e9014bf7e01e3372cc76c90ff4d4f5e271170a86097f08024`、`794a624448813bd732d4ee5ddc5164a82ca6e7208c886408ced7c88be9526518`、`0b9b6a28865a86d86b341049a01b7ed3147537940dd6b49e6aa1d821f4b524e1`。四组均从原日志复算。

## 2026-12-26 · 780 · R0 离线准入分层

- [离线复算工具](../../scripts/dev/compare_static_theme.py)增加 `--admission`。先复核原始日志和报告，再按[成功帧的尝试次数](../../scripts/dev/static_theme_admission.py)分层；只有恰好一次、恰好两次都出现且命令、绘制和上传计数不变时才给出差值，其他组保留样本数与空值。先算相邻回调间隔，排除首回调和预热，再按进程计算，避免把相同组的非相邻帧相减。Python 合成测试 15/15，含篡改、缺组和负载变化。
- [第 779 轮四组日志复算](../../docs/component-lab-baseline.md#按准入次数拆分回调)，去掉新增字段后与原结果相同。DX12 普通两种模式各 6/6 进程可比，二次减一次多 3,047 次分配请求和 1,141,893 B；Vulkan 24 进程均无二次尝试。`theme773dx-admission780.json`、`theme773vk-admission780.json` SHA-256 分别为 `2c19cf98bbf7ec3b0e939985a87d47c7091cc10d861549c21f1ebe2ca15b3415`、`a1c50e93f6e8242bbe49b11eb31d8043daf61541f43d88c9bcb40a0d50b14517`。没有重新启动窗口或改动原始证据。

## 2026-12-26 · 781 · R0 无障碍临时索引

- [事件差分](../../src/ui/accessibility_live_updates.cpp)从内部头移到独立实现。有序节点用双游标，保持旧值首个匹配及当前事件次序，无序保留哈希后备。[Windows 树索引](../../src/platform/win32/win32_uia_tree_state.cpp)区分拓扑和节点内容；拓扑未变仍更新根、窗口、回调和全部节点。变化时先建两表再发布，增加重建瞬时内存的可能性须实测。等长、相同且严格递增的 ID 可原位刷新 [Provider](../../src/platform/win32/win32_uia_lifetime.cpp)。不跳过无障碍发布或应用渲染回调。
- 新增 [跨平台事件测试](../../tests/ui/accessibility_live_updates_test.cpp)和 [Windows 树、分配、失败重试](../../tests/platform/win32_uia_tree_reuse_test.cpp)，扩展原有寿命与并发用例和结构守卫。与第 782 轮一起冻结，尚不计入 C++ 实跑或优化收益。

## 2026-12-26 · 782 · I2 旧子树配额移交

- [Grid 重测](../../tests/ui/frame_observation_grid_limits_test.cpp)在测量子项之前归还整个上次放置区间，覆盖旧父、后兄弟及恰好够用的线名预算；仅采集 Flex 也保留 Grid 边界。[Flex 绝对与固定定位](../../tests/ui/frame_observation_flex_replacement_test.cpp)在自然尺寸试排时抑制观察，折叠子树与既有图层遍历一致。仍布局和保留普通节点。
- `782.json` 8,275 项、较 775 变化 36 项，SHA-256 `cce4e981c1cb41fba4010c742ded916ecb23644a487530b1af25a41980618f1e`。静态检查 Flex/Grid/编辑器 33/28/14 处，UI 通用 415、面板 35、架构 334、独立头 140。第 775 版 Windows 冷构建在独立路径运行，未使用 782 的文件。

## 2026-12-26 · 783 · P5 命令存储独立回放

- [无窗用例](../../tests/performance/static_theme/paint_storage_test.cpp)逐项比较真实主题场景产生的 1,001 个矩形和冷、暖两种列表的顺序及几何颜色；只统计追加时当前线程普通 C++ 请求、地址变化与变化时已有项数。没有启用生产缓存或改变公开 API。
- `783.json` 8,276 项，SHA-256 `9ee06f94ec30c4d511abaf73c4c3f9c1da6444c9ecfd1b2ee8b5d2422c116792`；较 782 仅多此用例并更新登记、结构与专项计划，生产与公开头未变。需另跑 Release，不用旧版 2 项成绩代替。

## 2026-12-26 · 784 · I2 主工程及第 783 版 Windows 定向复测

- 第 775 版独立 Win32 x64 /MT Release 构建 `flex775a`，第 774 轮的三个 Flex、三个 Grid、两项通用观察用例 8/8，运行 1.00 秒，含宿主暂停的总时长不作性能数字。复核全部 8,271 项冻结源、1,412 条命令中的 1,005 项链接输入及程序，`flex775a-tests/receipt.json` SHA-256 `eb4eb79046c5749be251892c398e742619aef7ebb06c8fb9972a3f28dacee14b`。
- 第 783 版新测试对照 775 的同版头和 997 个支持对象。`red782a` 四个新检查未通过：平台事件 2、Windows UIA 3、[Flex 替换](../../tests/ui/frame_observation_flex_replacement_test.cpp)与 [Grid 限额](../../tests/ui/frame_observation_grid_limits_test.cpp)均 137。后两项原日志没有输出异常文字，不从退出码推断失败的具体断言。`red782a-verified.json` SHA-256 `1c027b53e41a0df71253c698b00667d9674c7ff81e9cf4ce439f8fd8031421ef`。
- 公开头没有变化。`green782a` 使用 783 的文件，核对并复用 983 个支持对象，重编 15 个生产单元和两项静态主题支持。Windows Release 定向 39/39，运行 5.04 秒，含 8 个观察、10 个 Windows UIA、平台无关事件、窗口和无障碍、11 个结构及静态主题 3 项。`green782a-verified.json` SHA-256 `3d34085b84e15c72df46ed4ea81cb755eed61f9236edbff9583b197a6f5122d4`。这是定向重链，不是 783 冷编或完整跨平台矩阵。
- [计数范围与限制](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#工作负载与必须报告的数字)：1,001 节点稳定索引 0 次普通分配，重新挂接 1,027 次、74,597 B；包含节点复制的 Provider 协调按相同严格递增 ID / 相同无序 ID 分别 1 / 1,008 次。独立矩形回放的三帧新建列表均 18 次、3,690,441 B，清空后再追加均为零。未用这些计数签收整帧性能、真实读屏或跨帧缓存。

## 2026-12-26 · 785 · 开发工具回归与 Windows 非唯一 ID 生命周期

- `panel775a` 第 775 版 Windows x64 Release 主工程开发工具 35/35，运行 5.47 秒，包括 [Flex 面板](../../tests/devtools/panel_flex_test.cpp) 0.14 秒、[Grid 面板](../../tests/devtools/panel_grid_test.cpp) 0.12 秒、时间线、预览和热更新。1,848 条命令中 1,426 项链接输入，995 项与 `flex775a` 完全一致。`panel775a-tests/receipt.json` SHA-256 `690c8316e070190bb4b9ae71ad007fa5b1992dcda99ff2f94c29a31c5c7a9a7b`。面板行为测试不等于双后端原生捕获。
- 复核原有 Windows UIA 后备路径：按 ID 仅保留第一项时，旧表重复 ID 以及超过旧节点数的非空 Provider 仍拥有引用，不能随向量丢弃；导航应与首节点索引一致。补[非空槽重合和旧表过长](../../tests/platform/win32_uia_duplicate_lifetime_test.cpp)，同时检查持有引用在退役后不可用及末次 Release 的返回值。`785.json` 8,277 项，较 783 变化 6 项，SHA-256 `1fae864253936e131b9c7b82f962f3a32c508f57f89dfbda7f75e54bef1207dd`。

## 2026-12-26 · 786 · 非空 Provider 回收与同 ID 重建

- `red785a` 170 次采样不能连续满足预检，未构建。补上旧表不含该槽、但新树重新需要同一 ID 的用例：先注销未配对片段，再创建同 ID 的新对象，防止退役旧对象后导航失效。`786.json` 8,277 项，较 785 变化 3 项，SHA-256 `48476a9a3e9717e9beb8d0e4f4ab30bf5398ca44e282ae39cf281a2bc1d9ede5`。重新核对 775 → 786 的 41 项文件差异及模块限制。静态主题 Python 15/15，预览隔离 7/7。
- `red786a` 使用第 783 版头与 1,000 个支持对象，编入第 786 轮[新用例](../../tests/platform/win32_uia_duplicate_lifetime_test.cpp)。测试按预期失败，重复和截短两种场景均 `first=0 retired=0 unavailable=0 remaining=1 current=0`，重建同 ID 时 `retired=0 remaining=1 fresh=1`。原程序确实留下一个引用，旧对象仍可查询。`red786a-verified.json` SHA-256 `8dabdd623828f7ddc9087f2604adda0bde0dbd6fd6cc62d67c725859e62d6fcb`。
- 修正版 `green786a` 复核 998 项可复用对象、两个需重编的模块、19 项行为与结构程序，输入 SHA-256 `ca80d60d9022f2293c4f1005548742c23309b9134a36c499d6a7716ef5395ce3`。170 次检查中 8 次高于 3,200,000 KiB，连续三次的最小值最高 3,107,188 KiB，拒绝启动，未产生测试日志。预检文件 `green786a.samples` SHA-256 `91522ad32c7b86231e71ef12132e46fbe521808795536b24df1b5ec27b2ba866`。

- 同输入 `green786b` 第二次 170 次预检，最高 3,169,400 KiB，仍未启动编译。`green786b.samples` SHA-256 `629cdc8987f29d4eff8b3c609ba303dc4aac910669d3aa17d33936a5adee9603`。最后复核第 775 → 786 轮所涉文件，786 冻结后仅专项计划文字有变化。资源允许后用 `pwsh -NoProfile -File build/devtools/r5/uia-786/steps.ps1 c green`，不重跑旧版；随后第 775 版 `probe775a` 验实际链接与预览隔离、两后端检查器，架构和独立头、混排另验。

## 2026-12-26 · 787 · R0 同负载交错与 P5 矩形流

- 新增[同负载双版采集](../../scripts/dev/measure_static_theme_versions.py)、[离线核验](../../scripts/dev/static_theme_version_evidence.py)和[分组统计](../../scripts/dev/static_theme_version_samples.py)。每个后端和观察设置各自成组；块内顺序恒亮 AB、切换 AB、切换 BA、恒亮 BA。按候选减基线、每种负载内的奇偶分段和对应准入组统计。程序和编译数据库分别核验，首帧、预热和稳态均要求 1,001 条命令、1,001 次绘制、无上传。允许尝试次数不同。离线按固定顺序从原始字节重算；不能用旧单版日志充当前后版。
- Python 静态主题 24/24、Vulkan 局部重绘 29/29。第 773 版原程序和数据库、两后端四组 48 进程的单版原始日志重新计算，与第 780 轮两份含准入分层的 JSON 相同。只检查兼容性，未运行跨版原生计时。
- 新增 [P5 独立 mcpp 成员](../../tests/performance/paint_stream/mcpp.toml)。整帧先检查预算、类型与旁带数据，使用现有 UI 转发收集按类存储的实色、圆角矩形。回放保序并核对裁剪与组合栈；直接转发、额外打包、回放和失败注入分别检查。未接入主程序。附窗绘制的调用参数合行，`runtime_window_frame_results.cpp` 从 121 降到 117 行，满足多个结构守卫的 120 行限制；未改第 775 版快照或其运行记录。
- `787.json` 共 8,288 项，较 786 变化 20 项，SHA-256 `04e79f117596e6beccd62781d7aca44bba5dfadb68dc10cbe12f18ef321c9e9b`。检查两套源码守卫、工作区及测试发现，架构 335 与独立头 140 对应；脚本核对不等于 C++ 实跑。
- `green786c` 和 `green786d` 各 170 次第一道预检均未获准启动。采样 SHA-256 分别为 `809f35e02451f270a3d02c6d28ec636bc9e263749a8b7506ff286d90c175b244`、`be33cbc7cffa9bbee35f50649a6fb59ff617ea083d1d58dcfcdfc1e75d484501`。合并定向复验 `combined787a`：保留 997 个核过的对象，重编两项 UIA、附窗绘制和矩形流；覆盖原 19 项 UIA 回归、16 项附窗结构、三份专项结构和两份矩形流行为。首次枚举只匹配完整路径漏两份仅写文件名的守卫，改按文件名核对后为 40 项。输入 SHA-256 `bf5d8fad30a131e75a06300e56fba2d0c81c88183b514eedc32256bab71679f0`。

- `combined787a.samples` 180 次预检，最高 3,034,380 KiB，最好的连续三次最小值为 2,987,152 KiB，低于 3,200,000 KiB。SHA-256 `6eb0e73a5da9aa647a89b47acc1440b5e78e4e6e7a98dccea3b37c19ccc16a35`。没有运行编译器或这 40 项测试。资源充足后先跑 `pwsh -NoProfile -File build/devtools/r5/r0-787/steps.ps1 b`；它复核支持对象和新源码、串行构建并验输出。第 775 版原程序图及检查器另验，检查器脚本已加父进程桌面互斥和暂存 DLL SHA 核对。

## 2026-12-26 · 788 · B2 Windows 代码节分账

- 为独立 MSVC profiles 增加 `--link-costs --text-ranges`。核验原件后按[异常记录区间](../../scripts/ci/size_tools/studio_msvc_ranges.py)和 [MAP 起点](../../scripts/ci/size_tools/studio_msvc_text.py)分开唯一直接对象、歧义、库及其他、共享/内部/无入口、CIL、未覆盖部分与节尾。版本化为可选 v2，默认报告与发行构建不变。MSVC Python 107/107、符号 4/4、MAP 5/5、PE 4/4；静态检查登记与结构限制，C++ 专项守卫待实跑。
- `build/devtools/r5/b2-788/reuse.py` 复验 744/747 的三份 verify 与三份 costs，三组各 14 件，逐组复核工具、源码、命令、1,577 个 COFF 和 18,998 次引用，原件、压缩及解压后 MAP、日志、函数摘要，未运行应用、未重链。`E:/cgpui-01a2a94fed/text788.json` SHA-256 `f32dd93f42d44390e2a3c63b7f4901de08ec1f98aac95b5e2eb0c632639cb253`。[Studio 分账](../../docs/size-experiments.md#windows-代码节按区间分账)：`/O1` 代码节少 377,344 B，唯一直接对象入口仅净少 43,558 B。没有把分类变动归因到单个源文件或当成新增收益。仍缺全图 LTO、同版性能和分发验证。
- `788.json` 8,292 项，较 787 仅上述脚本、夹具、结构与文档共 11 项变化，SHA-256 `833256d15868107b2529118b83f7d9d04bc4e85e89c25c7f695ff43fd4727907`。Windows 本地桌面仍为单屏 2560×1600、144 DPI。未进行双屏、拔屏或其他系统原机验收。

## 2026-12-26 · 789 · UIA 旧槽复验与 P5 有界预留

- 第 787 版 `combined787b` 两道预检通过，Windows MSVC x64 Release 定向通过 40/40（计划 2.16 s、构建 125.73 s、运行 5.41 s）。复用 997 个已核对象，重编两项 UIA、附窗绘制和矩形流；覆盖 UIA 19 项、附窗结构 16 项、静态主题 / P6 / P5 结构三项及矩形流两项。`combined787b-verified.json` SHA-256 `0d2eec385a8c03db60cdbd93b12d06b86441664319f79a5519ec03a2525e0799`。不是全主工程通过。
- 对照第 786 轮旧版：重复 ID 和截短均 `first=1 retired=1 unavailable=1 remaining=0 current=1`，同 ID 重建 `retired=1 remaining=0 fresh=1`，均消除旧版遗留的一份引用。1,001 节点的索引稳定 0 次、重建 1,027 次 / 74,597 B，Provider 有序 1 次 / 232,271 B、非单调 1,008 次 / 298,188 B。计数范围不同，不是内存峰值。
- [矩形流对照](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#工作负载与必须报告的数字)中 1,001 实色或混合 500 圆角，构建均为 18 次 / 3,690,441 B，直接转发与副本回放均为 0 次。副本打包分别额外 2 次 / 212,251 B 与 3 次 / 232,290 B。7 条带栈时直接转发 14 次 / 308 B，打包 31 次 / 2,220 B。不把浅层缩小当作生产收益。
- 新增[主附窗容量提示](../../src/ui/paint_reservation_internal.hpp)，默认关，仅保存 8 槽成功数量、窗口与版本。调用点在取帧后、绘制计时内，按最多 2 MiB 对应的命令数预留新列表。加入重入、碰撞、重启、分配失败、准入与呈现失败、骤降与空帧测试。静态主题基准增加[同程序交错与复算](../../docs/component-lab-baseline.md#同程序对照绘制列表预留)，分别核对命令来源、容量与标志，拒收静默回退。静态主题 Python 28/28、桌面租约 7/7，第 773 版两后端四组 48 进程旧日志离线重算与第 780 轮含准入报告一致。
- 第 775 版检查器 `probe775a` 第一关 180 次采样，最高 2,883,192 KiB，未启动构建；`probe775a.samples` SHA-256 `5f493651c53bc0897187613064975798691c32bc41c3876ea3ec859364e9e283`。另起 `probe775b` 预检，增加 clang、clang++、cmake 和 Rust 构建冲突检查，保留提交额度和供电要求。

- `789.json` 共 8,301 项，较 788 变化 33 项，SHA-256 `4b8277fbb750b1e9d6fdb4e2880cb768730ae743e773bf7f589e8aef26648c1d`。脚本核对静态主题 22 处、容量提示与主附窗顺序、独立头 140 与架构 336 项登记、文档链接及差异空白。未将结构脚本当作 C++ 实跑。

## 2026-12-26 · 790–791 · I2 Windows 检查器实跑与 UIA 峰值定位

- 第 775 版 `probe775b` 预检停在 166 条，最高 2,512,660 KiB；其后系统重启，原会话不存在，无第二道记录或编译日志。`probe775c` 检测到其他工具链后拒绝启动。`probe775d` 通过两道预检后 mcpp Windows x64 Release 48.41 s。首次审计把共享库的隐式 DEF 误作对象，改为核对其生成边、内容与历史后复验原图，未重建。9 个程序、1 个 DLL 共 1,403 个实际输入对象，995 个与第 775 版 UI 定向相同；另查 8 个 EXE 和暂存 DLL 的标记隔离。`probe775d-program/receipt.json` SHA-256 `50c533509c4a6ed29dbc2de25294a79267acfc1d23b9125d2e4c3829f36b1a69`。
- `native775a` 完成 DX12 两种布局，随后检查到其他编译活动，整组弃用。`native775b` 独占可见桌面，从第一项重新实跑 6/6。DX12 / Vulkan 的 Flex、Grid 各两窗、两票据、各 3 点，共 24 点；Intel(R) Graphics、非软件、无回退。原 `--smoke` 路径的进度、时间线等也通过，未报告软件标志。`native775b/receipt.json` SHA-256 `621aa5f116af26a616f4722faea7af7b9a3573098585e0188ab8f249eff9708d`。本机单屏 2560×1600、144 DPI；程序输入与目标读回只计 T2。
- Windows 同版 `owners775a` 5/5（334 项中的观察结构）、`headers775a` 2/2（140 项中的 Grid 与 Flex）；回执 SHA-256 分别为 `d813aa6223cf0a1f1dd90dbf60b8b3ef552ad0de6d85d153df6b6bb4ce92e071`、`253d680117a0c4e041df29c9f38a2f04a4ef364d3bc792ca47f09f753a06d7cd`。不是完整矩阵。
- `790.json` 8,302 项，SHA-256 `cc4fe39218d6bedf89a79310c567a1307b3ec8207c63e578f985dd0209c0cb2f`。UIA 仅父关系变化时保留 ID 表，新增[峰值计量](../../tests/platform/win32_uia_tree_peak_test.cpp)。第 791 轮继续校准首个可抛出的请求，避免在 MSVC Debug 的 `noexcept` 实参移动中注入失败；重排与重挂单独比较。`791.json` 8,302 项，SHA-256 `061afb5e85d872f041c42f77e3c48c583979db445912a55c7c71db1b3e2ce66c`。
- 独立 mcpp Release：`prior791a` 1/1（第 789 版完整重建实现，峰值测试只调整重挂预期为不保留），`peak791a` 8/8（含 UIA、预留、静态主题、租约与 Studio 结构）；回执 SHA-256 `beafa4ff4d10aabed30069f0ff223daa522a8ddb29e3fbf53b96bcdc476fb938` 与 `c5df837d72c877ea4c55ccab20a4456ec1c0ad3a508bcfbcd84ed59d6fe5823f`。重挂峰值从 114,612 降至 71,796 B，但重排从 114,668、混合从 114,628 B 增至 120,339 B。新实现先建完整 ID 表再增长子向量，使扩容时的两份缓冲与完整 ID 表同时存活。下一版保留重挂快路径，恢复完整重建的单次交错填充。

## 2026-12-26 · 792 · 恢复完整重建峰值与 Progress 配对

- 第 792 版 `792.json` 共 8,307 项，较上版改变 15 项，SHA-256 `9f452ae239ca64682e6cdf5ab3fcb9cf3eefad2855f05dc8356f40cff5413783`。保留按父关系单独替换子表，完整重建时恢复逐节点写入两表。Windows MSVC Release 定向 `peak792a` 9/9，含三项 UIA 与六项结构。回执 SHA-256 `8d6c4aaeb4b4aac03f54bca339185d62e4b442894c7f9498848fcc55c43f13e5`。
- 与 `prior791a` 逐项比较，重挂 1,027 次 / 74,597 B → 23 次 / 25,982 B，旧代保留 48,487 B，峰值比旧表多 14,518 B（原多 57,334 B），重排与混合两行全部恢复原值，失效后 16,631 B，销毁后归零。仅针对普通请求，不是进程峰值。
- 第 775 版主工程 `damage775a` 因其他工具链未启动，`damage775b` 4/4。Intel(R) Graphics 非软件，120 帧含模拟丢失；64×64 与 96×80 各 70 帧、三张交换链图像文字 / 图像 / 两者同在的恢复次数各 3。回执 SHA-256 `e05dea54409123f4d19755a53729f61357d4d13934d8655fda3135c5b3a61a5a`。不算真实拔卡。
- 新增[关闭采集的 Progress 版本对照](../../docs/component-lab-baseline.md#关闭观察时的-progress-配对)，由父进程持桌面租约并复核每次进程的两份输入。分开旧版兼容的逐帧解码、严格负载与 ABBA 统计、每进程证据与离线复算。Python Progress 28、Component Lab 10、静态主题 28、Vulkan 局部 29、桌面租约 7，共 102 项通过。检查结构、架构和独立头登记、引用及差异空白。

- [I2 Flex 关闭对照](../../docs/component-lab-baseline.md#i2-flex-关闭时的五项对照)：`lab773a`、`lab775a` 按完整冻结清单分别核对 8,249、8,271 项，保全之前的图和历史，在各自目录用同一工具链增量构建。每版核验五项 EXE、ZIP 与 MAP、一个额外 Progress 探针和 1,337 / 1,340 个实际输入对象。回执 SHA-256 分别为 `affd447844d278fb43b6816e91edffa4d0f76752a73d1a396446f8ae01006e04`、`6d486d6772b3c02b68980722b1756d98faa469193b53102f8b4fdcf014bef118`。`lab773-775-compare.json` SHA-256 `f861616dcbbac50d9298edae44db56c35f857de79f851c47b861d260c8f06c24`。没有调整门槛或拿当前 MAP 替代历史缺失的对照。

- 第 792 轮 `prog792dxa`：两套受信任探针及各 7 条 Release 编译命令已核。第二道预检 180 次均有 2–6 个其他工具进程，未启动 DX12 或 Vulkan，未生成原生帧时报告。`prog792dxa.preflight` SHA-256 `ac53d4159ea320a25dfc98d3ddc8ab5f40c45ce548826734028b4c4bdaf559d9`。资源空闲后先用 `pwsh -NoProfile -File build/devtools/r5/r0-792/progress.ps1 prog792dxb dx12 f861616dcbbac50d9298edae44db56c35f857de79f851c47b861d260c8f06c24 180`，另用 `prog792vkb vulkan`。两组独立，拒收期间有其他工具链的样本。
- 下一版原生回归用第 792 版冻结树，复核 `python -B build/devtools/r5/r0-792/snapshot.py verify` 后，依次 `pwsh -NoProfile -File build/devtools/r5/r0-792/gated-e.ps1 paint792a 792 tests/ui paint_reservation_ 180`、`python -B build/devtools/r5/r0-792/graph.py paint792a`。日志与图核对后才继续 `suite792a 792 tests/performance/static_theme,tests/performance/paint_stream all`、`probe792a 792 tests/performance/static_theme all`、观察、UIA、架构和独立头。P5 新版行为与 16 种租约、实际双后端配对未完成，未把旧版测试或夹具当作这些结果。

## 2026-12-26 · 793–794 · P5 矩形直写与 Dock 过渡计数

- 第 793 轮 [矩形直写](../../tests/performance/paint_stream/rect_writer.cpp)不创建中间 PaintList。浅层预算逐项扣减；对比无提示和事先知道两类数量的情况。中途失败包括回调吞掉分配异常时不发布索引。[快照](../../tests/performance/paint_stream/rect_snapshot.cpp)展开为读者自有的连续命令，保留圆角的实色影子；另测复制成本。新增 [15 步列表峰值](../../tests/ui/paint_reservation_peak_test.cpp)与[双后端四路像素对照](../../tests/performance/paint_stream_windows/renderer_rect_stream_pixel_test.cpp)。原生像素用单独的 Windows 测试包依赖公共测试支持，不反向链接到普通 renderer、SVG 对照或主题基准。未改变生产默认与公共 API。
- `E:/cgpui-01a2a94fed/793.json` 8,316 项，较 792 变化 19 项，SHA-256 `845cc61f69126e739c6e5611f70ebec1c2e2442bf12c65c32af5ce835ee65c6b`。第 794 轮只增加或更新五项 Dock 脚本、测试和文档，`794.json` 8,318 项，SHA-256 `84c9c8d350f0d21eb611ba883d10fc10c4c2dee9a227e42d2da98ec6876588c5`。用 `r793/structure.py` 在两版核对登记，架构 336、独立头 140。检查新守卫中的依赖与行数、链接和空白，非 C++ 实跑。
- 复现 100% → 无呈现 → 150% 时旧字段相邻比例变化为零。保留原定义，给 v3 [离线工具](../../docs/dock.md#双屏手动观测)增加 `--transitions`，单列间隙恢复、方向、打断和未闭合数。相邻显示器数量下降按前一条的同窗应用捕获及拖动或不确定状态分组，最小化、最大化、全屏分别计还原。没有补造比例或把观察计数当成 T4。
- 146 项 Python 通过：Dock 32、静态主题 28、Progress 28、Component Lab 基线 10、链接 6、体积 6、桌面租约 7、Vulkan 局部 29。另在 794 冻结树复验 Dock 32 项；`r793/dock_cases.py` 对照 46,656 条六样本序列和 144 种双窗捕获组合。复核旧 v2 十份和第 770 轮 v3 四份，19 个实时样本，14 份默认摘要不变。新参数拒绝全部旧 v2，四份 v3 单屏启动预检没有过渡。`dock-replay794.json` SHA-256 `f1b3bbfd0578d3e0347ce15f55252534bcc738cafa46099a5926e3b7b9df9198`。本地 Windows 会话解锁、非远程，单屏 2560×1600、144 DPI；未验真实异 DPI、拔屏、独立 Linux 或原生 macOS。
- 第 792 版 `snapshot.py verify` 通过。`prog792dxb` 通过第一道，第二道 180 次均有 2–6 个冲突进程，未运行程序。预检 SHA-256 `e99a19408add011eadafec04441058b3fe72aed660d52cdd60b60aeedcfa7717`。下一次空闲时按上轮 Progress 命令另用新标签 `prog792dxc` 和 `prog792vkc`，依次核验两个独立组。
- `stream793a.idle` 110 次均有 2–3 个其他工具进程，未进入构建，SHA-256 `dcad48e789e0b0546c75f262f9ad4e9f5ea1bc975ab4d2ca9da24ef37f606216`。空闲后以 `$e='E:/cgpui-01a2a94fed'`，先 `python -B "$e/r793/snapshot.py" verify`，再 `pwsh -NoProfile -File build/devtools/r5/r0-792/gated-e.ps1 stream793b 793 tests/performance/paint_stream all 180`，成功后立即 `python -B "$e/r793/graph.py" stream793b`。同样逐组核对 `paint793b 793 tests/ui paint_reservation_`、`suite793b 793 tests/performance/static_theme,tests/performance/paint_stream all`、`paths793dx` 与 `paths793vk`（`tests/performance/paint_stream_windows`，分别显式设后端），失败不拼组。第 794 版 Dock 结构需在 794 上实跑；不要用第 793 版结构代签。

## 2026-12-26 · 795–796 · Dock 四态恢复与 P5 混排图文

- 第 795 轮增加独立 [lab_dock_placement](../../docs/dock.md#浮窗四态恢复探针)，每进程一个状态。先核对浮窗所有权与实际状态，再恢复不同位置和尺寸的布局，普通状态立即定位，另三种状态至少连续观察 900 ms 待办及未提前到位。通过工作区原有轮询处理还原，核对原窗口、客户区和新帧、5+1 标签及撤销。拒绝只凭请求返回、过期帧或待办清空签收。
- X11 由服务器读取客户尺寸，处理外框边界和断连；单轴最大化仍保护位置，探针要求双轴，在同次属性读回上判断。最小化确认另查 ICCCM 与非可见状态，裸 Xvfb 不满足窗口管理器条件。Win32 检查同进程、同线程的自有浮窗，全屏要求去框并覆盖整屏。Cocoa 按 Metal 图层识别浮窗。静态检查发现 Cocoa 平台 quit 会调用 terminate，可能跳过 main 的断言；提取 C9 既有处理为[共享事件循环](../../tests/support/native_probe_loop_macos.mm)，自动探针改为返回后判定，提前终止按失败。原机和异常关闭路径待验。
- 795.json 8,333 项，较 794 改变 30 项，SHA-256 `32a361fee73443abdc412c626de2a99d57a8a857af6a0ad7200f7079b5abe51e`。Dock、Scene3D 分别登记 12、17 个测试，核对三个 OS 源码选择、架构 337 项及独立头 140 项。冻结树的 Dock 脚本夹具 32/32。Windows 桌面为本地解锁、单屏 2560×1600、144 DPI。没有实物双屏、拔屏、独立 Linux 或 macOS 证据。
- 第 796 轮 [图文行直写](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#p5-混合图文行)复用矩形实验的栈和预算失败处理。实色、图像和已测量纯文本使用每项 1 B 顺序标记和三个按类递进的下标。沿用 UI 换行与字形放置，不重复排版。增加多向文字与栈、源销毁后重复读取、错误提示与预算、普通请求和失败注入、驻留图像与字形的原生像素对照。不改生产默认和公共 API。
- 796.json 8,342 项，较 795 只改 15 项，SHA-256 `87585b3b76a0cf942eb721ce88008b8ae46541d86e1388d0e664364dc554ae27`。E:/cgpui-01a2a94fed/r796/structure.py 复核 23 处矩形 / 混排结构、测试登记和隔离，r795/check.py 复核 Dock 结构，文档相对链接、空白通过。第 796 版 Python 153/153（Dock 32、静态主题 28、Progress 28+7、Component Lab 10+6+6、桌面租约 7、Vulkan 局部 29），fixtures796.log SHA-256 `ce6937c7b54653155934a9acc21af2da46a6657123d5919c4c95d72a2f118865`。这些是脚本检查，不当作 C++ 或原生图形运行。

## 2026-12-26 · 797–799 · Windows 四态、双后端图文和 Vulkan 多通道

- [P5 分配](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#p5-混合图文行)：第 793 版 mcpp MSVC 原工作区 Release `stream793c` 4/4，输入回执 `stream793c-tests/receipt.json` SHA-256 `bcbd968c4dce859199ffb3658f5490159ddb0d3a6b574d6e1e7d0ae46d80aa31`。第 796 版定向 mcpp Release `rows796a` 17/17，回执 `648f312b8d72eebbfa294aa1244ee0321a1ca5ed43dd3a10d17be2cda0ce8b85`。复用 793 版源码、头文件未变的 888 个支持对象，另编测试。15 步单列表峰值、四组混排和 61 次逐次失败注入通过。稳定 1,001 条和骤降到 7 条的取舍相反，不启用默认预留。
- 第 796 版图形定向构建与上述 17 项分开。按 `stream793c`、`probe775d` 的链接回执和 Ninja 头依赖核对复用 1,320 个支持对象，另编入 8 个受输入变化影响的实现和各自的支持源与测试。不是干净分发或全库重建。`pixels796dxa`、`pixels796vka` 各 2/2，EXE、编译命令、图和历史哈希在两次运行间一致。Intel(R) Graphics、LUID 75335，两后端均非软件、无回退。各 8 帧矩形、5 帧图文，合计 16 次后端内全图对照，重放绘制数和批次一致，无额外上传。两份回执 SHA-256 `fec6250b67d5694b3151033fe63e986d1711737504f62979305a2eb5d10a9c30`、`27817afa0b37d1a10737700888863ba5b1dda48d25adfee801f72ce5c321be21`。没有跨后端色值、帧时或屏幕出光结论。
- 第 796 版 `window796a` 空闲预检未通过；`window796b` 经预检后构建 4 个程序，Dock 12 项、结构 5 项共 17/17，回执 `d156663909f22ff85660e67657ddb6be1a6f80e55381284a4c2155103f85d954`。[四态恢复](../../docs/dock.md#浮窗四态恢复探针) `states796a` 本机 Win32 解锁、单屏 2560×1600、144 DPI、Intel(R) Graphics，DX12 / Vulkan 各四个进程 8/8，普通立即，最小化、最大化、全屏延迟到还原，原窗、位置、视口、5+1 标签、撤销均通过。`states796a/receipt.json` SHA-256 `2a3189cb4c6b6453dcd1e7ee61670006c4e50e48d26fc8a308dbdb2bab60f50e`。只用窗口命令，未做物理拖动或拔屏。
- 第 797 版 [Win32 还原矩形](../../tests/dock/placement_win32.cpp)：最小化时无法用可见客户区证明还原位置未改变。增加同 HWND、同所有权、显示状态与 `rcNormalPosition` 核对，基线从重载前开始，重载后立即及 900 ms 保持期每次采样都必须相同。未把 796 四态结果算作此新增检查。
- [背景模糊目标](../../src/renderer/vulkan/vulkan_backdrop_blur_targets.cpp)原先未处理 `vkBindImageMemory` 失败。[纯桩回归](../../tests/renderer/vulkan_backdrop_bind_failure_test.cpp)搭配 796 原实现 `red797a` 复现 3/3：分别在第 1、2、3 个目标出错后，仍尝试 1、2、3 次创建视图，退出 3。日志 SHA-256 `f5bc9837912538387801a360828d4ff171858a1eab91206b346f2354e66d23f2`。修复改为保留原始错误并立即交还准备阶段清理。测试不接触真实驱动，检查全部成功前缀和失败目标的释放次数。
- 第 797 版[背景模糊和 S1 组合对照](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-797-轮多通道背景模糊和-s1)把原文字图像回放的逐图历史提出共用。新增单区、双区以及可选的进度 Shader 单独或插在两次模糊之间。普通帧仍必须单通道。797.json 8,351 项，较 796 变化 24 项，SHA-256 `b49214f356b8e8177839691144d4529035d506a2472ea54dccff7e790a3e0f2e`。结构脚本通过；`green797a` 90 次均有冲突，未启动编译。
- 第 798 版按目标像素编码核验分界两侧、按面板独立计算三次滤波尺寸，防止错误区域相互印证；逐图与上一次完整参考帧核对局部覆盖。798.json 8,351 项，较 797 改 10 项，SHA-256 `d56b3aebf8d2d2b95f1c80a6f3a8563574ca7e95248205a624109f33a8377578`。预检时结构脚本发现回放支持文件 142 行超过既有 140 行限制，取消本任务尚未开始编译的 `green798a` 等待。第 799 版将[两条路径共用的变化检查](../../tests/renderer/vulkan_damage_changes_test_support.cpp)单列，增加[逐字节反例](../../tests/renderer/vulkan_damage_changes_test.cpp)，不调整上限。外部数值参考在两种尺寸下得到分界值 UNORM 140/115、sRGB 196/179，另核 19,600 组字节位置，均不是 C++ 实跑或 GPU 读回。
- 799.json 8,353 项，较 798 改 5 项，SHA-256 `689bd74f8ef38213fc8c4413bc09f464c19ebef07a840146e4fcb89ac66bd89a`。E:/cgpui-01a2a94fed/r799/check.py 复核对 796 的 27 个变化文件、34 处局部重绘结构、23 处绘制流结构与 Dock、架构 337 项和独立头 140 项的登记，未当作 C++ 实跑。799 冻结树 Python 153/153，分类同第 796 版，fixtures799.log SHA-256 `eda81f0690dbbdb00577420e3d3730e08fc7f3a4d3411e20769e679107780a0a`。
- `green799a` 第二道预检 120 次，110 次有其他编译作业，未启动。`green799b` 通过预检，Windows x64 MSVC Release 54.52 s，定向 13/13：绑定失败、通道、逐字节区域、几何与历史，Dock 顺序、延迟恢复和事件循环，另五项结构。回执 SHA-256 `919c222056d5918cfcc68e337c0aaf8948bbedff7f796e07b5fc48f0bfef556e`。与失败版本核对测试源文件字节相同、1,327 个共用支持对象哈希相同，两次均另编目标创建实现，失败注入由退出 3 变为 0。仅 CPU 桩验证错误路径，不模拟实际设备失去显存。
- `blur799a` Windows x64 MSVC Release 定向 5/5，Intel(R) Graphics、LUID 75335，Vulkan、无软件及回退。重编目标创建和测试支持，复用 1,336 个输入未变的对象。原始几何 120 对帧含模拟设备丢失，文字图像 140 对，背景模糊 100 对，另复核 0/5/9 离屏通道数、既有背景模糊像素。回执 SHA-256 `c993524891a8603ec082f59290dc97d4cfea1e3196fb8233b216d2d885eba784`。
- `effect799a` 同一构建的独立 S1 入口，Slang 2026.1-52-gc8ddf20bb 从 799 冻结版 progress.slang 打包，核对源、包装器、四段及包 SHA-256 `9dec54d424b5980eb872cf1912d23fa56b507f0ccf6a85a1163240ce2f78a97f`。缺参数、文件不存在均退出 2；有效包 100 对帧，回执 SHA-256 `27b4acd5a0276918b52359c5af3c4127843ebafcb82dfb2b2781c42f95971f34`。两次运行合计 460 对完整 RGBA。64×64、96×80 下文字、图像、两者同现、单区及双区背景模糊、S1 和两次模糊中间插入 S1，七种各三次完整逐图恢复，共 42 次。采集路径不推断性能；不是物理出光、真实拔卡或跨系统验证。
- `states799a` 8 个子进程均退出 0，最小化及最大化共四条 `normal_position=unchanged`。最后一次空闲复核有其他作业，**整组不签收**，未写整组回执。`close799a` 35 次预检未满足条件，没有启动异常关闭负测。预检 SHA-256 `f33096d1eb4a7c1b8991844d22c949f7138741f94f37c720ad19d86620d9db95`。未停止外部编译或 WSL。
- 空闲后按顺序用 `$e='E:/cgpui-01a2a94fed'; $pin='919c222056d5918cfcc68e337c0aaf8948bbedff7f796e07b5fc48f0bfef556e'`，`pwsh -NoProfile -File "$e/r799/close.ps1" close799b green799b $pin 120`（只关闭本次自建进程的窗口），再用 `pwsh -NoProfile -File "$e/r799/states.ps1" states799b green799b $pin 120`。两组独立，从第一项重跑，不能拼接。P5 另用 `pwsh -NoProfile -File "$e/r797/theme.ps1" theme a 120` 验 796 冻结版静态主题与 16 种租约，定向编译只用作功能及租约验证；正式帧时仍需完整工作区构建与配对。

## 2026-12-26 · 800 · P6 混合图文无读回测量

- [测量与复算](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-800-轮混合图文的无读回测量)在原几何负载上交替显示单字形、单图、两者同帧。像素前置与小窗口验证共享[逐图恢复检查](../../tests/renderer/vulkan_damage_sequence_test_support.cpp)，逐帧核对首传、驻留、墨迹和底色。插桩数索引及非索引绘制，拒绝以读回抵充上传。无转发组不采图像序号、不作 GPU 时间归因。新增 600 / 200 / 200 / 200 帧四类统计和离线校验，两种计时方法分别配对，不跨组相减。未改 SDK 或默认策略。
- E:/cgpui-01a2a94fed/800.json 共 8,362 项，较 799 改 31 项，SHA-256 `d0869f18618be719772b65316ce043a6ed29a610c6111f143422d307180a7927`。冻结树与工作区核对通过。`r800/check.py` 核对 37 项局部重绘、28 项计时探针结构、23 项绘制流结构、Dock 和架构 337、独立头 140 的登记及链接空白，不是架构程序实跑。
- 第 800 版 Python 164/164：Dock 32、静态主题 28、Progress 28+7、Component Lab 10+6+6、桌面租约 8、Vulkan 局部 39。日志 `fixtures800.log` SHA-256 `e154e75635444e475ff571401e4996c1de2663bae0faba640c2138fb45658278`。另用 `r800/oracle.py` 核对 3,600 对位置和 27 组非轮转顺序。合成序列不当作真实交换链行为。
- 用 `r800/old.py` 从 762 与 773 版计时原始日志复算，两份 P6 几何对照各 6 对，输出与已存比较一致；数据库均不符合新增混排入口要求，按预期拒收。`r800/themes.py` 复算 773 版 DX12 和 Vulkan 静态主题两份比较及 780 轮的准入分析，也与归档一致。均非新采样。
- `close799b` 第二道预检 120 次均有 2–5 个其他作业，未启动 Dock 异常关闭测试，预检 SHA-256 `54c9d20c018fdcef93590d22ec0164b0461220d3d9ec1090d1cb1807ed8dcab2`。同版下次用新标签 `close799c`，四态仍需整组重跑。Windows 本地桌面仍为单屏 2560×1600、144 DPI、系统报告 240 Hz，不签异 DPI 双向、实物拔屏、独立 Linux 或 macOS。
- `mixed800a` 构建前 65 次检查中 49 次有其他工具进程、11 次无冲突但余量不足，另 5 次不连续。未启动编译，记录 SHA-256 `63b75b6ac4e3d3124b30d88661b4cc697901e4aa5768a89068b17d332727223c`。空闲后先 `python -B "$e/r800/snapshot.py" verify`，再 `pwsh -NoProfile -File "$e/r800/run.ps1" mixed b 120` 验十项无窗与结构，成功后按实际回执 SHA-256 用 `pwsh -NoProfile -File "$e/r800/smoke.ps1" smoke800a mixed800b $digest 120` 核十种占用退出、非法参数、混排逐像素及四个无读回模式。定向程序不代替正式主工程配对。

## 2026-12-26 · 801–802 · S1 单目标、Metal 与 H2

- `mixed800b` 预检后在外部定向脚本登记断言处停止。历史与几何两项属于 Windows 和 Linux 共享条件组，原脚本只查无条件和 Windows 专属组。修复 `E:/cgpui-01a2a94fed/r800/run.py`，现在三组总计恰好一次。十项输入准备通过，未编译。仍用 800 冻结版，依次用 `mixed c 120`、成功后用 `smoke800a mixed800c $digest 120`，不复用失败轮标签。
- [从同一源直编单目标](../../scripts/dev/pack_effect.py)与 [MSL 包装](../../scripts/dev/effects/rectangle_metal.slang)不改变默认双包。S1 v2 只保留一对阶段，DXIL 1/2、SPIR-V 3/4、MSL 5/6。Metal 使用设备侧源码编译、弱身份缓存、共用几何、独立批次和可见提交计数。B3 资源清单检查实际目标，原 S3–S5 裁剪器拒绝 S1。增加[中立载入反例](../../tests/renderer-neutral/effect_target_test.cpp)及[错目标原生探针](../../tests/renderer/effect_target_probe.cpp)，检查预建和两次拒绝，成功帧依次 25%、50%、75%。
- H2 兼容原双目标流程，支持单目标配置、快照缓存与出错保留。Cocoa 全套 Progress 检查及 H2 探针共用原生事件循环退出。第 802 轮补 [Windows 单目标预览](../../scripts/dev/preview_effect.ps1)、[单目标五项回归](../../scripts/dev/probe_progress.py)和[独立 MSL 测试](../../tests/renderer/metal/metal_effect_pixel_test.mm)。手写测试 MSL 只检查传输、裁剪、混合、失败候选及恢复，不代验 Slang 包。离线检查六点坐标与包外层，`r802/reference.json` SHA-256 `f0f8e533ed58d4465700c94203ec41ea0c6c9c71b2a6146fc03e9de4e9e68051`，无设备。
- `801.json` 8,375 项，较 800 变化 66 项，SHA-256 `8ded8afb12688da24b2f54be49e684c5514c69bd643347456df0104fea614e6e`。第 801 轮夹具统计器遇到单数 test，修正计数后整组重跑，254 通过、8 跳过。`802.json` 8,377 项，较 801 变化 12 项，SHA-256 `8ce0dae3444029ad99266cd554f23702ae008c6e811c41b733280d52c4f667ee`。两版都在创建时逐项比对工作区、冻结副本和清单。802 版 19 组 Python 共 265 项，257 通过、8 项真实编译工具测试未启用，`fixtures802a.log` SHA-256 `4775e0db691cde632b8e5f48f4a8f263a0099b118dbf7364fbf8b4a0ab5bd25e`。包含用 PowerShell 7 真脚本配合替身构建与子进程检查参数转发。静态核对 44 处 live、18 处 custom、29 处 shader target 守卫及架构 337、独立头 140 登记，不是 C++ 程序实跑。
- B3 仅用 `r801/replay799.py` 复算第 799 轮已验 Progress 包：源、包装器和双目标参数未变，另核真实阶段标识与能力。按 v2 记录布局在内存复算，默认、仅 DX12、仅 Vulkan 各 13,868 / 11,044 / 2,840 B，同名单文件 DEFLATE 9 分别 6,149 / 5,121 / 1,146 B。两种 v2 合发原始字节反增 16 B。回执 `r801/replay799.json` SHA-256 `486b5c88e9d4846c5650a0a914cb813c6a6b1ae888cb0154044a0c8d6bb74921`。不是新版编译产物、MSL 结果或 EXE 缩小。
- `msl801a`、`msl801b`、`packs801b` 分别 35、120、50 次进程预检未通过，最后两组每次有 1–6 个其他作业；`packs801a`、`sone801a`、`sone802a` 分别 55、45、16 次可提交额度不足或不连续。最后一组采样中断约 40 分钟，未启动任何编译，不作持续负载判断。恢复后再次核对相对 800 的 71 个源码与文档路径都匹配 802 冻结版；本机仍单屏 2560×1600、144 DPI、240 Hz，不能验证异 DPI 双向拖放、实物拔屏或独立系统。
- 空闲后用 `$e='E:/cgpui-01a2a94fed'; $pin=(gc "$e/r802/source.sha256").Trim()`。先 `python -B "$e/r802/snapshot.py" verify`，再串行 `pwsh -NoProfile -File "$e/r802/packs.ps1" packs802a progress $pin 120`（实编四包，先核 Metal 反射与生成绑定，再核 v1、v2 阶段和文件）及 `pwsh -NoProfile -File "$e/r802/neutral.ps1" sone802b guards all 120`（无复用对象的定向 mcpp，4 个实现、1 个中立装载、8 个结构测试）。这不代替完整 workspace 编译、[原生错目标与像素](../../docs/custom-effects.md#错目标原生验证)、H2 及各端完整验收。

## 2026-12-26 至 27 · 803–804 · S2 全后端换序与 Metal

- 第 803 轮将[两遍滤镜](../../docs/image-filters.md#metal-候选路径)接入 Metal。单独的 Slang、可选生产包和延迟管线；同一命令缓冲按源上传 → 横向 → 纵向 → UI 提交。跟踪纹理持有在途引用，旧任务完成不能把新快照标为已上传。三端都在普通位图失效之前检查预算。另修 Metal 队列满时的可重试状态及 [MPS 裁剪原点](../../src/renderer/metal/metal_backdrop_blur.mm)，补三槽占满与非周期偏移像素回归。仅核对状态分支和离线坐标，不是 Apple 设备执行。
- [最多四槽的通用规划](../../src/renderer/planning/filter_slots_internal.hpp)先按完整身份保留槽，再按尺寸复用整套附件和描述符，DX12 跳过未提交槽，Vulkan 在栅栏后重排。新增[排列对照](../../tests/filters/slot_order_test.cpp)、[弱引用与异步完成反例](../../tests/filters/metal_reuse_test.cpp)。E:/cgpui-01a2a94fed/r803/oracle.py 的独立模型枚举 8,272 组请求，每组与全部 24 个排列比对；16 帧换序与换色序列固定位置 19 次 / 2,660 B，先保留身份 3 次 / 420 B。回执 SHA-256 dfcac211112d813ba0539d8b561eae0ccd09e12c8d46c782929fd7ccef455e73。不是 C++ 运行、PCIe 流量或帧时结果。
- gen803a 140 次内存预检未通过。gen803b 采样跨两次长中断，不对间隔做负载推断；最终两道检查通过，Slang 2026.1-52-gc8ddf20bb 在 E 盘固定输入实际生成顶点 632 B 和片元 2,512 B，第二次 --metal --filter --check 通过。核对源、生成脚本和输出，片元只有 texture(0)、buffer(0)，无采样器。两段 SHA-256 分别为 92d47adfce7450da53476fd94de7212124f915c29f7c26079f2a75e23eda2715、05df3faaa37dcec4c912bcfbbc2a4628b3a5d94f95d9af24c70a50b447d218e1。S1 的 packs802a、packs802b 分别在第一道和第二道预检用尽 90 次，没有启动四包编译。
- 第 804 轮在[验证入口](../../scripts/dev/check_filter_probe.py)共用[日志校验](../../scripts/dev/filter_evidence.py)，Vulkan 保留同步验证层要求。三端按顺序核对后端、设备代次、表面、三次复用、12 帧无读回、换色与相邻块、两项预算、五次暂存和两次退役；拒绝合并会话、缺行、换序或软件设备冒充硬件。Windows 桌面被占用返回 6，Cocoa 提前终止不得跳过检查。新目标 28,005 点不回填旧版 26,885 点记录。
- 两份工作区、冻结副本及清单创建时均逐项核验。803.json 8,399 项，较 802 改 64 项，SHA-256 bf35c1a962ed38fe53fdfb3fe303680fc793817bcd042da9c5bce7c415accdbb；804.json 8,401 项，较 803 改 9 项，SHA-256 5d0e3b430ecc53f1a129f27272104581fcbab067bc8a22d27ff9f3fac033f7a6。冻结树 Python 分别 277 通过 / 8 跳过、285 通过 / 8 跳过；跳过项需要实际编译工具。fixtures803a.log SHA-256 365cfc6580bfaa1639bee65cfefc035b26c8dca1633d295e096b2634f116bd21；fixtures804a.log SHA-256 e4c78c54b5776a821972a2d04234f2ed22c48af7447eeffe2fee05d0c239e012。
- r804/check.py 静态复核 36 处 Metal、45 处滤镜结构检查、12 份 Slang 与 26 份生成文件哈希关联、338 架构及 140 独立头登记。r804/payload-oracle.py 用真实 G1、S2 阶段与合成 arm64 macOS 文件头验证三种正确组合，拒绝 40 种混入、重复或截短。回执 SHA-256 ad97e313d08c4fac391c4e9ac0697339c107dff808ebb1d67b94385151266d66；无真实 Mach-O 构建或原生签收。12 月 27 日 00:37 Win32 非远程、单屏 2560×1600、系统 DPI 144、Intel 240 Hz，仍不能验证异 DPI 双屏或实物拔屏。独立 Linux 和原生 macOS 分开等待。
- 804 冻结树结束时再次完整比对 8,401 项，与工作区一致；相对 802 的 66 个文件另验空白与 Git diff。首次请求 stwo804a 早于准备完成，在启动脚本前退出；准备完成后重试，第二道进程检查 96 次，仅 2 次没有冲突，未启动 C++ 编译或原生程序。预检 SHA-256 8ccf12483ffa91d7a7463c63f96c593b526dea23a1375994a341ba1b2ae74c3b。未改动或停止其他构建。
- 下次空闲先用 $e='E:/cgpui-01a2a94fed'; python -B "$e/r804/snapshot.py" verify。串行执行 pwsh -NoProfile -File "$e/r804/devices.ps1" devices804a guards all 120（输入 e72145191ab00763b4972045e683274d4f09ed3162b38b9131df245e3b360577，无复用的 30 个编译单元与 23 个用例，含 S1、S2 和架构。将原生探针与平台后端编进静态库不等于运行它们）。另用 $pin=(gc "$e/r802/source.sha256").Trim(); pwsh -NoProfile -File "$e/r802/packs.ps1" packs802c progress $pin 120 检验 S1 冻结输入，勿与真实 S2 的 MSL 编译混为一项。正式工作区、原生像素、H2、P6 与 Dock 四态及异常关闭仍按各自计划补验。
## 2026-12-27 · 805–806 · S3 单目标、Metal 候选与 B3 阶段复用

- [S3 候选路径](../../docs/mesh-passes.md#metal-候选路径)：默认保留双目标 v1。CGMP v2 可从同一源直编 DX12 / Vulkan / Metal；目标 3 沿用 5/6 标签，只接收独立网格，不扩大 CGCP / CGGM 的允许范围。MSL 复用原四个槽中的两个，不添加常驻阶段数组。Metal 与 G1 共用私有颜色/深度附件及清屏规则，S2/S3 共用[整槽重排](../../src/renderer/planning/offscreen_slots_internal.hpp)。完成标记独立于槽和快照，失败或尚未完成重新绘制。新增[排列与迟到回调用例](../../tests/meshes/metal_mesh_reuse_test.cpp)。
- 806 版[统一探针](../../scripts/dev/check_mesh_probe.py)分别约束 Win32、X11、Wayland、Cocoa、请求与实际后端、软件开关、退出码和整组帧序。Metal 必须提供错目标包，拒绝后要求原位图保留、换序读回，退役和提交计数仍正确。Metal、DX12 不借 Vulkan 验证层签收。S2 与 S3 共用原生帧池，Windows 正常和恢复入口先取桌面互斥。Mach-O 另查四个程序不含外置 MSL。未运行 Apple 编译器或原生设备验证。
- E:/cgpui-01a2a94fed/805.json 共 8,422 项，较 804 有 67 个变化路径，SHA-256 41a28d5b9c2f269b36a9e6c95962c66a0bf4f4a505a565d5ddc824af9fc02bfd；806.json 共 8,430 项，较 805 改 17 项，SHA-256 f056f006e799eae3d10085d3dfb81b9dbcf1c29fd7ce52cc81cba534b2a040cb。末次 compare 与工作区全量一致。两版 79 个不同路径另核空白及 Git diff。r806/check.py 静态核查 S3 Metal 34、网格 45、S2 Metal 36、滤镜 46、目标 34、架构登记 339、独立头登记 140，另核三平台源清单和生成着色器。非 C++ 实跑。
- 冻结树 Python 805：300 通过、10 跳过，fixtures805a.log SHA-256 cf8676095c80e7caec7c44a15af71fde9e0a9ded5f826732f4cb2a49109d7ff7。806：316 通过、10 跳过，fixtures806a.log SHA-256 0159fcc1bcc3e1a185d0fb270f12f1ca26c6b01445de5aa7852da65f318f8da0。跳过的是需要实际 Slang 等工具的十项；日志反例、模拟子进程、手工构造阶段和合成 Mach-O 均不代签。
- [跨包阶段复用试验](../../docs/shader-targets.md#跨包阶段复用试验)以历史的七份 v1、七份对应回执及十四份实际裁剪包为输入，r806/inputs.json SHA-256 c63ad9f65db7aea7b6c1f0ebe7260549894f5c3caef1995cfa8246640536baae。r806/stage_audit.py frozen 正反输入次序输出一致，九组均核对逐字节还原。r806/independent.py 不导入被测代码，只假定 S5 copy 和 swap 共用顶点阶段，九组重建 ZIP 摘要一致，independent.json SHA-256 e8043bf65deb350d028c20c60f69ba6ec1cf3ce5ea252e9368d8d0c08f1111a4。七份双目标 ZIP 少 1,266 B；S3 两份双目标反增 13 B，不接入发行。未把外置压缩计为 EXE 或 GPU 收益。
- devices804a 预检 120 次中 118 次冲突，未启动编译，预检 SHA-256 c148c34f26cf37cdd7110c53265808bfeeb0d85b21c2ef419e6fb01780fc49a7。806 外部复跑脚本区分首道预检和构建前复检标签以免独占样本文件重名。01:01 本地非远程 Win32 仍为单屏 2560×1600、144 DPI、Intel 报告 240 Hz；无实物异 DPI 双屏拖放、拔屏、独立 Linux 或 macOS 签收。没有终止其他作业。
- stage805a 第二道检查 180 次均有冲突，预检 SHA-256 ea3a83987a5c6481ea55e9355b498bc643f309dfe015088375b4607aea58f580，未启动 Slang，采样有长时间间隔，不能算连续负载。09:11 复核，仍有两个 WSL 进程，显示拓扑仍为非远程单屏；重验相对 804 的全部 79 个变化路径与 806 一致。
- 下一次空闲先用 $e='E:/cgpui-01a2a94fed'; python -B "$e/r806/snapshot.py" verify。串行执行 pwsh -NoProfile -File "$e/r805/stage.ps1" stage805b tint shared 120（先看真实反射及 MSL，检查 mesh_vertices、mesh_layout、常量布局与未使用参数）；再用 $pin=(gc "$e/r806/source.sha256").Trim(); pwsh -NoProfile -File "$e/r806/packs.ps1" packs806a all $pin 120（核对 S1 Progress、S3 tint/swap 的两套直编与默认包同源阶段、MSL，补六个编译测试文件）。另用 pwsh -NoProfile -File "$e/r806/devices.ps1" devices806a guards all 120，外部定向 mcpp 输入摘要 2562bd3f3fc8893b1abc8c673d1e8dad34ce2b3319ccfc63755af7765c5ebb4c，45 个库单元与 30 个测试，包括 S1、S2、S3、S5 错目标和结构；编进静态库不等于运行原生探针。工作区全量、Win32 双后端错目标和恢复、Apple 设备实测、P6、H2 与 Dock 四态及异常关闭仍按各计划另验。

## 2026-12-27 · 807–808 · S4 Metal、真实 Slang 反射和原生 ABI 用例

- [S4 候选路径](../../docs/compute-passes.md#metal-候选路径)：CGCP v2 可直编 DX12、Vulkan、Metal，默认仍是 v1。Metal 使用 7/8/9 及带组宽的内核名，加载、清单、外置程序检查相互核对。不向 CGGM 扩展。每次提交前先验可见任务，分配同时匹配尺寸、输入数和桶数。只跳过已确认的同一输入上传，不跳过清零和计算。S3/S4 共用窗口、提交与命令行，不共用验收数据。S4 的 [Metal 异步审计](../../tests/compute/completion.cpp)逐批核对 23 次完成 / 89 次调度，包括无读回 12 批 / 48 次，退出前集中核实，不在生产路径增加等待。
- stage805b 第二道预检 120/120 有冲突。stage807a 两道检查均通过；真实 Slang 2026.1-52-gc8ddf20bb 直接编译 tint 两段（2,037 / 939 B）和 count 64 三段（1,480 / 384 / 1,282 B），保留反射和未改写的 MSL。输出有针对跨目标 register 的 39029 警告。最初校验错误地假定参数声明顺序就是绑定顺序；实际顶点和内核顺序为 2/0/1，计算的显示片段为 1/0。S3 反射含 uniformStride=16 与复数 bindings。已改为[逐资源匹配槽号](../../scripts/dev/metal_bindings.py)，并用错绑、重复和乱序反例核对。
- E:/cgpui-01a2a94fed/r807/stage-replay.py 对这五份真实阶段及反射回放冻结打包器，不重新调用编译器。另从字节独立生成分段、组宽、填充和校验，与回放包逐字节相等。tint 3,016 B、count 3,204 B，拒绝错后端、改组宽和截短。用合成 arm64 Mach-O 头、实际 G1/S2 源和五份外置阶段对照，五个程序各混入一个阶段的 25 个反例全部拒绝。stage-replay.json SHA-256 6bd00ed14131062aa1bd9153013bdff404de645e4c57cc6ebd62c80611ae5750。不是完整 CLI 直编、真实 Mach-O 或 Apple 设备编译。
- [第 808 轮原生 ABI 用例](../../docs/macos-validation.md#s3-and-s4-independent-shader-abi-tests-native-results-pending)只在 macOS 测试发现中登记。S3 分段绘制、深度、混合和反序；S4 三种实发组宽、尾组、空桶、溢出、重复绘制、等规格只换一份输入。都用手写可信 MSL，故意编译失败后检查上一帧保留及后续恢复。r808/independent.py 以独立标量模型核对 S4 预期 12,288 点，换序和换输入分别改变 24、16 点，暂存 908→908→1,168 B。independent.json SHA-256 f9623781a9bd0052d03ee67588f07aa7b73ac5e6f0482df1416b05829dd5a116。不是运行这两个用例。
- 807.json 8,459 项，较 806 变更 85 路径，SHA-256 1e98aa396372b33e4ca7de035fc1556d0ed13ecff4d53a77d43cb82cc8763e64；808.json 8,461 项，较 807 变更 8 路径，SHA-256 08bae734d4d79c4268952d1f1d6b41dab407a0df7aa2fc3d4eab52708ebfb5c4。两次建立时均全量核对，最后复查 88 个不同路径、空白和 Git diff。两版冻结 Python 各 333 通过、11 个真实工具链测试跳过，fixtures807a.log、fixtures808a.log 分别为 ed55214d2ea90605b1d58a78c1d4baf77b7da1762a01b0efa93ac277d7dca67a 和 34e15ea11e07fbc6526ccd0427ddf25a9c8491417c72d4fd3eae65b71e86aa32。808 静态核验 S4 Metal 39、计算 56、S3 Metal 39、网格 45、目标 35、340 架构与 140 独立头登记。非 C++ 实跑。
- unused807a 第二道预检 90 次中 87 次有冲突；packs807a 第一道 80 次剩余提交额度最高 2,157,336 KiB，未达 3,200,000 KiB。未启动这些编译或打断其他进程。10:07 Win32 非远程、一个 2560×1600 显示器、144 DPI、Intel 240 Hz。无实物异 DPI 拖放、拔屏、原生独立 Linux 或 macOS 验收。
- 空闲时先用 $e='E:/cgpui-01a2a94fed'; python -B "$e/r808/snapshot.py" verify。下列串行，各自保留两道检查：pwsh -NoProfile -File "$e/r807/unused.ps1" unused807b tint shared 120（未使用 uniform 与 S1 Progress 的实际 MSL 和反射）；$pin=(gc "$e/r808/source.sha256").Trim(); pwsh -NoProfile -File "$e/r808/packs.ps1" packs808a all $pin 120（6 种程序、四种包、七个编译测试文件）；pwsh -NoProfile -File "$e/r808/devices.ps1" devices808a guards all 120（Windows 定向 mcpp，55 库单元、37 用例，输入 58bd3e83b55aa043cb4d2ff6f09bab7ceb99745ce28d27cffe52ed8b0c428ad2，非原生窗口）。整工作区、Windows 双后端与恢复、原生 Mac、独立 Linux、P6、H2 和 Dock 各项分开补验。

## 2026-12-27 · 809 · S5 Metal 帧计划与真实编译器阶段

- [S5 Metal](../../docs/render-graph.md#metal-候选路径)：CGGM v2 目标 3、标签 5/6，保留默认 v1；S3 布局加片段纹理 0、同坐标 mip 0。中立加载、清单、打包和分包检查拒绝 S3/S5 改魔数冒充。统一 S2–S5 可见帧计划，先合并显式与隐式依赖、核对上限、准备消费者，再编码计算、滤镜、网格。只读本帧已编码的同尺寸上游，只有独立 S3 复用成功完成的颜色。S4 完成观察移至提交前。修正 Metal 裁剪诊断，混合计划 8 图 4 批按实际提交 6 图 3 批，全部裁剪时只清屏。两图各 24 种排列的 CPU 用例、独立手写 MSL 测试和四次外置探针均已登记，未当作原生通过。
- stage809a 和 unused807b 首道各 120 次未满足额度。stage809b、unused807c 通过两道预检，实际 Slang 2026.1-52-gc8ddf20bb 输出 S5 copy、S1 Progress 和 S3 不读用户参数的 tint 各两段 MSL 及反射。S5 片段 shaderResource 和 descriptorTableSlot 都为 0，读取 position_0.xy、mip 0。保留 39029 及 39001 等跨目标寄存器警告，Metal 缓冲、纹理分属两个命名空间。S3 未用参数仍为 used=1，不声称剥离。
- E:/cgpui-01a2a94fed/809tools.json 共 8,479 项，SHA-256 6c8c6e100c7d9845ef8fa5f39015dd3153914adc5a09f95969d6244c2f5d0737。r809tools/replay.py 用上述六段及 stage807a 五段真实字节和反射回放冻结打包器，独立重建包逐字节相同：count 3,204 B、tint 3,016 B、unused 2,616 B、Progress 3,144 B、copy 3,204 B。9 段 × 6 合成 Mach-O 的 54 个泄漏反例均被拒绝，r809tools/replay.json SHA-256 c96568e74aa836a23877769b58fe4ccf0aa494b302de61e6b87f44f486cb9b1b。不是完整 CLI、Apple 设备编译或真实链接。
- 809.json 8,479 项，SHA-256 f6e6ae08bf0dfda2f483a6de9802be3444aaaced6ef0f1e3570ff28745465b31。较 809tools 的 11 路差异不涉及 Python、编译器或 Slang 源；较 808 改 71 路。创建时双侧复核、空白和 git diff --check 通过。静态图守卫 37 项、目标 35 项，登记 341 个架构和 140 个独立头。冻结 Python 348 通过、12 个真实工具链测试跳过，fixtures809a.log SHA-256 a096da42ba71885616c107bcebf15a47ed45b9ff5c196c5c4c596fbe0f9681c1。
- devices809a 实启 Windows 定向 mcpp，扫描 s5_recovery.cpp 时 C1083，外部试验清单漏了 src/renderer/vulkan，真实 tests/render_graph/mcpp.toml 已配置。仅修试验清单；devices809fixa 第二道 90 次中 76 次冲突，未复编。packs809toolsa 和 packs809a 第二道未过（后者 85 次中 78 次有冲突），未启动 CLI。10:34 本地非远程 Win32 单屏 2560×1600、144 DPI、Intel 240 Hz。未打断他人编译，未作异 DPI 双屏、拔屏、独立 Linux 或 macOS 验收。

## 2026-12-27 · 810 · S6 Metal 帧内录制与七消费者隔离

- [帧内 Metal](../../docs/native-passes.md#metal-候选路径)：独立 SDK 无关叶头、工厂和可选包，按渲染器实例整批绑定，显式/隐式离屏任务统一预检。按快照再按尺寸复用，不复用像素，每个可见句柄独立透明清屏和编码器，最后合成 UI；命令缓冲独立保留最多四份回调状态，完成时释放。渲染器销毁即撤销绑定，未呈现帧不得补录。CPU 测试含同址不同控制块、24 种排列、两批乱序完成和预算。无外部导入或设备自动重建承诺。
- 原生探针要求两个窗口在同一个非零 registryID 上仍拒绝借用，五次对照 61,440 点、9 个附件退役、18 批 66 回调成功（含 13 批 49 回调不读回）。CPU 测试和探针按目标选适配器，macOS 不再无条件带入 Vulkan 工厂。独立[七消费者检查器](../../scripts/ci/check_metal_consumers.py)核验 G1/S2 固定源码、S3–S5 七包缺席、S6 内联函数只在原生探针。合成负例不能代签真实 arm64 Mach-O，Darwin 链接图另验。不能仅凭 software=0 或 registryID 自证真机。
- 810.json 8,505 项，较 809 改 61 路，SHA-256 35867b65c16205f6e890ed947883106a438646f09cfcf57e92af910f0e1f236c。创建时双侧全量一致，变化路径空白、文档链接、git diff --check 通过。静态 metal_native 36、metal_graph 37、native_pass 31 个显式项及动态循环，架构/独立头登记 342/141。真实 C++ 与静态扫描分开记录。冻结 Python 367 通过、12 个真实工具链测试跳过，fixtures810a.log SHA-256 621e954519216c4f307fcbc16193744003fb8ed4b0f15eb456fcb1eb51e33535。独立定向 mcpp 输入 13bcdb96deeb317f482f3280078a4ed4b7f4d19e835744953843434bfe5fdf1c，79 个库单元和 51 项测试，已包含 Vulkan 路径。

- 810 后补实测。devices810a 第二道检查因冲突未过。devices810b 的 79 单元 + 51 测试实际编译后，外部工程误把含 6 个额外入口在内的全部公共对象直接链接进各例（LNK2005、LNK2001/2019），没有运行通过。按 test.ninja 和 COFF 未定义符号核对，保留 51 例不变，仅外部实验改为 38 个实际依赖的支持单元。devices810c 通过两道预检，Release MSVC 19.44、mcpp 单 worker，51/51 通过，输入 06b59fc3d1a7ded004ee97d917c8af07026159db5d89254ac42258490de41a30，devices810c-verified.json SHA-256 3b0a0b514ec1d3fd829c4e5d9537a316389c0aebb2164d4cd859dfad2f5c1b46。此前各轮带额外入口的外部工程清单均不能直接用于验收。
- packs810a 用真实工具产生 8 × 4 个程序包，逐阶段校验通过，但最后一个文件 graph_mesh_target_fixture_test.py 的忽略采样负例未报错，整体退出 1，不生成通过回执。保留失败日志 SHA-256 17180a4fbc29003a72b76ac334c44d8b047cde05bd095603c5648e3c9a5cf325。

## 2026-12-27 · 811 · S6 外部 Metal、S5 实编修正与 B3

- [Metal 外部图像](../../docs/external-images.md#metal-候选路径)：独立叶头和 external-metal 包；整批检查所有候选再检查发布，拒绝尚未完成的纹理与其他图像别名。相同设备的独立纹理支持同帧录制、一次性标志或独立生产队列的 MTLSharedEvent。未到达则不提交该图，不等未来值；提交成功才发布缓存，失败清理候选；命令缓冲独立持有在途租约。Dock 探针分常规与独立队列；两窗必须核对同一非零 GPU registryID，冷/热缓存回滚，直接运行以 55 秒进程上限覆盖生产提交前的第一帧。Cocoa、真正 Apple 编译、物理 GPU、退役和设备丢失均待验。
- ignored811a 仅去掉 copy.slang 的上游乘数。真实 Slang 负例片段 SHA-256 63ec435c4c7e67b6e3e003984bbf36d3b4ac5b6f4195c4bbf5c5a9591393b2a9，和正例的反射文件完全相同，SHA-256 330f1b1756157cee95efde32444bc75582ae540461fe25d9ce10f0186b6930e4。读取仍传给辅助函数但第二形参在函数体内消失。打包器限定当前 MSL 输出形状，排除注释、同名前缀、其他函数和错实参，保留直接返回读取及实际 copy、swap。编译失败保留原包与回执。
- 811.json 8,534 项，较 810 改 69 路，SHA-256 c6da9cff7743d15c7aed00ca96c4685a3b674b845a99eeae9c4a8c1c7df400f9。双侧逐文件复核、空白、链接和 git diff --check 通过。登记 343 项架构和 142 项独立头，静态 metal_external 34、metal_native 36、metal_graph 37、shader_target 37。fixtures811a.log SHA-256 365af1d223a141408a0886764ffb7f3c494cdea22d63d17e7ea56d4877b82edf，412 通过、12 跳过。
- packs811a 真实 Slang 2026.1-52-gc8ddf20bb、DXC 和 SPIR-V Tools，8 个程序各编 Metal、DX12、Vulkan 和默认双包。逐包、回执、标签、清单、组宽和阶段验证，双包阶段等于两个单目标阶段拼接，32 个文件均与 810 有效输出逐字节相同。八个编译测试文件 50/50，覆盖上述跳过的 12 项（不重复加总）。receipt.json SHA-256 e0b16c2af269ad4a341b94bcd79b0ef4c1f7f53880e0d01819f6a36efb7c8aae。
- [B3 实测](../../docs/shader-targets.md#从源直编的四组对照)：对照所有 ZIP 均解压比对。Metal 七包 22,236 B，重复 3,960 B，仅 S5 顶点 1,908 B 满足复用键；包含索引后 ZIP 7,017 → 6,704 B，不据此改变分发。含 S1 的全部八包 25,380 / 8,050 B。外置 S3–S5 实际 17 段去重后 13 段，各插入八个合成 arm64 Mach-O，104 个反例全部拒绝，前后对照通过。audit.json SHA-256 1f490807a53149f16d2c10337a82d99693bc6b989ab4e9a3916823c35ac6167f。非真实链接、EXE 或安装收益。
- Windows 隔离 mcpp Release：devices811a 的 45 个支持源、64 个测试全部通过，含外部图像 2,560 种声明、批次等待与别名、乱序完成、缓存回滚、旧 DX12 / Vulkan 外部合约和两个独立头。输入 9a27e781a5ea240f6c36393e8ac72234d9f5f758a79acd8851a0bc19e015108c，devices811a-verified.json SHA-256 78942615b356c0b9c6c1f1f45623b232a0e29644aedabfc943dd7b88be681947。独立 loader811a 通过实际公共 API 读取 32 个真实包，清空输入后仍按包中 95 段逐字节相等，2 × 24 种实际图排序通过，拒绝 164 个文件变体和 9 个隐式依赖错目标。输入 442e327167e6b692a0d707d8b4eded4b5ca785146660bc41f1d53e0d5264cbf6，loader811a-verified.json SHA-256 683bf1d8ad7d5cb6d6d152977ef8453b4f289ef9cec068a2fa93869775bc0f0a。均非 GPU、原生窗口或全工作区回归。

## 2026-12-27 · 812 · S1 / S3 / S4 / S5 双文件发布回滚

- Windows 上真实持有旧程序包读句柄，811 原版第二次替换退出 PermissionError 5，程序包未变，回执已变。新增[独立发布步骤](../../scripts/dev/shader_publication.py)，把提交阶段与编译分开，对同一目标独占替换。先保存旧回执，再替换回执和包。后者失败恢复旧回执；首次发布没有旧回执则撤销临时回执。若回执已经被别的写入者替换或恢复也失败则保留恢复目录、阻止继续覆盖。不承诺双文件瞬时原子、断电恢复或任意外部写入者同步。Windows 实际锁住包、锁住回执、释放后重试，以及注入失败和恢复冲突均通过。
- 812.json 共 8,536 项，SHA-256 589bda1b854b3bf9322af8ffd1375965d834759a96e78c6a5e8a90c4d28d911f；与 811 只差 5 路（文档、打包器、发布模块、Python 测试、live_effect 结构守卫），渲染器和 Slang 源不变。双侧全量、变化路径空白、链接、git diff --check 通过；live_effect 静态 46 项。fixtures812a.log SHA-256 55ca5b4367d49328a5ac3ff4462695595d88af1e87a6a1fb64b430040efbb4e7，417 通过，12 项工具链跳过。
- packs812a 通过双重预检，9 个文件实跑 55/55，包含上述 12 项，按用例不重复共 429 项。32 个真实程序包与 811 逐字节一致，重验 4 组 ZIP 和 104 个合成 Mach-O 泄漏负例。receipt.json SHA-256 94b6f8680e25f7d57beb958ece7fc451bebabd331c18789894c2bf32c5255f8b，audit.json SHA-256 cc3850db7ffadb63c161b6d1c41e63570f993b480550e33f48c040a11e0ed47d。11:28 Win32 本地解锁、非远程，单屏 2560×1600、144 DPI；不满足异 DPI 扩展双屏或拔屏条件。

## 2026-12-27 · 813–816 · Dock、H2 及 S6 用例发现

- [Dock 四态](../../docs/dock.md#浮窗四态恢复探针)：第 799 版单屏两后端的四个提前关闭进程返回 4，另起一组 states799d 以同一 Win32 Release 程序完整通过 8 项。该程序 SHA-256 37aff2c2142e3bf628a8e93010cca8d03b67dad31cbf9d7dc72a23ae02cc564b。重新读取 receipt、八份退出记录、原始 stdout/stderr 并以第 816 版 UTF-8 和完整行尾检查核对通过。不是执行了新版 CLI，更不是物理双屏。
- 第 813 版将 macOS 专属入口放到条件目标内。第 812 版多成员调用的外部 Metal 测试零发现不能通过。ext813c 预检期间执行会话失联，核对无进程和产物后另启 ext813d；因系统提交额度不足或其他项目编译未通过空闲检查，没有进入 mcpp，不签收 4/3/20 个成员用例。
- [H2 同版对照](../../docs/live-effects.md#同版双窗对照)：第 814 版增加双包、单目标与预建拒绝组，第 815 版增加 Win32 租约、工具共享期限与实编入口。第 816 版修复版本查询非零或空输出、跨总时限的退出与报告、其他文件带行列的错误被误认为 r4 回滚。检验原始编译退出码、实际 CGL1 诊断、r3 程序包及回执和 r5 恢复；脚本验证和窗口预建验证分开。
- 第 816 版清单 8,563 项，SHA-256 4880bb22aae8d2eac32a2db7f68f92188cf755ddf8d47c0ac79cb2956e9662c4；fixtures816a.log 共 482，468 通过，14 项需工具链。packs816a 因并发编译未通过预检，未启动实编。

## 2026-12-27 · 817 · T5 首个 Progress 复核入口

- [独立交互入口](../../tests/physical_progress/native.cpp)直接复用 Progress，首帧前预置焦点，不合成按键。逐帧核对设备、回退、视口和呈现，正常结束出具第二行。离线脚本绑定程序、原始采集、校准、标注和首尾凭据。实体操作、物理采集与来源核验仍需人工独立复核。
- 第 817 版清单 8,581 项，SHA-256 b7c96501f7a81d01902862174ac536f1d5deeb9d3c19ae14d9111fb33ba7ee32；fixtures817a.log SHA-256 78a17090ab90dc987474013d109799c072ae7cca041de5dc7d64658344a749b1。500 项中 486 通过、14 跳过，含 T5 18 个合成测试。静态核对 345 个架构目标、142 个独立头的发现清单、H2 71 条和 T5 15 条文件约束。不是完整 C++ 结构实跑。
- 以文档中的合成标注走 CLI，常规、要求 50 次、拒绝覆盖依次退出 0 / 1 / 2；估计 2,000 μs，区间 879–3,121 μs，不生成分位。只验计算与输入约束，不是设备数据。真实按键到出光、传感器或高速录像、校准与实际桌面 T4 均未签收。
- 816、817 两轮合计 46 个差异文件在当前树仍与 817 摘要一致，空白检查通过。另以 M3 的四份 Windows 历史日志复核诊断，均为 color.slang:1:36 和 3221225477 异常退出，非本版实编。817 独立解析 external_metal、native_metal、renderer-neutral 分别预期 4/3/20 项，每项应有 203/202/199 个编译输入，尚未复核实际链接图。
- 15:19 devices817a 因其他构建持续占用未通过进程预检，未启动编译。空闲后优先用新标签执行 E:/cgpui-01a2a94fed/r817/ 下的 devices.ps1（18 个定向行为与结构程序，非交互入口）、packs.ps1（32 个程序包与真实编译器夹具）、single.ps1（S6 三个成员逐个保存图）；独立的交互程序仍按文档用完整工程实编，不与定向程序混同。
- devices817b 在 160 次进程和提交余量采样后退出，devices817c 在前置内存检查退出；均未进入编译，后续 packs 和三个成员也未启动。Windows 当前仅检测到一块活动显示器，实体跨屏、拔屏和其他平台验收仍未签收。

## 2026-12-27 · 818–819 · C8-B Motion JPEG 本地文件

- [读取器和边界](../../docs/media.md#motion-jpeg-avi)：可选 `media-mjpeg` 复用现有 JPEG 解码器，不重复嵌入 stb。AVI 索引改为 8 B 块头偏移和长度，读负载前升为 64 位，支持不同压缩帧长度、空块复用、PCM 交错、定位裁切和错误重试。普通 `open_avi` 不接受压缩流。仅 Linux 的播放器和 Studio 接入新入口，Windows MF 保留；Linux ELF 检查限定两个新增对象的所属包与程序。
- 第 818 版 8,599 项，SHA-256 64baa386862d5660242936b77274238b3e1a13183b88726be7cd6a369dc154f6。第 819 版 8,603 项，SHA-256 a7f6026ad18eee14a4f4e21b2b38d2a67bda15122ecb192eeb69a2d27df370c5。后者补实际音频和窗口的显式入口、样本身份检查、时间码与颜色判据。两版与 817 比较共 50 个不同文件，819 再查当前树摘要和尾空白、7 个成员的依赖、346 个架构和 143 个独立头发现清单、25 条直接结构断言。不是 C++ 结构程序实跑。
- 第 819 版 `fixtures819a.log` SHA-256 9cc2c78040201901d82fa8023239cec4913e3bebd6cdcec8a1bbb67ebc3b45e4。26 项媒体 Python 用例全部通过，Studio 254 项通过 253，跳过 Linux 专属项 1。只验证生成、命令、拒绝跳过和合成链接输入，不是原生 ELF 或播放。四个 MJPEG 成员程序按 mcpp 清单预期每项 219 个输入，须核对实际链接。
- `drawing819b.log`：直接从 `sync-mjpeg.avi` 取包，用 Windows System.Drawing 独立解码 150 张不同图像，核对 1,800 个 RGBA 采样点和 300 项索引。1,214,058 B 文件 SHA-256 8eb99c3a5a98180ed47b7a6d15b504a8b9ee8ea84d462d8a894af92a25209553。第 817 / 819 版各自生成的普通 DIB 样本摘要均为 15652e0c21b9aef010d20cd7d92f3e1b869a6d58bd1d55745a85b66ad4239779。819 将 45,000 帧长样本流式写入摘要，1,591,920,332 B 和原记录 SHA-256 一致。没有执行 30 分钟播放。
- 第 818 版 `motion818a` 通过资源预检，Windows MSVC 19.44 Release，隔离工程经 mcpp 以 22 个源文件运行 15/15。包括真实项目 JPEG 解码路径的 150 帧、PCM 和 100 次定位，无声视频工作线程、基本损坏包、DIB 两项、会话两项、结构五项与独立头两项。核验回执 SHA-256 29712adb3e1392e134dd9456806046f479f871df830b62571f6982b3de3069ba。非完整工程、非系统音频输出，未运行窗口。

## 2026-12-27 · 820 · C8-B 提前结束的数据包

- 另用 `r819/cut.py` 驱动 818 已校验的 `mjpeg_sync_test.exe`。原样本退出 0，破坏 EOI 退出 1，但首帧删除末尾 4 字节扫描数据、插入等长空注释保留 EOI 与 AVI 块边界后，仍错误退出 0。反例 SHA-256 8f3bf42c4e74a64bd3e5a5d9519f11c7dbacbf39ea60a407e14745c2d6b51964。此结果不能仅靠检查文件长度、首尾标记和像素片区排除。
- [扫描校验](../../src/media/mjpeg/jpeg_scan.cpp)按每行 MCU、每分量采样因子核对 DC 和 AC 码长及所需幅值、零游程、转义和末尾补位，不重复执行像素重建。新增长码、真实非零 AC、FF00 和保留 EOI 的回归，Linux ELF 检查从两个扩为三个对象。
- 第 820 版 8,605 项，SHA-256 a42684f160dab19ff7b960f45f1284f9ba37cf8c5e00c9415ddbd757c3563687。与 817 共 52 个差异文件复核通过；346 个架构及 143 个头发现清单、26 条直接结构约束核对通过。媒体及 Studio 的 280 项 Python 测试通过 279、跳过 1，`fixtures820a.log` SHA-256 c061f318c4d1b2fef535730a6f9907713b268d2c0f2487a96d33736ed9570650。独立解码核对 150 张图、1,800 点与 300 项索引；完整成员清单预期每个程序 220 个输入，尚非实际链接。
- `motion820a` 在 100 次采样后未满足进程与提交额度预检，未启动编译。16:05 使用新标签 `motion820b` 再做预检。当前定向输入 `motion820/inputs.json` SHA-256 6e6e4b77ccfc7ab0985b1bbfefaa40e07340acd02be1fd24183937e299c36204，共 23 个源文件、16 个测试程序。先核对该版回执及 `cut820b` 三例，再单独运行完整 mcpp 成员 `tests/media_mjpeg`，需将 `CGPUI_MJPEG_FIXTURE` 指向 `E:/cgpui-01a2a94fed/mjpeg820sample`。不要沿用第 818 版的通过结论。

### 820 复测 · 2026-12-27

- `motion820b` 通过资源预检并完成 Windows MSVC 19.44 Release 隔离编译，23 个源、16/16，108.19 秒：5 个结构、2 个独立头、DIB 与会话各 2 个、4 个 MJPG 和 1 个合成像素判据。回执 `E:/cgpui-01a2a94fed/motion820b-verified.json` SHA-256 fcd9281dcc5790421a40a9e759b3d43b550f43532786301b2689488d46a6b20f。检查了 150 帧、288,000 PCM 帧、100 次定位和无声工作线程，不是设备输出。
- `cut820b` 用同一可执行文件重跑三例，原样本退出 0；缺 EOI 和保留 EOI 但以等长空注释替换末尾 4 字节扫描数据均退出 1，后者为 818 曾漏报的同一反例。完整成员 `mjpeg820a` 140 次进程及余量检查未通过（1,021,984–3,635,048 KiB），未开编；完整成员每项 220 个预期输入待对照。

## 2026-12-27 · 821–822 · C8-B macOS 本地媒体

- [三个可选包](../../docs/media.md#macos-本地播放)：文件解码（可信本地 WAV / AIFF / CAF）、AUHAL 输出、按 UID 只读枚举和订阅。输出以源 PCM 为时钟，工作线程提交和回收，回调不分配、不加锁，缺包补零。播放器接入三包和 DIB / MJPG，Studio 只增加输出与 AVI。新增无设备 PCM 渲染和双线程队列测试、只读 HAL 及离线 CI；授权设备测试含 3 路会话、100 次定位、变速、重开与选路。未引入第三方播放框架。
- 822 加入按所属 Metal 图层观察 AppKit 全屏进入和退出完成的字幕探针，保持七次窗口读回、全屏字幕和恢复检查；合成时序判据不代表实际通知。窗口、Studio 和长播均有单独入口；Cocoa 退出不借进程提前退出判成功。Linux / Windows 共用探针需另回归。
- 821 冻结 8,639 项，SHA-256 9c4f9cb07ae1fee10874d868cce0269c08d4f501ca941376458bc0320b8ee207。对照 820 核对 67 项，10 个成员、347 架构与 146 独立头、播放器 23 / 媒体 15 / 队列 2 / MJPG 4，直接结构约束 29 + 20 条。修正临时链接检查工具对带空格 Markdown 示例的误判。`fixtures821a.log` SHA-256 1d0d47001cd80ebe3a1dfa606eba2f2c8aafa743e80144b0418c80a9f5a11e81，媒体 Python 31/31，Studio 253/254，跳过 Linux 专属项 1。`pcm821a` 首预检 120 次 604,724–3,047,172 KiB，未启动编译或后续 `motion821a`。
- 822 冻结 8,643 项，SHA-256 3616e8bccc813acbe40ed1e9efefec861800b2601a07a638c0d35929845813ad。新增差异 15 项、两轮合计 74 项，播放器 24 项，直接结构 29 + 26 条，其余发现数相同。`fixtures822a.log` SHA-256 06159616a33f3d98663761c7faf3c60b4971c201fcfb464905f2ace30b0779df，Python 284/285，跳过 1。定向 23 个源、22 个测试的 `motion822/inputs.json` SHA-256 f3876a961ef9172ba33af0b02931640738aec0149af769ab3810322cbe1a056d。`pcm822a` 120 次首预检范围 31,336–2,356,360 KiB，无连续 3 次超过 3,200,000 KiB，未启动编译，后续 `motion822a`、`mjpeg820b` 未执行。以上新增验证不含 Apple SDK 或原生运行。

## 2026-12-27 · 823 · B4 macOS 音频依赖核对

- [直接导入核对](../../docs/media.md#macos-直接导入核对)：对 4 个薄 arm64 macOS 可执行文件按双层命名空间、加载命令和未定义符号的库序号核验。空窗与普通示例拒绝三种音频框架；Studio 与播放器均需输出，文件与设备监听仅可进入播放器。新增 7 项合成用例并接入 Phase H 的夹具步骤。改名 PCM 测试中的 `clock`，避免和 C 标准库的同名函数冲突；未据此声称原生编译通过。
- 823 冻结 8,646 项，SHA-256 9d885f17e54c9ff2b8dcd4e3fa1c93e1038e06df59f853b07983d531e7464ce6。对照 822 差异 9 项，三轮共 79 项校验，10 个成员、347 个架构、146 独立头、24 / 15 / 2 / 4 个媒体程序发现清单，直接结构约束 29 + 28 条。定向 23 个源和 22 个测试输入清单 SHA-256 62426cf48a8d6272a7582f7865e94791d5b785f8baf5d1d0b8160c3a28cdfc82。`fixtures823a.log` SHA-256 5b46e0016fd19ab725342c8f662af1665f25c2d662cf4d0cc79f861e66a443e1：媒体 Python 38/38、Studio 253/254，跳过 Linux 专属项 1。合成 Mach-O 不代表四个原生程序的直接依赖、链接对象或分发体积。

## 2026-12-27 · 824 · C8 回调时钟与全屏读回

- [时钟](../../tests/media_render/pcm_timing_test.cpp)：48 → 32 kHz 单声道，首包只有 100，下一次及时提交 200、300；按原清相位规则数值推演为 (100,1) / (200,2)，整块参考为 (100,1) / (250,3)。保留恰好取完时的余数，实际补零、步长整数部分超出数据时清除欠额。改后实跑分包与整包相同。另将 [3 秒积压检查](../../src/media/coreaudio/progress.cpp)从 AUHAL 中分离，空队列不计时，成功补包开始计时，追加积压不重启时限，暂停和重开清状态。仅全屏字幕探针的读回预算改为 128 MiB，6K 及 8K UHD 在字节上可容纳，未据此签收窗口或显存。
- 冻结 8,649 项，SHA-256 99fdc0a132d481b46603155cb4b86e4e47c743aa4d27835ec5bba889d07773b8。与 823 差异 13 项，四轮合计 82 项，10 成员，347 架构、146 独立头、24 / 15 / 3 / 4 个媒体程序，直接结构约束 29 + 30。`fixtures824a.log` SHA-256 4d80dd4c0344c211633d0febab1b7de9c12b968283505eb77fa8a1ade1872f5f，Python 291/292，跳过 Linux 专属项 1。macOS 离线 CI 改为 12 个程序。
- Windows MSVC 19.44 Release `pcm824a` 完整 `tests/media_render` 成员 3/3，11.01 秒，编译数据库 5 项、5 个对象、3 条程序链接边，每项 3 个输入全部匹配。含 32,768 包 / 1,015,533 帧双线程传递。回执 `pcm824a-tests/receipt.json` SHA-256 63748ec13c5616e6eebd9c9dbbebe32b04d8661b9ca16a4256fc312d99c11ef7。
- Windows Release `motion824a` 隔离工程 23 源、22/22，99.67 秒：7 个结构程序、5 个独立头、DIB 与会话各 2、4 个 MJPG、合成像素与全屏时序各 1。输入 SHA-256 8434db31b291abc8ba034c62401929edd604f6c511b00bb484cf9f7f80d67e6d；回执 `motion824a-verified.json` SHA-256 21f31c9fd17479c9ce12ab597c927c7be08d8edecf4ae369432ab095ed0d8610。未实编 Apple SDK，未打开设备和窗口，不是全套架构、独立头或完整播放器验收。

### 820 完整 MJPEG 成员 · 2026-12-27

- `mjpeg820b` 通过进程与资源复核，Windows MSVC 19.44 Release 全成员 4/4，277.29 秒。mcpp 编译数据库 223 条，Ninja 图和历史记录对应 223 个对象、四个程序各 220 个链接输入，核对路径及摘要。无 SKIP，确认 150 帧、288,000 PCM、100 次定位、损坏包、工作线程及重播。回执 `E:/cgpui-01a2a94fed/mjpeg820b-tests/receipt.json` SHA-256 106ef2e993f14aa0e9f38ce0ac0e2d853694d4576b24c2643fbf64e10876cba7。不是 PulseAudio 或窗口播放，不能用输入数推算保留的符号或安装字节。

## 2026-12-27 · 825 · B4 Darwin 显式链接输入

- [四程序 Release 入口](../../docs/media.md#macos-release-显式链接输入)：原生 arm64、固定系统目标、一次 build.sh 与独立编译数据库。按构建返回值定位产物，验证响应文件显式边、编译行与历史记录、实际对象的 arm64 / macOS 类型与摘要、媒体包和源路径双向一致、构建前后两次消费核验期间的程序身份。不回放 Ninja，不把编译数据库全表视为链接输入，不输出原始启动环境。Phase H 默认执行夹具，仅手动触发另建 Release。
- 冻结 8,656 项，SHA-256 63c27dee52465cca57460a3c463842f6c0f5317b9b032f0a961f688a3dd06cb9。对照 824 差异 12 项、五轮共 90 项，10 个成员，348 架构、146 独立头发现与 29 + 30 + 7 个直接结构约束；定向 23 源、24 个程序输入 SHA-256 3886b7b4b91636ab1ed5088073355322be7f5e05bbd2026975b49bc820cd5d7f。`fixtures825a.log` SHA-256 ad0bf10b16385ace9a5cdca46a4fc63174e8f1870b5ac523bfe4fdaf1293ab5f，媒体 51/51、Studio 253/254、Metal 31/31，共 Python 335/336。真实 Darwin 链接图、Apple SDK 和归因尚待原机，不将 825 输入清单计为 C++ 实跑。

### 817 设备探针离线复验 · 2026-12-27

- `devices817d` 通过预检。对照 817 清单 b7c96501f7a81d01902862174ac536f1d5deeb9d3c19ae14d9111fb33ba7ee32；Windows Release 定向工程 3 个支撑源、18/18，56.75 秒，输入摘要 15260ebc1bc793e6843aa4625958bb74744717bcebee64d2cc5049869e8eef84；回执 `devices817d-verified.json` SHA-256 0aa7ddfe8d29dc15a1d6008cc111388ff3832f3d1ab3b484c37300d105f8cb29。含光学会话逻辑、着色器命令与拒绝、15 项结构，不是原生交互程序、实物采样、跨屏或后端像素。17:01 Windows 仍只报告一块活动屏幕。

## 2026-12-27 · 826 · C8-B 授权分段音频

- [media-range](../../docs/media.md#授权分段音频)：可撤销的单对象授权、宿主按区间传输、响应验证、有限长度 PCM16 WAVE 解码。打开只读 44 B，保持一个 64 KiB 窗口，按需跳转，解码每块不超过 40 ms。拒绝非 206、错强 ETag、错首尾/总量、短写或非原始编码。工作线程合并请求取消与授权撤销；对缓存命中也检查撤销。没有新增联网默认行为、没有连接外部服务，不将传输回调测试视为真实 HTTPS、直播或视频流。
- 冻结 8,668 项，SHA-256 5d4e67a5902eeb3d490bede6c28b477e3779123ad72ba54cccb425c83350931a。较 825 差异 17 项，六轮合计核对 102 个文件、12 个成员、349 架构与 147 独立头、24 / 15 / 3 / 3 / 4 个媒体程序发现清单，直接结构约束 29 + 30 + 7 + 10 条。`fixtures826a.log` SHA-256 72d7879c50d1cf2ba84637edb2436fe99e6402648c41bb86a4689e270debcb66，媒体 51/51、Studio 253/254、Metal 31/31，跳过 Linux 专属项 1。
- `range826a` Windows MSVC 19.44 Release 完整成员 3/3，38.07 秒。19 条编译行与 19 个对象、3 条链接边，每项 17 个输入全部核对。回执 `range826a-tests/receipt.json` SHA-256 321edea086897a9eabb2d774f913b15009ec8cd8876ac012ff82827a4c72e3e1。内存传输 44.1 kHz 双声道 264,617 帧逐样本核对与 100 次定位、授权及响应拒绝、真实会话工作线程在读取被阻塞时再次定位、换源、关闭、撤销与析构，故意返回迟到的有效响应，检查旧代际不发布。会话用假输出，不代表音频设备。

- `motion826a` 同版 Windows Release 定向工程 23 源、26/26，120.96 秒。10 个结构程序（含授权分段、Darwin 构建及 Metal 载荷）、6 独立头、DIB 与会话各 2、MJPG 4、合成窗口判据 2。输入 SHA-256 56e8a58a262d942909540924af7476d18f0127e5ddad6563e5fd208cdf8f904e，回执 SHA-256 0eb2e10df1d88bdcc30eb2a21d4bf4a76c299b4fb3e3d90e2c3251735358766c。独立成员实跑与隔离工程不合并计数。

### 817 着色器实编复测 · 2026-12-27

- `packs817a` MSVC 主机，实际调用 Slang 2026.1-52-gc8ddf20bb 和目标工具链，八个程序分别打包双目标、DX12、Vulkan、Metal，核对 32 份回执、组宽、阶段、错目标与 812 版逐字节相同。10 份工具测试 57/57，含两项 `live_effect_tools_fixture_test`，不能替代同版双窗与 50 次保存。回执 `packs817a/receipt.json` SHA-256 aa55b513477e8f91daa4ec6804ec41e679211e1d71384f350856661cd482c145。
- 八包合计原始 / 固定 ZIP，双目标 97,104 / 42,732 B，DX12 74,248 / 34,388 B，Vulkan 22,996 / 9,039 B，Metal 25,380 / 8,050 B。仅 S3–S5 七包试验去重的 ZIP 节省依次为 1,266 / 1,091 / 113 / 313 B；不含应用和运行库。外置 Metal 七包共 17 个阶段、13 种不同内容，8 个合成 Mach-O 的 104 个嵌入负例全部被拒绝。`packs817a/audit.json` SHA-256 ef247dcccfee501cacdd05a5d1f34bff1e3151cbcb22ce2a733794416e537350。不是 Apple 编译、真实设备执行或分发包净减。


## 2026-12-27 · 827 · G1 / S2–S6 Darwin 显式输入与嵌入内容联合检查

- [同一次 Release 的显式对象核对](../../docs/external-images.md#同一次-release-的显式对象核对)：与 C8 共用一次构建与对象清单读取，八个程序的源路径和所属包分开核对。S6 帧内工厂和外部工厂不得串用，普通设备的批次逻辑不能冒充工厂。初次合成测试漏报 renderer-vulkan 和 renderer-windows，新增非 Metal 后端约束后单测 8/8、联合 4/4、媒体 Release 回归 5/5。
- 827 冻结 8,674 项，SHA-256 c854c25871f4aa70e23f68e73cfd6dbddae4b5d6b09d4f4d90547e8749642297。与 826 差异 13 项，七轮共 109 个文件、12 个成员、350 个架构、147 个独立头发现清单；直接结构约束 29 + 30 + 8 + 10 + 7 条。`fixtures827a.log` SHA-256 90a1729f7bf74f9f2edcf0930336bcfab1b6fbe6164043aab6c6b09c76518cd1，媒体 Python 51/51、Studio 253/254、Metal 43/43，总计 347/348，跳过 Linux 专属项 1。定向 23 源 31 程序的输入摘要 024e4e8d8d1b79214816be215b2f4c44d2eceff7f21c48d201bada8580a985ae，准备输入不算实跑。
- `combined827a.json` SHA-256 4ed40a77107c95560db90cb06f99af85469e2752dcc552a8f45162cf029d54ad。使用 817 真实打包的 7 个外置 MSL 包、827 检查器和固定源码，合成 8 个程序、70 个对象、图/历史/编译行；额外将外部图像工厂的编译来源换为帧内工厂，确认拒绝，再还原并重验。不是 Apple 工具链、实际 Mach-O 或原生 Metal 结果。

## 2026-12-27 · 828 · C8-B 授权 HTTP WAV

- 新增 [media-http-wave](../../docs/media.md#授权-http-音频)，在 826 的授权读取器之上实现独立 WinHTTP / libcurl 传输。限制已知长度、强 ETag、HTTPS 或明确回环测试、HTTP/1.1 206、16 KiB 响应头与 64 KiB 读取上限。常规两个测试均不联网，真实回环须显式启动同次构建的程序，核对三次区间 GET、定位、逐样本到 EOS 与六类拒绝。回环结果不能签收外部 HTTPS、证书或实体设备。
- 冻结 8,689 项，SHA-256 033af7a5db8b3c9f24069f4fbff73994f1a73d937c1e8bdbc6095d102768018b。较 827 版差异 20，累计 124 个文件、14 个成员，351 个架构、148 个独立头，HTTP 2、媒体 24 / 15 / 3 / 3 / 4 项登记；结构直接匹配 29 + 30 + 8 + 10 + 7 + 13。离线 fixtures828a.log SHA-256 a840b41ca67e45b68646a760ba64524a03d4280fdd2fb6f97408920cc3bdf204，媒体 54/54、Studio 253/254、Metal 43/43，跳过 Linux 1。motion828 定向 23 源 33 项准备摘要 41c2c08dde85d8f6bd6cfde9c8546fd0a99b1a09c7f33545b15a4aa5841be66b，准备不算执行。
- 另外 ext817a 资源预检 160 次未连续五次满足 freeKiB > 3200000 且无并发工具，未启动原生构建，串行 native817a / neutral817a 未执行。S6 三成员仍需独立复验。

## 2026-12-27 · 829 · C8-B 有限时长分段视频

- [授权分段 AVI](../../docs/media.md#授权分段-avi)：新包 media-byte-range 共享传输协议与授权校验；独立 media-range-avi 适配 DIB/PCM16。打开只读 ≤64 KiB 前缀和分窗的尾部 idx1，不预读 movi；实际交付前核验真实块头，失败或授权撤销不交付部分帧。保留本地 AVI 从 movi 扫描而不信任 idx1 的路径。三个 C++ 测试分别覆盖内存错误与定位、4,097 帧跨表窗口和本地 sync.avi 完整像素及 PCM 对照，登记不是实跑。
- 冻结 8,707 项，SHA-256 89899c9e3e95dc3462c6c2d52cbb3c0ebaaeb067e054f66e32f2cabea25fb061。较 828 差异 37，累计现存 148 个文件，原范围获取实现已迁至 byte_range；17 成员、352 架构和 150 独立头发现清单，结构直接约束 29+30+8+14+7+13+16。fixtures829a.log SHA-256 9a95bfc237dddb9a85610e10e9921c842f239b2a58a77b30436e9d579528215d，媒体 54/54、Studio 253/254、Metal 43/43，跳过 Linux 专属项 1。Windows 构建图预期 AVI 25 源 / 每程序 23 输入、HTTP WAV 22 / 21、分段 WAV 19 / 17；定向 23 源 36 项准备摘要 28054e5412aeb8d190758c5d6a6aaeecf9e55ab941caf6752238f7526fc77921。

## 2026-12-27 · 830 · C8-B WAV / AVI 共享受限 HTTP 传输

- [授权 HTTP 视频](../../docs/media.md#授权-http-视频)：独立 media-http-range 放置 WinHTTP 和 libcurl、授权、端点与响应验证；media-http-wave、media-http-avi 两个薄工厂分别指定 MIME，不根据 URL 扩展名切换。保留原 WAV 授权类型别名。不为播放器和 Studio 新增传输依赖。视频回环覆盖 3 个元数据请求、末帧、错版本与原位重试、首帧和错 MIME，两个 HTTP 程序无参都只验授权拒绝及预取消。
- 冻结 8,722 项，SHA-256 9fa803473444cca5185bf753c0463778a8c859252e27d3e396bac7c6528d1bb5。较 829 差异 38（含 5 个旧 HTTP 传输文件迁移），累计现存 163 文件，20 成员、352 架构、152 独立头，直接结构匹配 29 + 30 + 8 + 14 + 7 + 16 + 16。fixtures830a.log SHA-256 93c2a6eb029979a7253124e568dcf7e102e035e73b95b1c87e1c664845b47698，媒体 59/59、Studio 253/254、Metal 43/43，跳过 Linux 1。定向 23 源 38 项准备摘要 2906f2fd86237d8e4a86a6fbeb066bda2ce1bb8f28bbf88245d102e5386b4d56。
- pyloop830a.json SHA-256 c9e4e906fe8465e4121f8f642e9945e550992e192fc985b08a480544bcfb2af3：使用 Python http.client 连接冻结的两个私有 127.0.0.1 服务，分别按规定顺序完成 9 / 8 个 GET，核对每次状态、响应字节、头与错误分支，包含 WAVE 截断及 AVI 同一窗口先换版本再返回正确内容。160,044 B / 446,252 B 样本 SHA-256 分别 556e444d3abfb0f85d5817acdd2ce0af12c421dcd225ee554bd6203d82403fe5 / 3980f13d8e1ed5441dabc5c5a751cdae0a1b30f3b3cb4322579823723e342fa1。只验证服务器和测试数据，不是项目 C++ 客户端、TLS 或实际解码结果。Windows 本机 WmiMonitorID 仍只有一个 Active。

## 2026-12-27 · 831 · C8-B 四成员与回环复验入口

- [四成员复验](../../docs/media.md#一次验证四个分段读取成员)自动生成本地样本、串行调用 mcpp 原始成员，核对程序与其紧跟的输出标记，拒绝混入、重复、缺失和跳过。显式 --loopback 时只选本次命令库中唯一来源、目标树和对象吻合的测试程序。Phase G / H 仅手动触发才开私有回环。10 个驱动与拒绝夹具通过，另以第 826 版实际 mcpp 日志验证解析，未触发托管作业。
- 冻结 8,725 项，SHA-256 e8a12ec8f2f5fbb29b478fa7009f28b0da4bbf250538241e0fce084610303bdd。较 830 差异 7，累计现存 167 文件，20 成员、352 架构、152 独立头，直接结构匹配 29+30+8+14+7+16+19。定向 23 源 39 项准备摘要 6d82d40e6168c7b554322230ea55096e10437e372348d66baa82c833cffd33a0。fixtures831a.log SHA-256 9f3d74e448aab81bb02b07666fbce95a9fd59e0637eff7d816feaa585b9976ea，媒体 69/69、Studio 253/254，Metal 39/43；四项在读取外置包时抛出 MemoryError，不以重试抹去失败。
- http828a 通过第一次内存与 101 轮内完成的 WMI 检查，二次内存门槛 160 轮未连续 3 次达标，退出 3，未启动编译、未发起 C++ 回环请求。不能将 Python 服务检查改记为 WinHTTP。

## 2026-12-27 · 832 · B3 读取外置程序不按整个上限预分配

- [离线检查的读取上限](../../docs/shader-targets.md#离线检查的读取上限)。原读法一次请求 6,291,541 B 读取 252 B 的计算包；限制单次请求的内存流和短读回归修复前为 4 项失败（含子例）。实际打开小文件分别重复 3 次，tracemalloc 记录 172 B CGEF / 228 B CGGM / 252 B CGCP 的校验峰值由 4,194,770 / 4,194,770 / 6,291,950 B 变为 4,996 / 5,108 / 5,156 B。17 B 短读由三次阶段表缺失变为均完整。改用初始 4 KiB、后续至多 64 KiB 的单次打开分块读取，同时保留 limit + 1、阶段和校验和检查。回执相同机制，64 KiB 总量不变。不能从这段 Python 分配推断 GPU、程序或安装包体积收益，也不保证极端系统资源压力下不会失败。
- 冻结 8,727 项，SHA-256 320cc024ae6ff1f5a6dc958b6f1be8a946d383479afcb3cd50e9ec449ccab248，较 831 差异 9，累计现存 174 文件、20 成员、352 架构 / 152 独立头登记。fixtures832a.log SHA-256 84e1ecb2edf10c2461e216bf0351c0c91d06fceb27f6f916eeb9076f7544a13e：九组 417/418，媒体 69/69、Studio 253/254（Linux 1 跳过）、Metal 48/48（含前述 4 个失败和新增 5 项）、离屏消费者 12、图消费者 4、阶段试验 12、资源清单 9、裁剪 5、实时效果包 5 全过。定向 23 源 41 项准备摘要 e646f02c658bee9d7950eadb0f78fdfe3f7db488010c8a4a6d6f2a9931e74b9b，未当成 C++ 测试。
- trace832a.json SHA-256 8f4c8daa398098b68b706a8b80217a4e04554bed0fc42f74daf5354285d7c7b1。对 817 实编 8 程序 × 4 目标的 32 个包，校验来源和回执，在 831 / 832 两版逐字节、逐阶段和顺序比对，每包预热后取 3 次峰值的中位数。32 个中位数的中位数从 4,194,798 B 降至 44,940 B，各包新峰值最大值均低于原最小值。四组七包去重试验的输出报告与 817 逐字段相同，未重编译着色器。

- avi831a 于 17:48:04 首轮可提交内存 100 次预检耗尽，末次 2,360,108 KiB，退出 1。未进入 WMI、未编译，后续 httpavi831a、http831a、range831a、motion831a 未启动。
- scene832a.json SHA-256 85fcd9d580266f897d542fc58d4620fb8ebb4cd51d5d30909117705c5d0e71d4：在快照与工作区对应文件摘要一致后，以 scene_guard 的四种空白归一化核对 shader_target 39 条与 render_graph 55 条直接路径 check / before，均满足；不含 3 条动态路径、leaf、探针清单分段或实际编译。

## 2026-12-27 · 833 · C8-B 长 PCM 包及 B4 默认与显式传输依赖

- [长包](../../tests/media_range_avi/long_pcm.hpp)用一张 1×1 的 DIB、8 kHz 单声道 160,000 B + 640 B 的两个 PCM 包。首个包跨窗口后，之前每个 40 ms 切片都会回读首部、挤出数据窗口。现在只沿用同包前一成功切片的包头检查，不增加窗口；定位、换包、PCM 失败均重验包头，逐窗 ETag、逐次撤销与音频游标检查不省略。按单窗口顺序推导旧实现 296 次，新断言为 3 次共 160,668 B，均不含头部和索引。251 个切片逐样本、跨窗错版本、重新定位、撤销和坏下一包已纳入原 index 程序。尚非运行结果。
- [分段读取的直接依赖](../../docs/media.md#分段读取的直接依赖)。在检查器接入前 red833a.log 五项出现 83 个漏拒子例；修复后同五项全部通过。Studio 默认 PE 和 Linux 体积试验的对象检查不再仅看包名，直接导入兼顾 PE 版本化 DLL、ELF 的 NEEDED（不误判搜索路径）、Mach-O 库和双层命名空间符号。四成员 --audit-imports 独立于 --loopback，对九份实际程序校验完整性和直接导入，Windows dumpbin、Linux readelf、Apple 二进制解析；只在手动作业同时打开回环与审计，未触发 CI。
- 冻结 8,734 项 SHA-256 e9d9647cfd4caf091399396d53413cc10cdcc80082659b278fd6755e1c14eca2。较 832 差异 21，累计现存 184 文件、20 成员、353 架构与 152 独立头登记。八组直接结构检查 29+30+8+14+7+16+22+13，定向 23 源 42 项输入摘要 e5489db30e5b6fe57066c72d3cbca3c205386865069c327abed5d5e98ea5545d。fixtures833a.log SHA-256 9d42ecd59a571ba9cb06bee8be58faf06cb998237f805d8108d3eb0e4b1794c2，九组 427/428：媒体 79、Studio 253/254（跳过 Linux 1）、Metal 48、离屏 12、图 4、阶段试验 12、资源 9、裁剪 5、实时效果 5。WmiMonitorID Active 仍为 1。
- pe826check833.json SHA-256 c37845d2b2c7a45b4e3f6577b4af3141797bfd0c508970b6f9e76b45ed348b56：回查 826 已验的三个非 HTTP Release 测试，回执 321edea086897a9eabb2d774f913b15009ec8cd8876ac012ff82827a4c72e3e1，冻结 833 的检查器按实际 DB 与对象选出原 EXE，用同一 MSVC 目录的 dumpbin 核对三者均仅直接导入 kernel32.dll。protocol 287,232 B、session 329,216 B、wave 281,600 B。不代签 833 九个程序。
- avi833a 首轮第 59 次达到连续 3 次可提交内存要求。随后 100 次 WMI 预检只有一次超过 3,200,000 KiB 且无工具链冲突（需要连续 5 次），末次 1,925,012 KiB，退出 1。未开始编译，也未启动 httpavi833a、http833a、range833a、motion833a 或客户端回环。

## 2026-12-27 · 834 · C8-B 工作线程挂起、恢复与独立播放器

- [会话实现](../../src/media/session_suspend.cpp)区分正在挂起和工作线程已确认的挂起。取消旧代际读取，在快照锁外释放输出和队列，保留源、位置、控制与播放意图，稳定挂起不轮询。提前恢复也要求重开输出；已接受格式时若解码器因失败已退役，不静默重开同名路径。尚未接受的首次打开允许由工厂重新审核。新增[独立播放器 B 键](../../docs/media.md#显式挂起和恢复)，不改变最小化与 Studio 暂停策略。会话、含延迟回填的分段读取、TestApp 与需显式授权的静音设备路径分别有测试，离线脚本拒绝冒入的设备探针成功记录。WAVE 与 AVI 完成标记更新，旧日志不代签新用例。
- 冻结 8,740 项 SHA-256 6acf46723a555f7e359c7d023a343e2b975f3457b001d89e7269c9855c949555，较 833 差异 26，工作区 26 项再次比对一致。累计现存 200 文件、20 成员、354 架构 / 152 独立头登记、九组直接结构检查 29+30+8+14+7+16+22+13+15。fixtures834a.log SHA-256 58e542746744c1216fa63db3fdc1cc9cfa245ace704f6ea0714f55d8259a7a33：九组 427/428 通过（媒体 79/79、Studio 253/254，跳过 Linux 专属 1、Metal 48/48，另六组 47/47）。24 源 51 项定向准备摘要 afcc077a388d7fbe176e3731e5d1df2d22c936d255638257b47ab9d25bb8f0d0。四成员原始计划每项 24 / 23 / 18 / 29 个链接输入（AVI / HTTP WAVE / WAVE / HTTP AVI）。尚未运行新版 C++、WinHTTP、TestApp 或设备，不把静态检查算作通过。
- lab773775audit834a.json SHA-256 8c48b221b2e5869a99ca7f324fd48d60144e83b8e00ab4989612ae8cade1d6b2。用 834 检查器复核 lab773a / lab775a 的原始回执、各自五个 Release 链接输入和分发 EXE，重新用同目录 dumpbin 核对每个程序 16 个直接导入均与原报告一致，未见额外分段对象或 WinHTTP / libcurl。各自五程序为 component_lab、lab_button、lab_empty、example_workbench、hello_window，不含独立播放器和 Studio。不是同版 B4 十一程序验收。
- 下一步：待宿主连续可提交内存和并发预检恢复，再用隔离目录 batch834.ps1（SHA-256 540cf1dfd10bf71655e3f2532574ea28279c0603af802c278a77e91e5feb1d87）串行复验四成员、各次 PE、两项回环及 51 项。TestApp 的 scene_suspend 需另建原始 media_player 成员；禁止在无音频授权时启动 output_suspend 的设备分支。

## 2026-12-27 · 835 · 无截图热更新回退、Dock 捕获关联与首次打开

- 第三个 [M4 回放用例](../../docs/preview-session.md#无截图的热更新回退)拒绝截图权限。检查双窗重复重载、非法颜色拒绝于 1:116 且原资源版本未变、两窗焦点、5 与 50 两档往返、按键派发和帧序。预期步长 50 的负对照在第 11 次请求核对 25 / 70 后停止。另测超时后新会话通过、DPI 不同记未验证。m4red835a.log 接入前 4 项有 19 个参数错误；m4last835red.log 额外 8 个末行篡改仍触发模拟构建，m4last835mid.log 验证跳过末行检查会漏掉帧号与版本之外的 6 例，也会接受错误列。m4last835green.log 同 5 项全部通过。不是原生三进程实测。
- [Dock v3 过渡](../../docs/dock.md#双屏手动观测)增加 post_decrease。设备计数减少前有唯一合格捕获源才开始，后续必须保持同一对窗口编号，不跨越无效布局、丢失窗口、后续拓扑或输入接管。新增 8 项构造测试。dock-replay835.json SHA-256 49b98048a318a23f47c8c201d553860cb97d2f73228795f37ed80d9c7ac338bb，复算 v2 十份、v3 四份共 19 个实时样本，14 份默认摘要不变；v2 拒绝新增选项，v3 仅为历史启动预检。复核 46,656 种缩放序列和 144 种捕获组合。18:20 本机 Active WmiMonitorID 为 1，未验物理断屏。
- 冻结 8,747 项 SHA-256 061b59e858563e88553c6745576d50edf4d2aeb8a623cc2423d236f6084ae37d，较 834 版变动 25 项。累计 219 文件、20 成员、354 架构与 152 独立头登记。fixtures835a.log SHA-256 eb8bce2b31c7fc24f257b78be69abeff5be2d18cb2099430ca3c028ddad1f112：11 组 632/634 通过，预览 159/160（跳过需显式授权的 clang-repl）、Dock 46/46、媒体 79/79、Studio 253/254（跳过 Linux 专属）、Metal 48/48、其他六组 47/47。audit835.json SHA-256 cc38561f5d58166bce33d5644cffa49eacc0683e069d25dabb2ded91e5407156，另核对 14+23+36 条直接结构约束，对比 834 和 835 审核 26 份既有 Win32 像素报告结果一致（仅 6 份符合重试条件，非重新执行）。
- 原生回归用例在首次打开输出工厂中设屏障，解码器能从头读取但拒绝 seek(0)。suspend835reda 首轮 85 次空闲额度预检未达标，b 驱动缺工作路径在读取前终止。suspend835redc 通过多级预检后用第 834 版媒体 14 源与新回归实测，Windows Release 第 94 行 f.wait(resumed ? Phase::playing : Phase::paused) 失败，0/1。原日志 SHA-256 57b07b61f42d9df94bf89651d908b0244e3936ea76e39289538a46e6b99aeb3e，测试源 73e9994bcc948eeae6cb904e2eb846b65086b089e78fb75e0faaa3326a507c25。工作线程遗漏中间挂起时，已写入内部来源但尚未向会话发布格式的解码器会被当作已接收，进入重定位。现以任务与同锁读取的 opening 状态决定重新打开，稳定挂起与快速反转使用相同契约。已接受格式的恢复、换输出和普通定位不经此分支。

- motion835a 多级资源预检通过后，Windows MSVC 19.44 Release 定向构建，24 个支撑源、54/54 通过，132.83 秒。输入摘要 9111e6470ab2442886814406e587829bb7bb058f46a03ca3cf8392035a86dd01，motion835a-verified.json SHA-256 25b376347334ac3bb6a162c31821855aa9bdcf0a134a3687b67fd61b3e2f9b3f。核对第 834 版失败用例与本次测试源 SHA-256 相同。含会话各路径、AVI 和 MJPG 本地样本、媒体头与结构、preview_replay / preview_protocol / dock_manual 结构。无真实设备，未执行 TestApp 或系统休眠。
- avi835a 第一轮内存预检 80 次中有 5 次超过 3,200,000 KiB，但没有连续 3 次，18:38:58 末次 990,112 KiB，退出 1；未编译，后续 httpavi835a / http835a / range835a 及回环未启动。18:39 D 盘约余 21 MiB，验证目录和临时文件仍在 E 盘；本机仍为一块活动屏幕。
- 下一步：E:/cgpui-01a2a94fed/batch835.ps1（SHA-256 6a468053dbdfa4833515a240074ab4d66639e8f0217b61deaf04350703bff679）使用新标签 b、轮询 100、范围 0 3，顺序核对四成员。成功后 pe835all.py（cc1a9bfee2dcb7c9d7fecc40895950e1ab4413631563f0323093b5899c7843ed）用四个实际标签后缀汇总。另备长包测量 abpcm835b.ps1（256398d12f70c58a98ae8e130796f75c6dbe5a57af65a088be895f5bc954be12），在 832 / 833 同一测试源 adee13f7f95f5638856305ec7654ccfa65abd7a5a71841bd36e8d1345ccbd5eb 上比对完成 251 片后的实读窗口与字节；预备脚本 a 发现 834 的测试输出文字已改，b 按精确字符串差异核对。尚未编译，不作测量结果。

## 2026-12-27 · 836 · AVI 原始成员、热更新快照和逐次发布

- 第 835 版 avi835b 在四层资源预检后通过，Windows MSVC 19.44 Release，原 tests/media_range_avi 3/3（36.53 秒）。26 条编译记录、26 个对象、3 条精确链接边。回执 SHA-256 e446875e4d74ebd5e55d3cebb8d9fc842f44f0477c4cb0004b50a45184ab3581。三程序分别 330,752 / 328,192 / 338,432 B，直接依赖都是 KERNEL32，avi835b-pe.json SHA-256 dfb3056a94b3f92dff392fe42635c1be3e2f8e0040cc443b4f8b05f98faf3129。4097 帧尾表跨窗口、251 个 40 ms PCM 切片和 3 窗口、定位失败/撤销、150 对音画与 EOS 通过。内存回调和本地文件，不是 HTTP、扬声器或 832 / 833 旧新对照。
- 新增 [H2 输入回归](../../tests/ci/effect_sources_fixture_test.py)。effectred836a.log SHA-256 1e8b16f7e87766b822a6038b9899849be3788556227af19c41156ab5f4765142，最小 5 B 输入的短读限 3 B，只交付 gre，4 B 预算未拒绝；1 B 读取请求达到 524,289 B，JSON 保存无变化源仍重复扫描。旧版 6 项出现 5 个失败（含参数子例），第 836 版加路径解析、32 文件 / 16 层和非法读取共 9/9。每轮仍重查路径、完整读取并验证余量，成功后才换整图缓存；同大小同时间戳改动、删除恢复、过期编译均实测。
- [计时组逐次核对](../../docs/live-effects.md#同版双窗对照)：确认后停表，下一次改写前读取实际 CGL1、配置、包、阶段、回执和源码，比对 r3 红色 / r5 修复基准，写入每次 package_sha256 并在矩阵再核。新增旧程序配新回执、间距错误、缺摘要、伪造版本与基准冲突等反例；工具夹具增加 r6、r7，模拟确认不能代替实际帧。
- 第 836 版 8,749 项 SHA-256 3d4b1a2b5281eeeb150a7e0dea3842b3c804642e82c5d48d3f7bfe0c7f80a7f3，较 835 版变动 15 项。累计 234 文件、20 成员、354 架构与 152 独立头登记一致。另核对 46 + 26 项直接结构约束。fixtures836a.log SHA-256 8b69fbfb64ca3b3687930dcf13712d449ca22ca34b580c1cac63108223f398c7，16 组 698/704，跳过预览 clang-repl 1、Linux 专属 1、需工具链 4。非完整原生验收。
- 分配实测：profile836.py 初稿使用 835 缺少的 theme() 辅助，未取样。profile836b.py SHA-256 b1fede7a1c8b87b9cc8b6f49aaf9a410843b7077e7f5a0705c6902a460f0626e 改为校验实际 JSON。相同输入、相同 Python、同驱动各预热 3 次，已就绪且未改动的 EffectWatch.poll() 各独立启停 tracemalloc 17 次；另核对每文件一次读取的内容和正则解析次数。Progress 两文件单次新增分配峰值中位数 540,275 → 18,422 B，另加 30 个小 include 的 32 文件版本 556,121 → 30,737 B。两种均未复用元数据，正则解析 2 / 32 → 0 / 0。profile835b.json / profile836b.json SHA-256 分别为 40127b44ea2c86da967c912b873ad0a8e15ce3e19db313c683b4de148aa7db64 / 51095da1179e32f79c847c5f6e7d57ac7a1ff39ad1d1c4ecae6fdd8be04d3898。不含首次解析持有的缓存，不衡量工作集、编译、GPU、发行体积或保存耗时。


## 2026-12-27 · 837 · H2 失败批次的实际编辑

- [两条拒绝路径](../../docs/live-effects.md#同版双窗对照)原本不能证明真的尝试把间距改为 8；错目标 r4 只要求颜色依赖与绿色不同，第三种源码也能通过，且收到确认后换掉候选不会被复核。r4red837a.log SHA-256 3653646eae874e6ffb85adb0bab2afcbf8185ea3f417469d5466ede7d1c93930，48 项中复现 8 个漏检子例。修复后 r4green837a 46/48，另 2 需要真实工具链。增加 r4 同时变更入口的反例时，b 版构造入口没有 include，先被依赖集合检查拒绝；c 保持 include，命中入口摘要检查。
- 现在 r3 / r4 / r5 对比监督器实际等待发布的快照、当前输入、固定的 20 / 8 / 20 和对应源码。语法错误只允许改变 include；预建反例还核对 r3 依赖、错误目标与编译器，确认时和切换回原目标前再读实际发布。加测确认前后篡改、成功阶段输入漂移、两类失败下的入口变化。仅计时样本停表后做逐次审计。
- 第 837 版 8,749 项 SHA-256 53983b9efb7bfe470d51f5f57bc7d3a150992ee926757814fcfc8ef0622ad786，较 836 版变动 11 项。累计 237 文件、20 成员、354 架构与 152 独立头登记一致。fixtures837a.log SHA-256 fc621ae66d7eab1e34322d020da1f9da93d8a9386d57ebfbb90f61adba8cd40b，16 组 700/706 通过，跳过需额外授权的 clang-repl、Linux 专属与四项真实工具。direct837a.log SHA-256 36a8be44fcff999fc04d01001ecd6d71e421d4329e4e76e20eac556ca6b0dc9d：46 + 26 组结构约束直接复核。按种子 837 编辑同一目录 360 次，835 独立输入与 837 一次性和复用快照的 163 次内容和顺序、197 次拒绝类型与文本一致；另查 0 至 524288 的 14 组边界和非空超限一字节。未以离线模拟签收实际窗口和 GPU。
- 836 版 E 盘 feed.py 首次准备将 7 个 reload 源的合计错计为 14，断言前未构建；feedb.py 已改为 13 个支撑源。最新输入 feed837/inputs.json SHA-256 f5d64a076d1254960d643326b7b9f703947fea3d36d44ef8e3e717e98c14aef3，10 例含 EffectFeed、配置、布局、控件、文件、时序、探针参数与诊断、两项结构。r837/feedb.ps1 SHA-256 23bb95e76c5c0a6fcaa5eae4f48c8834be9e40cc1b40f10ceac848e431b09146。r837/packs.ps1 SHA-256 89b650d323371d0ff6e057a8afe7bf248508c60add0fcfc4728a322943b7843c 及 r837/audit.py 843d7b67420d6ace7373a9a760bde380296f9745a861d4e4771652cb3f4deb6e 为真实工具链准备；preparation 不当作执行结果。
- httpavi835b 通过前两轮内存和第一轮 WMI 后，末轮 100 次预检仅 10 次无冲突、未连续达标，18:52:49 退出 1，后续未启动。已通过的 avi835b 不重建，以后从下标 1 继续。


- httpavi835c 高层预检 100 次只有 10 次无冲突，19:00:35 末次仍有并发任务，未启动编译；19:00:19 WmiMonitorID Active 一块。未触碰其他任务。
- packs837a 放行后，实际 Slang 2026.1-52-gc8ddf20bb、DXC、spirv-val，8 程序 × 4 目标共 32 份，逐字节及回执与 817 版一致。十组 57/57，含 fixtures837a 跳过的 4 个真实工具用例，部分测试重叠不叠加。receipt.json SHA-256 42055ebf442416c275bc956064c22fe4845f785a6079f4a6b179177c45b019e3；audit.json SHA-256 2cb740fd617375d58afbcb870d78a0a7c47caa5286bcfd5cd6f88eb809dce09a。双目标、DX12、Vulkan、Metal 八包原始/ZIP 分别为 97,104/42,732、74,248/34,388、22,996/9,039、25,380/8,050 B。七包阶段复用试验报告与 817 一致。8 个合成 Mach-O 的 104 项嵌入反例均被拒绝，不是 Apple 编译、链接或实际分发体积。
- live_effect_tools_fixture_test.log SHA-256 7bf3247280dfb91eadd28ed3fa8a0874102b719f66d92fa3818e821b5b6bedfc，2/2 共 16.765 秒。实际生产者对四种包逐次核对配置复用、r3 红、r4 语法错误、保留旧包与回执、r5 修复和独立重编的 r6/r7；三个单目标另核错目标 r4 正常发布和 r5 恢复。四次故意的语法错误（DXIL 两次、SPIR-V 和 MSL 各一次）都报告 color.slang:1:36 并异常退出 3221225477，不能按预览恢复签收 Slang 稳定性。仅推进防抖时钟，不是原生双窗、设备预建拒绝或 50 次计时。


## 2026-12-27 · 838 · 原始 Windows 分段四成员、传输与证据修正

- 第 835 版隔离副本，MSVC 19.44.35230、单作业 Release，四个独立成员原始编译。接 avi835b，httpavi835d 1/1（11.56 s）、http835d 2/2（11.69 s）、range835d 3/3（8.48 s）。逐图所需对象 26 / 29 / 24 / 20 个，编译数据库行数 26 / 32 / 37 / 40。保留旧行不代表本次链接，分别核对 3 / 1 / 2 / 3 个程序的实际链接边、源、对象、参数与摘要。后 3 份原始成员回执 SHA-256 75c7b25e5c4bf627f226e494e370f03f5282a3f48a90e73c7e6fcfc14f3fc8dc、0d7b75bf46e087a471956042cbd0cb24b7ff6e98e33eed107d94518179493253、0387b63ff99fb2e97b17e97008f97024e2dbd460a972dcc82cdc3b76b1a388bd。
- 第一次归档 httpavi835d 时，E 盘辅助检查器预期 WinHTTP 标志出现一次，实际 Ninja 同时声明全局默认和每个链接边独立覆盖。固定原始图 e25e3070dd496a868560ffdd550d3cfaebc549404812b24ba277bebe8d3e325f，改用新的 r835/per_member_flags.py 逐级检查 ldflags 和 c_ldflags，要求每处只有 winhttp.lib，核对 C++ 规则，拒绝 16 项缺失、重复与替换。原图与日志不改写。批处理选择 single_flags 后原有分支未自动跑 PE 和回环，两项均在原 exe 上另行显式执行。
- 仓库[分段检查器](../../scripts/ci/media_range_smoke.py)原先只认多程序缓冲输出。真实 httpavi835d 单程序先打印 Running bin/http_avi_loopback_test，再输出完成标记，最后才打印同名成功行，835 版校验器报 Wrong or missing marker after http_avi_loopback_test。原始日志 SHA-256 4d4b1662a134ce3ef1cefd01207a094bf5be3090e6d3fc98dc3d0970992b58b7。marker838red.log 新增夹具复现 1 错误，marker838green.log 8/8；拒绝缺少、误配、重复、跨行、错序、混用及跳过。原多程序严格相邻规则保留。对 835 和 838 验证除 verify_suite 外脚本 AST 相同，传输和媒体源、包、案例与依赖工具无变更。四份原始日志均经 838 版重验，没有重写格式。
- 第 838 版 8,749 项 SHA-256 fd11fbb5d8b988c2f289c580b689bdd349f8ae6726b474981b552c0bf34d703a，变动 4 项。237 文件、20 成员、354 架构及 152 独立头登记一致。fixtures838a.log SHA-256 8e6882258410100c555b5b1592fdf6ab23e2b978c30cf107fe368921ab71105f，16 组 701/707，媒体 80/80，跳过项与 837 相同。不拿 837 工具实跑覆盖本轮跳过。
- Windows 835 实际 WinHTTP：针对同一副本 9 个 exe 分别核对 PE 和哈希；AVI / WAV 在 127.0.0.1 各验 8 / 9 个 GET 和进程退出码，httpavi835d-loop.json / http835d-loop.json SHA-256 d4a1bc94062b0228f4fda23a4670ef23d39e69ff73260a83d8fbb4918c6d13e6 / 9f5e2f2f9753293520c3697040ee698b996ae5cc8773bdc1cc11750c3f8c8c3c。pe835all838.json SHA-256 c32b8adcd4cb4d5f73b56e0c1c6c9c719dc4904a71ab414fc911e5e648ee37f7。symbols835d.json SHA-256 0123b23875a9d5fb798dd05704579ce17878dc0effb73e5898b72b4047a092ba，同工具链 dumpbin /imports 逐一复核：6 个非 HTTP 程序只直接依赖 KERNEL32；3 个 HTTP 程序各额外引入 winhttp.dll，全部 10 个 WinHttp 导入名与 win32.cpp 一致。不是系统音频、真实外部 HTTPS 或其他平台结果。


- 长包独立对照 abpcm835a.json SHA-256 32f94990629e92672335aad2315842bfb13431a4ebb3ba3dae571e781dc83415。Windows Release count832a / count833a，各 10 个支撑源、同一计量源 adee13f7f95f5638856305ec7654ccfa65abd7a5a71841bd36e8d1345ccbd5eb、同一编译器 e87e78b3ef6580b75aebda843f8a22e874612d9f766344046551399f898eb226，分别核验 11 条编译、链接输入与历史。媒体源码和公开头差异仅 avi/decode.cpp 与 avi/reader_internal.hpp。两边独立核对同一小图和 251 个 40 ms 单声道 PCM 切片的时间戳、长度、80,320 个采样值与双轨 EOS。旧版实际读 296 个窗口、16,141,608 B，新版 3 个、160,668 B，覆盖恰好一次媒体区间。旧版日志 SHA-256 04b807ab3ed93ff38afdc2d5e74e8e0ae845ee2f68a9bc5b397b23a48b8343a4，新版 90363e5281023dfe5e8b4dc6f25f2066b91a5285a0c09749be95f80ce82baf65。内存来源，计数不含头和尾表，不外推网络或设备。额外的失败重试、定位与撤销测试在 835 完整成员验证。


- 第 838 版 smoke838a：空 target、MSVC 19.44.35230 Release，实际运行 python -B scripts/ci/media_range_smoke.py --profile release --loopback --audit-imports，退出 0。WAV 3/3、AVI 3/3、HTTP WAV 2/2、HTTP AVI 1/1，分别耗时 39.70、24.94、14.86、4.54 s；WinHTTP 两项实际私有回环验证 9 + 8 个 GET，最后一个独立程序直接验证 Running 行、完成标记和同名成功行。smoke838a.log SHA-256 1d97f75e5a24b2614e4fc0aae3151e0e094d241a69affbcb86d605726f23207e，smoke838a.json SHA-256 7e423808b7910ff9649a2524956a67b8f26fb34339155195ee78e2cc6be9c078。
- diff835to838.json SHA-256 2c0fe3d3f9a4b7bb699d9ef39b2a3d0a18a00405351c776f2dc73710cf4418e3，symbols838delta.json SHA-256 b7a2d6eea92ca0661881e4aa452eb20bc49fc662979a5ddb2e24b2cc73a584c5。九个 PE 逐个对照实际直接导入、大小与 .text 原始字节相同，完整文件 SHA-256 均不同。逐偏移核对差异只落在 PE 头和 .rdata 内与链接时间戳相等的两处，以及六个非 HTTP 测试 .data 中的 MSVC ?A0x........@ 匿名命名空间编码（各 2 个，range_session_test 4 个）。未改写二进制，不认定可复现构建、发行体积、外部 HTTPS。
- feed838a：13 个支撑源、Windows Release 隔离定向 12/12，51.80 s。effect_feed、live_config、live_layout、live_controls、live_file、reload_buffer、shader_arguments、shader_rejection 和 live_effect、live_effect_matrix、media_range_avi、media_range_imports 四个结构守卫。feed838/inputs.json SHA-256 99731c728c91ffb3e7b206764a7a21a453750d04c22eead20db7cc1154c144ea，feed838a-verified.json SHA-256 2a1e6caf5d94b7247cb7acf1dda9ecbea9329a9790a63bc10c462b73f50ce6d6。最后再次逐项核对工作区和隔离副本 8,749 项与 838 清单一致。不是完整架构、TestApp、原生窗口或设备验收。

## 2026-12-27 · 839–840 · 可选分段压缩 AVI、HTTP 与直接依赖隔离

- scene838a（命令会话 90862）另用经核实的第 838 版 8,749 项副本、空 target 和双轮预检。19:21 启动原成员脚本 scripts/dev/test.ps1 --profile release -p tests/media_player scene_suspend_test；MCPP_JOBS=1，未启用 CGPUI_TEST_AUDIO。初始编译数据库 1,371 行含工具与多个目标；19:37 仍在构建，不能按原成员或行为测试通过。19:19 活动 WmiMonitorID 仍为 1。D 盘空间不足 100 MiB，临时文件和对象继续放 E 盘。
- 在原有索引读取器和 JPEG 单帧校验器之间新增私有组合接口；media-range-mjpeg、media-http-mjpeg 各自只暴露一个叶头，原分段 DIB、WAV、HTTP 传输与默认消费不反向链接压缩分段入口。本地 Motion JPEG 仍兼容 DIB。增加分段大图 COM 跨窗、失败同位重读、取消、缓存与传输中撤销、坏帧、相互拒绝、150 对顺播及 100 次非整帧定位 C++ 代码。HTTP 用现有 AVI 授权与 MIME，新增过期同位重试、旧令牌撤销、新令牌重开、错 MIME 的程序和服务。--mjpeg 和 --loopback 各自独立开关，默认四成员 9 个程序，扩展组 6 成员 12 个，直接依赖规则与默认消费的对象隔离同步。
- mjpgred839a.log SHA-256 d60c42c73f8edb3c0da2568bbd1c1771ec868bf0cf3c6e03d0b3f6f7728985fa：8 个失败子例、5 个错误，含新增对象未被拦截、扩展入口未接入和一个 ELF 正对照选错（本地 mjpeg/mjpeg.o 也属于严格检查归属的可选对象）。换为 range_mjpeg_other/open 同名前缀正对照，未放宽 ELF 归属。mjpggreen839a.log SHA-256 d0e20c88caa17dbef2dbd00e20d6d9bf8b518fba614789ec61a58af90e499b3e，86/86。
- 另用 http.client 按样本实际 idx1 计算偏移，对绑定 127.0.0.1 的新服务执行 11 次 GET、214,962 B 正文，逐次检查 206、区间和长度、正文、强 ETag、MIME；第 5 次错版本，第 11 次返回 image/jpeg。loop839a.json SHA-256 a250cc8a897bf40ba5f4d7bd9b721d7b96fbd2971ed64d6b5aaf3702beef81c4。只验 Python 服务器与样本，不是原生传输、设备、解码或实际授权。
- 第 839 版 8,769 项 SHA-256 cb2358d60f63ce69328e679808f333df8b9da79110c9e8501867209f72994191，较 838 版 41 项变动。所有权预检发现根工作区 101 行超过上限 100；同查 Phase G 已有工作流 159 行超过最严格的 150。第 840 版只变更这两份文件，合并成员列表换行，8 处 platform 和 permissions 采用 YAML 行内映射。核对 TOML 语义无变，解析两份工作流与第 838 版比较仅三个原有手动执行步骤追加 --mjpeg，分别为 150 行和 67 行。没有触发托管 CI 或放宽阈值。
- 第 840 版 8,769 项 SHA-256 42bfd127a7d4989a82d5b2df37a645174b01bdae31c548e279f2c75037b044c5；累计 258 文件、24 成员、355 架构与 154 独立头登记一致。fixtures840a.log SHA-256 dbd23b1ffcb6ee143599b6ec7bcbd3172971cd9d923d9f6f891c13a97f04e9e2，16 组 707/713，媒体 86/86；另六项授权、Linux 及工具测试跳过。motion840/inputs.json SHA-256 ee8e1dbf7d30448ff45678ea641d3636039f1d665ab7392fcd8f15bdf4020e50 为 24 个支撑源 61 项定向准备，未执行。
- 第 839 版扩充 range_session_test，要求撤销后在线、离线端点都不新增输出尝试。红例以 838 原始清单仅换该测试，独立副本 revoke839red 8,749 项 SHA-256 88bf04c8140c109380b4d89559d024fcc663d0b06d6b9f8ffa15c7d07733314d，r839-red/receipt.json SHA-256 9ef71458636d8dd9ba9568da08cdb7d9ca981a8ac7b41dd706b05322c0d45647。独立任务待 scene838a 退出后重做两轮预检，不并行编译。

## 2026-12-27 · 841–842 · 保存位置重开、撤销与旧源竞争、分段 AVI 文件流隔离

- 841 版 8,773 项 SHA-256 3ca25ceb80803fda49b4aa2376090a9f1977140e8d4b7d3dbe8b8f00f8e87247，较 840 版 19 项变更。265 文件、24 成员、355 架构、154 独立头、18 项媒体登记核对。fixtures841a.log SHA-256 cacf1377feffa8f81824b75fcf22bcc134da72fbf2839563db3e16df3d22273b，16 组 707/713，媒体 86/86，另六项为平台、工具或授权跳过。motion841/inputs.json SHA-256 415df19c55ac0aa49d6922f9d8dbdf336df31c57b282880cc657d30758ea396d，25 支撑源、63 项准备，未运行。
- 841 增加独立 session_open.cpp、MediaSession::open_at 及时间目标的异步检查。保留挂起前尚未确认的偏移但不提前发布；授权由宿主负责，不自动播放。新测包括非零首开、越界、禁止定位、端点重试、打开中挂起和换源、同一授权撤销后在 6 秒处重新批准、读取量对照。双声道假端点以帧而非样本计。另设受控解码失败后析构门，分别与定位、重开端点竞争，要求未显式换源时不能按同名路径重新调用工厂；首次接受的工作流还未修复，按预期失败证据单列。
- 842 版 8,775 项 SHA-256 a05635ce590bf6968e7fa8e77899124c4827717af3ebf9fb7e174b2de377dcf5，较 841 版变更 16 项。269 文件及同一登记矩阵。fixtures842a.log SHA-256 a0ddd7eaa460949285f67d33d2c77a55293a815a05af6e5269d90ed43c1139ff，16 组 708/714，媒体 87/87；6 项跳过。motion842/inputs.json SHA-256 a2736e8daab4ceede780c440c2ce11b73fc5a328e8ab55819ce66b80b0b18866，26 支撑源、63 项准备。
- 增加 MJPG 回环后 8 个请求：原解码器 11 次作为前缀不变，另以会话首次、重新批准各 4 次验证非零打开；拒绝两次撤销访问、重复元数据或从头预读。mjsred842a.log SHA-256 8fc0eab8c67521923b5e33e6c825d76d2e62e3960643db6b152ace9dfc95aa27，旧 11 次时 2 失败 1 错误；mjsgreen842a.log SHA-256 ccda05ddcf0e90894762427549a256e0f6d912494f6ee1bd0f7f564de21aa4fe，更新后 5/5。只验服务端响应与判据，未代签 C++ 或设备。
- 本地 AVI 入口、路径检查和文件流移至独立 local_file.cpp，纯分段读不再构造 std::ifstream。独立对照树 avi842 仅在 838 版换 src/media/avi 下四项生产源码，8,750 项 SHA-256 afdd0b7e576baad20b152318a6214d62b55e63e792dbb1ce2af0dd8170269f67，r842/avi842-ab.json SHA-256 48a52bda3653e04dcd39e5a62670ea96d6f01d574bf4b3c544c25450dc6ce011。四成员脚本、九个测试源和其余 838 文件不变。没有从源码拆分推断二进制已缩小。19:50 仍只看到 1 个活动 WmiMonitorID。

- scene838a 最终退出 0。Windows MSVC 19.44.35230 Release，原 tests/media_player 按名运行 scene_suspend_test 1/1，整体 2,142.48 s，测试进程 0.15 s。辅助程序和测试分别出现一次同成员名；首个审计脚本限定一次而拒绝，保留记录。scene_proofb.py 逐一核对两个成员头、唯一测试编译/运行、成功行和总数。初始编译库 1,371 项（无测试入口），最终 1,397 项，真实链接 1,365 个对象逐一核对源、历史、工具链和 /O2 /MT /DNDEBUG，含唯一测试入口、播放器场景和 session_suspend，未带分段或 HTTP 适配器。scene838a.log SHA-256 0ee0165ab4e75380225354ebeece9a9c713265eaa45b55d94e0436656c006218；EXE 1,203,200 B，SHA-256 3f2d8216c61c150ce8844544dfe5d381a93f9d47565b13d74790d94f76ee2185；scene838a-verified.json SHA-256 a192390f964f3a5330ac37ff7990528f9ad11159c0665ec19aa4b247a37a2880。仅第 838 版 TestApp 输入与假输出；不是 841 版新功能、真实系统睡眠、开窗或授权设备。

- red839a：原 tests/media_range 只运行 range_session_test，旧版实际失败且同 EXE 再两次退出 1。在线 90 行多次尝试输出、离线 89 行未得 cancelled 且无输出损失的断言；两个父级 123 行同报。red839a.log SHA-256 40fe217d020847bf77611814cff92daddc9eaf3398416af3d08fa1e8dba729ca，两次单跑日志同为 637ff8cfb0b4f84a6ef3577b084906d173b828ac84fcb9dc5426d8aa5ed3ff47，EXE 852c3b1cc54d36b528f59e0f49ba15e86f864fee770079a5f075e67fcb361c23。外层命令因完整捕获预期失败返回 0，不是测试通过。
- source841a：测试选择计数按 discover 中 11 个 session_ 程序重算后才使用 sourceb.ps1。Windows Release 9 通过 2 失败。新 session_open_at_test 通过，session_output_test 行 90 / 87 先尝试候选端点及把定位拒绝判为设备失败，session_source_test 行 78 / 79 两种竞态都发生再次调用工厂。各自同 EXE 两次独立复跑仍退出 1，断言一致。日志 SHA-256 cb466471a6a592788665de369aff727f534eb6cc9bd0742987c5d9da7d00c643，独立两组分别 2187abf2897fed5d20766b1b07e66c38091c24f0f7a63aa62a6b0be22f6f49e7 / 21fb8d4241e8a5279bb06429a284b70d5fd8934a4677dc56569d69ab5c552674。
- size842a：Windows MSVC 19.44.35230 Release 对照，9/9，实际 WinHTTP 两回环 9+8 次 GET。size842a.log SHA-256 1a1fd7d3af20b4e76500d83d922581ec2c51512680b93251a0ccb6c9a4d54286，size842a.json SHA-256 1770506e32349045dcc5fd662f1d82410851565aa05265674ea2b71fc379559d。相同程序的 range_avi_test、range_avi_index_test、http_avi_loopback_test 依次减 4,608 / 3,584 / 4,096 B，各 .text 减 3,072 B，最终 PE 均不再带 MSVC basic_ifstream<char> RTTI 名；range_avi_sync_test 同时使用本地文件，保留 RTTI，文件减 512 B、.text 减 1,024 B。HTTP AVI 链接输入 5 → 6，原 open.obj 的标记在新 local_file.obj 中，未从命令行删除该对象。五个 WAV 的大小与 .text 摘要均不变；所有直接依赖不变。测试程序而非发行包。

## 2026-12-27 · 843–844 · 先校验源再申请端点，禁止隐式同名重开

- 843 版 8,775 项 SHA-256 28e8469a1f868dff4dc1c22118205a2a273c85ddbff83bbfe488b7945166dc1e，仅变动两个生产文件、结构守卫和说明。Stream::reposition 先退休或重置输出，再在解码器定位成功且未取消后按需重连，不将旧设备丢失归给源。State::run 只有 Phase::opening 时才打开工厂，已接收源缺失时返回不可用，禁止用同名路径替代源。fixtures843a.log SHA-256 787da6c43b782f795f37272068fb67d12be66cbe08d7cdabf6fd9b64373ef8eb，708/714，媒体 87/87。另立独立对照 green839，在旧红例树仅替换 reposition，8,749 项 SHA-256 db265e0520f74b0baefa580613e5870fd15669e2acb133e2396e5213e9ec1204、r842/green839-ab.json SHA-256 b716f8333100d7b5d90f1d9ca8d1d552a923326d88d750852ea0090aab01bc07。
- 843 MJPG 会话用右声道单个采样 −1024 作混合波形下限，按原始样本 idx1 解包反证：从 108 开始的第 25 帧，分桶 42–44 的低/高均为 −2048 / 2048，左声道第 132 帧样本即 −2048。peaks843a.json SHA-256 783ecedc6d37e3d66d893c7be365eb78cdc2f68f97f5a7b151de3cf416947b83。改为查目标桶及之前未读取的零桶，保留 PCM 右声道原值检查，未声称 843 C++ 已实跑。

- green839a：仅替换 Stream::reposition 后 Windows 同一原成员、同一受控 range_session_test 1/1，独立复跑两次均退出 0。ab_proof.py 核对 18 个实际链接对象顺序和编译命令（仅归一化隔离根）、输入清单除 stream.cpp 外全部相同。green839a.log SHA-256 798d82d0e64967d6c6879c88528d2abc19a895e2b125bd50d4bbe1ea41ad999a，两个独立运行日志均 e215a4106e90df8335d37b3a7938552dad05c68611f99c2a991583f38cd3efc4，EXE 90b30947ed5c7cde1a329a2acf9df24901fe2f9c6bad87e240bec2d8a0b5f3dc；green839a-verified.json SHA-256 4cf618594b892118fac4733c4d26e50e49f505dd85399d1c492702daa9c26b6d。证实撤销、在线与离线均无第二次输出尝试；不代表系统端点。
- 844 版 8,775 项 SHA-256 f9aad09dbaa49722d84131983df8f6abc996122582c396199fb8a43c40a6758c。与 843 仅差 MJPG 联测混合波形判据、Python 样本证据和 B4 实测说明。269 文件、24 成员、355 架构与 154 独立头登记核对；16 组 708/714，媒体 87/87，fixtures844a.log SHA-256 8ea3b2efc794a89b38917b3e596de2affad30f44c17b8ba0634a4dac7c0a4a2f。motion844/inputs.json SHA-256 d871dca2b264986007ffacf1ccdcb9db6509fd44c8858ae67cb14639fdd65c35。motion844a 第二轮预检在其他工程编译期间拒绝，未生成 target，另用 motion844b 完整重试。

- motion844b：Windows Release 隔离定向 63/63，192.10 s，日志 SHA-256 662dbf7e17b6ff79eac79af74b1a4c698f395b90b7df4ce1c289125867790244，motion844b-verified.json SHA-256 200a91052985c71d53338411b20147db6786b7db0121813b9c6328810b0cb7b2。含 session_source、session_output、session_open_at 在内的 11 个会话程序，本地 DIB、MJPG 及结构与头等。测试和支撑源均从 844 固定副本编译，非 tests/media 原成员全套。smoke844a 前四成员原程序分别 3/3、3/3、2/2、1/1，回环 WAV 9、DIB 8。range_session_test 包括非零起点的同样本直接打开对照：先开后定位 44+131072=131116 B，直接打开 44+65536=65580 B，均为 16 s 8 kHz 单声道内存回调；音量、设备、外网费用不在此测量内。两种端点状态下旧令牌恢复和重开都失败，同版本新授权重读头和目标窗口并暂停。
- 在 E 盘单立 B4 构建输入对照，保持工作区和主验证副本不变。两个本地计量入口只取 838 及 avi842 的 AVI/decoder.cpp 和相同测试，local844a/inputs.json 与 local844b/inputs.json SHA-256 d3cafe7528e5ce47e77c1b1dc62890dd818b048c29d0e328a81ee260020234ed / 124249901086a02135b9924fee82a661e7b8b0a5abac4ff80b2a28ad13e4ae8e，测量源 6c48d073606a06974ba598fbfdcfa1e5836014670bfe13c5cd1283678a1dccc0，原样本 15652e0c21b9aef010d20cd7d92f3e1b869a6d58bd1d55745a85b66ad4239779。另立 leaf844：8,776 项 SHA-256 023815965c272d614aba2662a2cd5730fd32abe15392b391697002ebec311614，r844/leaf844-ab.json SHA-256 803b4f2e20e94dd61af244c1d845e82e3cf2f70813812a9b7071adcbc8f44f30。只在实验副本更改四份成员清单：STB 静图实现、格式检测作为共同叶包，渲染器排除这两个编译源并依赖叶包，media-mjpeg 的 renderer 依赖换为同一叶包；所有 C++、脚本、测试源不变。尚未接入产品。

## 2026-12-27 · 844 · Windows 六成员完成、本地开销和静图依赖实测

- smoke844a：空 target，MSVC 19.44.35230 Release，原脚本 --loopback --audit-imports --mjpeg 退出 0，3+3+2+1+2+1=12/12。WinHTTP 在 127.0.0.1 完成 WAV 9、DIB 8、MJPG 19 次 GET；最后 8 次为保存位置、挂起撤销、重批与双声道假输出。150 对样本、100 次定位和跨窗错误均通过。8 个程序仅 kernel32.dll；4 个另有 winhttp.dll，各 10 个符号。日志 SHA-256 12a08934439425b46303b1c9f2b9a5ff986d4265b7a0916b6ffadcf15b09e0ea。外层 proof.py 由 JS 替换破坏正则语法导致包装器退出 1；独立 proofb.py（b1944f0ac0eb8dc0dea408402070c7d15793f8bc1e7775c0eca47183b25762a4）重验未改的日志、源码、12 个真实 PE 和历史，smoke844a.json SHA-256 e142e5b23f7817ae5a8f4650488f4adebbad9495d9698762f4d120353f5199a7。归档 HTTP MJPG 图与最终图行差只在 mcpp-requested-goals 的 phony 目标，实际链接行相同。
- 844 清单与工作区再次比对 8,775 项一致。repeat844a.json SHA-256 21d14e0740fddfbc7c9580beee914edfa4fc36f7a57848f18fa8bbe0a5ea5b51：核对 841、844 的 11 项 session 测试源及公用夹具完全一致，motion844b 中 session_source、session_output、session_open_at 独立运行各 5 次均成功。
- local844aa / local844ba 各 1/1。最初分析器错误地按裸样本字节统计，MSVC 14.44 x64 Release 的 xmemory 对两块大于 4096 的 vector 分别加 8+32−1 B。保留初次断言，另用 local_runb.py（6de08aefce2696de77a97bf147eb8187d47c8a40efbbb2c243a66dee7c1e1397）对原 EXE、日志和独立交错进程核对。local844pairsb.json SHA-256 89f5b247d4f61ed9008405c9dad4e318e18d07a04f5191e80940903cb31790b0。所有摘要 4896945168620683414。打开 33 次 16,832 B → 34 次 16,848 B；150 对顺播与 100 次非整帧定位解码均 300/200 次，35,723,700/23,772,600 B。本线程普通 new 请求，非驻留或泄漏。ABBA+BAAB 每侧 40 次，中位/P95/最大 µs：原版 994.5/1567/1583、17679.5/23878/24687、11943/16253/16453；隔离版 1493/1586/1605、20940/24208/24686、14183.5/16347/16738。进程内即有快慢交替，不据此判定间接调用的成本。
- leaf844a C1083：STB 头文件存在，但实际扫描 rsp 只含 include，叶包仅 private_include_dirs 不足；失败日志 SHA-256 52ac7c82118ad88c9d540dfbc6655e858b3b9aa70a0a7dba7245b8d3d03803ab。另立 leafx844，按原 renderer 的 include_dirs 补 third_party/stb。8,776 项清单 SHA-256 8438c35d4ae007061ddd012044b220b212e4aa284241f8991fd91628d98d6d33，leafx844-ab.json 7767f547b022781b5dc583bd61e533e1c324f3e5505bbc855ae6b853487656d5。leafx844a 原两成员 2/2 + 1/1 和 WinHTTP 私有 19 次 GET，日志 315ed57f6138a9b7be0448ad05889a1c8f7587aaa805695209053e31a4121a98，回执 a0d5a4186fe16ce92218f004357c79ebf319ab3777f7726d298f41f7acebb85c。实链对象 228 → 32、228 → 32、233 → 37；PE 分别 −40,448、−41,472、−42,496 B，.text −19,968、−19,968、−20,480 B，直接 DLL 不变。未改工作区包图；有 renderer 的消费程序、各端 SDK、静态库顺序和正式体积另验。


## 2026-12-27 · 845–848 · AVI 单次持有、STB 私有消息裁剪与联合消费

- 845 版 8,775 项 SHA-256 59917e06a5170103dadc5ab62e59f15cd0b214329875c904cc81e870538155dc，改三个 AVI 私有实现/声明、两处结构检查、avi_format_test 及文档。LocalReader 内嵌 std::filebuf，File 仅借用，解码器不可移动，短读、定位异常先失效游标；保留间接调用，不把截断文件测试写成打开后截断。增加间隔 131,073 字节奇数 JUNK 的双向跳转。fixtures845a.log 7a435898d94d56d9c21c0468d137e8086e04f83f5e726a6ed89731df0431aebd，16 组 708/714，媒体 87/87。motion845a 63/63，201.53 s，日志 b143109cdb36a0d07f1d67a50bf3007a35e885ae721b4771d93d252180d631af，核验 25eebd3dc4b4e27d73a07cdc65bc4e37bd52ae85f9e2ab54b8359db7ee223ef9。
- local845ca 同一测量源和样本 1/1，inputs.json a5a2af742dd7e72a19ab3478e513e76862ce5802fcea56f87cd6e2732bacae85，日志 2cdc11650cb3c95ac0d7fb86c68c224dd45f56a913c73afff3104010c18ed2b6。首次三组计量一个进程预检未通过，另以 local845tripletb 重新预检后运行 ABC/CBA/BCA/ACB/CAB/BAC，三组各 60 轮关闭计数，另计每进程预热后首轮分配。local845tripletb.json SHA-256 2a14d7e5d6d494525354620d0be2e4e02e3b7c2917a71170512be8385a78a740。打开 33/34/32 次，16,832/16,848/16,712 B；后两阶段及采样摘要与 844 两组对照相同。分别为打开 / 顺播 / 定位中位、P95、最大 µs：A 960/1538/1586、17149.5/24212/26250、11433.5/16331/17206；B 965/1679/1846、17454/24162/25928、11568.5/16051/17724；C 934/1147/1481、16564.5/19321/21982、11218/14020/15759。不同轮宿主波动大，不断言稳态加速。
- 846 版 8,775 项清单 0d19ebd260b6061b4c5e164bee1afca132948419326e51a856def474bf9d44e3，仅私有解码器宏、PNG 错误阶段及结构守卫。fixtures846a.log 70ca37758cfc3899de1c26e85590cde32d72bf8a5cbf2c4eb787aed6bc93725c，708/714，媒体 87/87。原有实现及关闭字符串各 9/9，通过同一新增坏尾块用例、GIF/PNG/JPEG、MJPG 三项、组合程序和 3 个结构检查。codec846aa.log c71cfab8b1bf232df1de5c60ba79ade808f8afcc3e4bbb76ef7e74de53ecab43，codec846ba.log afd54b2c70ad856dfc29d20b0c83113e5be12e859639aebac3e9ad53b2bb1859，compare846a.json b9c175e3d5171fbd5ed6e59fd56c819d5afc9695011ed63b58d3e9bfb8a5b0b8。6 个行为程序同序各 18 个链接输入，DLL 不变；六条诊断标记均由有变无。GIF 减 7,680 B，其他五程序各减 7,168 B；不是包含第三方 SVG 的全图。
- 847 版 8,778 项 f4896579aeb577a89a5b932248c8192540aa05624f09cf57763e75da1bcd0b0c。新 tests/media_images 独立消费成员，抽取测试图片，增加同一 JPEG 直接与容器 RGBA 对照、坏 PNG 后恢复、GIF 和跨帧回访。fixtures847a.log ba595235ba52739c1ba45dbcf73fc40cabfb4df3162936bb2a93871ec778be27，708/714。848 版 8,778 项 6cc377f89b959d79a916ca8142c628d0be57529f435d15bcdb3e71f14a68a893，相比 847 只有 Phase G 手动工作流、对应夹具和两份文档变化。276 文件、25 成员、355 架构与 154 头登记；fixtures848a.log 0b97e9f9bd9254692cd368cf9767a122302fba300096915956ad1c79638aaff4，709/715，媒体 88/88。Phase H 原有 macos-debug.sh 调用 mcpp test，未实跑 GitHub 或原机。
- 847 Windows Release 主工程从空 target 运行 smoke847a，12/12，实际 WinHTTP 9+8+19 次私有 GET。日志 8f5ebeae0077e37c34c472acebc25dd81812dd60468548ac964117bec3dad230，回执 4d5ff3ea1960b494759a8d21c6c5b7c7db27204cdbb3f1cdba3142364d5d24f6。6 组编译命令仅归一化 844/847 的目录后逐字节相同。delta847a.json f78641827b00cb2efd122b52efe7f623fcd6682e52cc16f6c3a814fa5dd048c6，WAV 文件和代码段摘要不变；DIB 两个不变，range_avi_test 减 1,024，http_avi_loopback_test 减 512 B；MJPG 的内存、文件、HTTP 依次减 7,168、7,168、7,680 B，直接 DLL 全部不变。三程序各仍有“ PNG chunk not known”片段。markers847a.json a003fe20d161d30e8fc91e9c98705a419e234ef6f3f495665533634b16b1eeea：逐个扫描实际链接输入，该片段只在 third_party/plutovg/source/plutovg-surface.obj 对应对象 686173b6a6683d3b84f0f82a3e580bc3515a35855bdef5e59586d954ea6ff0d5。不改第三方。images847a 同配置原成员 1/1，另独立 3 次，唯一联合程序 223 个链接对象，439,296 B，kernel32.dll，EXE 7caca913616d870c94e4481a6c945fa81fc5c5ea2b2a830c9071e0cdc377fbc4，images847a.json 49336923ab60365b58e5d9cd25ee2a28ee08d18d3515b4b3969ac57ee1cf3792。


## 2026-12-27 · 848–849 · 联合消费不扩大工作流和分段导入清单

- motion848a，Windows Release 65/69，日志 d7f77fc39d3ef151f37c471fe6fe107c9714ca51697fcf137b82d028a7340643。联合程序及图片检测均过，但 Phase G YAML 增至 159 行，release_packaging、reproducible_dependency_setup、linux_debug_packaging、windows_debug_packaging 四项结构分别退出 7、9、6、6，阈值 150/155/150/150。未出具通过回执。依赖该成功回执的原叶包排队脚本不执行；叶包另以独立 847 版原消费者已通过为前置，保留同样的两阶段资源预检。
- 849 版 8,778 项 3764ae2a2f23eac5edfb47a611dcd5d3670f1c0a81ab3c78f4b577f0fa7eb2cf。在既有 Phase G 手动命令增加 --images，恢复到 150 行；原有 4 项限制未变。CHECKS 允许额外本地成员，CASES 和 LOOPBACK 不扩容，单独执行、单独确认标记，不纳入分段 PE/ELF/Mach-O 报告。对照开关、无回环、混入/缺失/重复标记、含额外程序的 12 程序计数和测试登记。fixtures849a.log fb6a21a06f759ee0ea3dd5b2ac5c9242e4abd83f950b0fae26acc17bc9af5463，媒体 89/89，16 组 710/716，6 项跳过。replay849a.json 10e1ccbc68ad792cade8498043b4c1c089b5a110250269e4687de0903cb4cb4f：确认 847 → 849 没有生产、包或行为用例变动，新验证器接受 847 七份原日志并拒绝错配 42/42；不当作整条新命令在各端已实跑。
- 847 另设静图叶包试验，8,779 项 SHA-256 ab25986996edd844b3c569358a6449681a989677e393f36d15f67c4c87931b11，leafx847-ab.json 5ad0bf6bd3773cf0a8f5945cc5b79d2aee5f139d1314084bfad85d154a8a8ace。仅改四份 mcpp 清单，未改产品依赖。sdkleaf847a.json 047b79d181b071007ccae34d1763a97c83a584b76636e95a326d92158ce3f4ba：在原、试验两副本调用 sdk-package.py 的 link_order，逐边核对先消费后依赖。Windows / Linux / macOS 各从 12/11/9 增至 13/12/10，剔除 cgpui_image_codec 后次序不变。Phase G 的 windows-package.ps1 与 linux-package.sh 固定表仍未纳入新库，不能据此切换；未触发正式打包或上传。


- leafx847a：三成员 Windows MSVC Release，2/2、1/1、1/1，WinHTTP 私有回环 19 GET。独立的 847 版工作区对照已签收；原来先等 motion848a-verified 的排队包装器到期报 no motion，未执行第二次编译。leafx847a.log 18c6b1014591f0e48a39800037ada541b1374cbddb668713eba4d3e7df967c28，leafx847a.json 0a9f1d2fc2ae20f4af2ebc4ced0f0400f6759e6ea534afe9a34076e6f03c9c9f。与原 847 同三程序，内存 / 文件 / HTTP PE 从 426,496 / 430,592 / 475,136 变成 386,048 / 389,632 / 433,152 B。各少 196 个链接输入，.text 减 19,968 / 19,968 / 20,480 B，DLL 不变，试验版均不再包含“ PNG chunk not known”。images847ab.json 84e78acca2b3a1c557c4778db3102b0db5973978f90066cd6a194c802f20c91e。联合消费同时使用渲染器，原与试验版均 223 个链接输入、439,296 B、仅 kernel32.dll，源文件集合相同，仅 image_decode_stb 和 image_format_detection 两个源的所有者变化；两边独立复跑均 3/3，试验版 EXE 355f3a471945c3e4f018b5c8cd96adfc4ed23c414a9923f81ccf3e242f750b16。大小相等非二进制相同，不扩大为 SDK 或 Studio 收益。


- motion849a：Windows MSVC Release 定向 69/69，198.47 s。真实重新编译的 4 个原版 Phase G 守卫、媒体结构、扩展的图片测试与联合程序均通过，未放宽行数上限。日志 985d85084ca2c84af4bb4c63960102bdb7dc7b4a3c423c4e3328a092480b0c0f，motion849a-verified.json 4187481dab3225df44ea989776166a90f488b3950e83a950cc130c489a1690c1。PyYAML 读取两个工作流步骤确认仅手动，重新核对 849 工作区和 E 盘副本 8,778 项摘要一致；不是完整架构矩阵。当前 WmiMonitorID 仅一个活动输出，不认定双屏或拔屏。


- smoke849a：Windows MSVC 19.44.35230 Release，从空 target 运行 python -B scripts/ci/media_range_smoke.py --profile release --loopback --audit-imports --mjpeg --images，退出 0。分段 3+3+2+1+2+1=12/12、独立联合 1/1，WinHTTP 私有回环 9+8+19=36 GET；未访问外网或实际端点。日志 ef3a89f5baa2f3ab409993aecba24fcec11de0a5aaec3bc114fb598fa88d1f8a，smoke849a.json 77a28a5716056769221a0cd7a30087818e82da55239c886d7cb744bae304a4dd。12 个分段程序的文件大小、分节和直接依赖与 847 相同，8 个非 HTTP 仅 kernel32.dll，4 个 HTTP 另有 winhttp.dll 各 10 个符号；额外联合程序未混入 12 项报告，439,296 B，仅 kernel32.dll，9f360a7d91e6dd827ba86ce736081591be1a42ce66a0d0a870b1a803b971e321。complete849a.json 8a80aa1f98e27ff26ab0631cb9b2d0bcca0586bbcaf06172e93e387279037bc5：7 组编译数据库归一化根目录后与 847 逐字节一致，核对 13 个程序的真实链接行、全部对象所属源与历史，13 个 .text 均同摘要。不是整个文件可复现或 SDK 交付证据。


## 2026-12-27 · 850 · 静图叶包的真实 Windows 归档与独立消费

- 仍未改默认构建。沿用 849 版，另建 leafx849（仅四份清单不同，8,779 项，ef744cf98c848e4b296a1324ab5cd55a9d6193d2417acc56f44d23ff7e3c4710）。各按 sdk-package.py workspace 生成 toolchain-coupled 工作区，用 scripts/dev/build.ps1 单任务、离线构建 renderer，候选另显式选中 image-codec。mdcodecbasea 和 mdcodecleafa 的实际 mcpp 结果摘要为 158d4e255a077fc9316bce23ea874322d458c4d4f298c48267a1de55be0120e0 / 2f300cd4db76657ec77e8f52afc50e76ece889341fa585e22796ed2ab8d280ca。Windows MSVC 19.44.35230 Release，核对每个归档边、编译数据库、/MD、指令和真实公开头。初次外部核对只计公共 127 个源，漏掉 Win32 5 个字形源；按平台清单重新核对，原 132，候选 130 + 2。不是工作台全图。
- trialbaseb 首次 CMake 空程序测试即失败，日志 17c6d1750dd6865aa11689fa455c1430ec3b5aa51939cc9c3dff1371d01ba18e。终端 PATH 有 cl 而缺 rc、mt、LIB、INCLUDE。仅 PATH 存在 cl 的回归先失败；Windows 入口改为要求完整 x64 MSVC 环境，否则调用 Launch-VsDevShell。相同工具集补齐 Windows SDK 10.0.26100.0 后回归通过。trialbasec.json f0770356ce5c33e67a2e899ba3fb2880f7309ea0c726f0b524ffb238eec2777a，trialleafc.json 13b7bcf46105c8fae8efb084e644f7d7c95851b27731ecb25ce91eae7666d138。两侧按现有 SDK 模块复制、生成局部 config、ZIP 往返迁移核对文件清单。使用临时目录的专用消费者，不改变 SDK 样例、基线或媒体依赖。两侧 CTest 各 3/3，独立复跑共 18 次。静图和纯 GIF 程序逐字节相同，混合 GIF 等大但不同摘要，三者各自直接 DLL 一致。静库合计 +15,122 B，解压 +15,357 B，未压缩 ZIP +15,503 B。根路径等变量尚未消除，不归因为拆包的独占增量。
- 第 850 版 8,794 项 2f897c03a5f0e9d71534c6fe559396fd2764349348292ee458139c0c7970667e；与 849 差 42 项，仅 CI、脚本、测试及文档。Phase G 两端固定表按 renderer 声明增补，发布原始库和 SDK 各用独立入口；macOS Phase J 对最终归档运行。confima/sdk.json 58f816e2774703f3d9f44b3359f446d81f126f9c9d2a7441fbef427e569661a1 复核试验调用的函数、实物与 CMake File API、map、链接顺序和六个唯一对外定义。刻意组合旧 renderer 与新静库，实际重复的 stbi_load_gif_from_memory 被拒绝。未声称 PlutoVG 的内部定义消失。
- 850 版 Studio、SVG、Lab、受控预览、B2 校验启用两图：静图两源必须同属正确实例，拒绝半组、跨实例、额外叶包输入和批内混图。leafx850 8,795 项 70587da5da0cf7c7ae6cafbd911c652da491735adb90b53830762f1574ade489；confima/studio.json b0b7b3163edae371b4adf67492bfc444d86785a97d390a1c1d16fd93e403fb4d。两边通过 scripts/dev/build.ps1 --profile release --configure-only 实际生成并保存各 1,625 条编译命令，核对 10 个 Windows 链接边，每项仅两个源改变归属；Studio 均 1,578 个输入。没有执行链接、启动、性能或截图；不把配置图当作产物。
- 850 版 fixtures850a.log e0ec09ab504e501e4d7ec761333cf56b61a81a71b42bc2a44b3866428617ac24，21 组 877/883，6 跳过，SDK 121/121，Phase G 固定表 4/4。motion850a 在工具链冲突门前停止；Python 夹具退出后 motion850b 81/81，179.28 s，日志 c05f9d55b14e24cda9d3e46cecbd5593c3a68d0fae3a7671e1535ccf6230f9eb，回执 150f77eef4e3bc2f926bad6ec3d8a4aa79d7516c1339b3a014e4d229b246e418。外部配置排队器误将 0 failed 视为异常，未启动构建；核对成功回执后重新预检才启动 confima。架构 356、独立头 154 的发现列表逐项与矩阵一致。未绕过干净树要求，正式 SDK、独立 Linux、macOS 和其他物理验收仍待完成。


## 2026-12-27 · 851 · 原始库静态 CRT、Linux 包版本兼容

- 8,796 项 63100a9e555dd160cbaa786b543c6bb0461aee67bcf24a3c94b71611460ebcba，工作区和 E 盘冻结副本逐项再次比对。与 850 差 11 项。SDK 组件、公开头和分发配置不变；移动 Linux 系统库版本采集到 sdk_linux_packages.py，保留 pacman -Q，缺失时按 :amd64 从 dpkg-query 读取安装状态和版本，Fontconfig 显式处理旧包名。不把 stderr 拼入版本。宿主两种工具均无则拒绝，未开始原生 Linux 打包。macOS 共享夹具的临时前缀统一使用真实绝对路径，不放宽真实库路径限制。fixtures851a.log 1e7f0ce60850c6d777d9a1383dabe6f8962efe2e6e614439695a100eef723926：21 组 882/888、6 项跳过；SDK 126/126 含 5 项包数据库模拟；Studio 262/263、媒体 89/89。PowerShell 语法、Git Bash -n 两脚本和 52 个变更路径的 git diff --check 通过（Linux 脚本有 CRLF 提示），静态清单审计覆盖 324 个累计文件。当前 WmiMonitorID 活动输出仍为 1。
- 沿用 850 原图与 leafx850 真实配置副本，保存 Studio 编译库与图后分别调用 scripts/dev/build.ps1 --profile release 选择 renderer，候选显式再选 image-codec。Windows MSVC 19.44.35230、/MT，mcpp 结果摘要 0c201c04deb8ad320f110a0c635e83b3aae08a9039377465362cd72feaa230f2、ea2d81924dad8c66f0eb6844e764527c5f445a453890310bff6f6cba756dfd65。核对 132 个源、编译记录、Ninja 归档历史和库的 CRT，迁移后不含 SDK 配置，由 851 版 sdk_image_consumer.consume(..., phase_g=True) 走原始库路径。trialmtabase.json f75b0246492b00e9ebbdc701a699e88656912a3551e654ebb568cbb8b1af556c，trialmtaleaf.json 93da78dd12772d35ae0071376b4fe572abb6e00410ae88f982fcee1e0121e49b。两侧 CTest 各 3/3，六个外部定义符合归属，实际链接顺序与 map 符合，三个程序各仅 kernel32.dll、175,616 / 182,784 / 140,800 B；静图及纯 GIF 两对程序逐字节一致，混合 GIF 文件摘要不同但等大。静库合计 14,503,498 → 14,519,292 B，子集 ZIP 15,309,643 → 15,325,583 B。不含完整 Phase G 包或完整 SDK，不能跨 /MD 和 /MT 推断拆包收益。

- pack851a：851 版重编译 Windows Release 发布、SDK、Studio、SVG、预览结构检查 18/18，32.52 s，日志 90fee0fb6973c18339aa0328c9d2312bb94cbc923dfde7034ccdcf35b97cc20f，pack851a-verified.json ced61f21e6fc73844229d209000e51eb8694f1eac4a235a13794cd95cde97d1b。其余 850 版回归不重复计入 851。下一步核对完整 SDK 与原生消费者、真实 Studio / SVG 可执行文件，仍保留正式发布和设备验证门槛。


## 2026-12-27 · 852–853 · Windows 桌面两图实建、独立顺序对照

- 源码和工具分开冻结。两份程序输入从第 850 版与 leafx850 的清单逐项按 studio_sources.selected 生成，6,789 / 6,790 项，inputs.json 为 d632116eacdf6a2f42ff67254aa582c20b216c44a5cf00ad463e52e6718b1f05 / 93032cdee672aa550034d21b3488ac594f92aa10f9671ac68063d0ca3f72ef98。仅四份构建清单不同。从第 852 版重算的预期 pin 另含五份不同的架构测试，不能套用；重新按原冻结清单复算，两份均完全匹配，未改写原件。w852base 和 w852leaf 各从空 target 串行调用 scripts/dev/build.ps1，MSVC 19.44.35230、mcpp 2026.12.13.2，/MT /O2 /DNDEBUG，单作业本地缓存。两份 release/receipt.json 摘要 51c911b9432065ccceab8f9899f161b383edb111e7a4359b4f871c9c44808c24 / 5ad55873abacab7caf5198e1841abff817d98a40e0177fac793af7d28f967809。
- 第 852 版 8,801 项 394ae30a4d7671208188cd28ff2f3b6a93966d71c4facebcf1a5b7ff7231a90d，新增完整 SDK 同前缀驱动、静库混合 CRT 拒绝、桌面归属与两图比较。Studio 实图日志为 Ninja v6，原先仅接受 v7；两种都查选中动作、单任务顺序、重复与缺失。新构建会记录日志摘要，旧回执不主张链接时长。两探针只差入口，Studio 使用 native 和 stream_probe。regression852a 初跑 3 个诊断断言失败，图已拒绝，但较早的 Studio 诊断遮住了跨程序静图归属错误。第 853 版只改 svg_stage.py 校验顺序，不降低约束；8,801 项 a3c5188df96bfac4bcde33f6748c7745fea593d63f85ddfce9b5d9cca6fd2444。regression853a：Studio 273/274（Linux 符号链接跳过），SDK 定向 38/38。完整 21 组 fixtures853a.log 57c80213cf2a2182c4e0fc24910b465319f54f6e29f26e9d518108ffd9a686de，899/905、6 跳过，含 SDK 132/132；不与定向重复计数。重编 18 项 Windows Release 结构测试 18/18，pack853a-verified.json 086539b3440fcda5b00a07050939c6fef870c4f58698b0a39f1518d897cec051。架构 356 和独立头 154 仅核对发现列表，不作全量实跑。
- 第 853 版比较器检查两图，各 1,618 条编译命令，14 个目标引用 1,611 个不同 COFF 共 19,375 次；每个选中对象和 EXE 都有实际动作。post853comparea.json ae4343fcb670758e3dc3a797de233b40f4c7a6eb876bcf2eaa9f79d08c41c9ef：28 次同序 /MAP 重链，除时间戳外全部逐字节一致；另 14 次只移动候选的两个静图对象。Studio 和 SVG 均未缩小，DataGrid 的 .rdata 减 512 B、Studio 探针的 .reloc 增 512 B；恢复顺序后所有体积差消失，直接 DLL 不变，但 14 对归一化摘要均不同。pe853a.json 8dbe0cf16430a1d18c1807bef6577d3341bf421c21d2edfbf18f34891acaf687 复核原件各节，.text 文件占用均不变但内容不同。未运行 GUI；不作启动时间或物理验收，不改默认清单。


## 2026-12-28 · 854 · Windows 全组件 SDK 与两种 ZIP 消费

- 用第 852 版和只改四份 mcpp 清单的 leafx852（8,802 项，04ea8daef1587e2e844033fdcf4c21f4326787ce5766b762fe906f92c7b371cb），等长根目录 base_852 与 leafx852，未变更默认依赖。md852base / md852leaf 分别由 sdk-package.py workspace 生成，在空 target 调用 scripts/dev/build.ps1 单任务、离线、本地缓存、Release。两边各 1,502 个不同源，核对 /MD /O2 /DNDEBUG、Ninja 对象与归档及两个示例的唯一动作。mcpp 结果 89865e91cb16ca61c28f0fbd830e813011d45f3dd2a86c98fc1da3daa0a8fe0d / 04e9e2726155067f5de94684556ea78cf021cba6771cc5cdc4f6ab735300126f；checked.json 321217fc8021fe0fadfeac7a7b474497f421939fb102a5a6909efec8de9b64f0 / ba90d3fc5af66a5d2fdcf894b41dd476867689de8fb247f55e32f31385a30588。MSVC 19.44.35230、mcpp 2026.12.13.2。清单及源码另验，驱动本身只从暂存前开始核对文件摘要。
- all852base / all852leaf 的 full-install.json 分别为 309e517db758b11c58ba123e5382df5b5a8ab986ac82fb2c58e151b46828bf01、09db7fd3224a43516a52a8283943d12167f38c08874d9e7c6467e8290c062dde。在同一个安装前缀核对 21 个可选组件、33 / 34 个静库、483 个公开头文件、两个示例、许可和 CMake 配置。独立根样例、离屏、图片三组分别链接 14、15、3 个，运行 13、15、3 个 CTest。六个唯一外部定义在所有安装静库中检查；候选除 decode_gif 外全部移入静图包。Viewport 仍仅链接自身，其余 31 项多一个静库，其余次序保持。32 对程序均等大、直接导入相同，22 对摘要相同。不是 GUI、硬件或系统功能验证。
- Python 3.12.11、zlib 1.3.1，调用 sdk_zip_trial.compress，对每种存储包各生成两份 DEFLATE-9，逐项核对原始与解压内容。第一次对候选误从原图脚本目录解析布局，check_order 在 CMake 启动前按 embedded 拒绝实际 split 库，原始日志 post853zipleafa.log 保留。复核两份声明，改为各自从对应源码目录导入同版驱动，两个全新目录重试，原 ZIP 与试验 ZIP 均未覆盖。zip853baseb、zip853leafb 的 checked.json 分别为 bf84f7798a7fa8561fd5d666b2f5d39519a4813e3a0711017d548c06ebcd29e6、ba5a1ca7a5f013c333308f8329bec050c7a4e7b76f2e693334b83bee0576e210，两侧的压缩 ZIP 各自两次逐字节一致。压缩版迁移重新构建与各自存储版比较，32 项体积与直接依赖不变，26 项摘要相同。四个正式对照目录的实际链接日志与 CMake 记录逐项核对，128 个链接、124 项 CTest，排除重复预跑。results853.json 0536b90928e0b2981ccf6f94ff064890fa2eda0862d71e80dedd9d426e32a2e7：原存储 ZIP 192,701,752 → 192,717,259 B，压缩 ZIP 33,832,859 → 33,835,181 B，解压 192,607,026 → 192,622,387 B。压缩比与拆包效果分开；本机桌面和 SDK 暂无切换理由。
- 以上为全组件的本地同版试验，不是干净提交的完整正式发布包；未生成或伪造发布清单，没有跳过正式清洁门槛。独立 Linux、macOS、干净提交的三端正式 SDK、原始发布包、物理设备和多屏仍待验。WmiMonitorID 当前活动输出 1。未启动 WSL、GUI 或音频，未提交或发布。

## 2026-12-28 · 855–858 · Windows 观察结构、图表和编辑器连写

- 855 版 8,801 项 ba7208d93f05d8681214af4b737a24e3a93b7df3463337a4ff3acb42e508c5e2。matrix855a.log 8d0eea5409485b3b52becf398cd7630b3655cca7dcb8bc92a2cb7f285a3d116d。主工程 Windows Release /MT，架构 353/356、独立头 154/154。按最终图与两轮独立计时的 Ninja 历史复核 1,509 个对象、225,248 次引用、510 项实际程序，r855/matrix855a-final-evidence/receipt.json d0852de5cf0103be397810886c67a0b312e8f36824f4894f4075ee77dc3916b0。三个失败均为 Flex、Grid 和检查器对整份头测试清单的 170 行限制。第 857 版起改查各自实际发现的源、独立测试 ≤12 行、直接包含与类型，不再让无关头的新增触发失败。
- 856 版 8,811 项 6a30622dbb917d23afc2f454a624dd4f0584b8ebab93af2c82a4c466fe4b29a0。letter856reda 对第 852 版 SDK 的 5 项回归全部按预期失败；letter856focusa 重编 33 个源，15/15，核验摘要 1e949cf922ce81cdd32a728d51a4a946cfbc518e5433a2465c5ed1e7c9df519d。按 Unicode 17.0 GraphemeBreakProperty.txt d6b51d1d2ae5c33b451b7ed994b48f1f4dc62b2272a5831e7fd418514a6bae89 对照全部 27 个 Prepend 和 3,895 个 Control/CR/LF 码点。共用前置符规则，UI 重启点只检查前一个标量，编辑、渲染和方向分段保留基字及标记。图表首行最多取 512 字节加一个标量前瞻，宽度测量重新整形，编号独立成段。显示裁剪不改原始数据和读屏名称。
- 局部字体为 George A. Kiraz / © 2020 Beth Mardutho: The Syriac Institute 的 Serto Antioch Bible 2.00，[外部文件](https://raw.githubusercontent.com/Mercury13/unicodia/e6eced7f982815ef755a9b0c7d6458fd645ea2bf/Fonts/SertoAntochBible_2020_Release.ttf) SHA-256 a7a63179338326564f96e80970eb58c6b6690118664ab588b29be9362e15405a，字体内嵌 CC BY-NC 4.0，仅在外部临时测试，不安装、不分发。DirectWrite 在同一 script、level=1 与两种语言下仍把三个 U+0860 排成 477 477 477，HarfBuzz 是 940 941 942。用私有字体集重现，按 Unicode 17.0 ArabicShaping.txt 39afa01e680e27d0fd10b67a9b27be13fbaa3d0efecfb5be45991de9a0d267d0 生成必要的位置特性范围，不改字符、字节偏移或调用者显式位置特性。私有集合限当前线程，支持嵌套，进入和退出清空该线程整形缓存，作用域内不读写测量与段落持久缓存。
- 857 版 8,814 项 ffc1dd052e298fd4f4761265308bae5041a0067b6408e790587d8c8fcbc13904。letter857fulla 142/143，唯一失败为 text_bidi_visual_test 仍使用旧范围矩形签名；第 858 版改传同一换行布局。letter857fulla-native.json 5f367177ab3488fcb7c5fa486defa7f13c5fe246b72aee4653533b4adca2ad0e，真实 U+0860 和五种原样本通过，但独立对照两种字重各 570/588，diag857a 定位 18 处段首 ZWJ 都在相邻 LTR item。第 858 版处理该接缝并检查 ZWNJ，不将前置符作为方向基字。
- 858 版 8,814 项 bb3b6f0824e86ddbf1b116ed9c0de1eb4e25be930f82138ce3598050ea89cf47。letter858fulla.log e003972f5e91497bbf9a5ea298effe38c5f6fb8ecab170b189abb1b69056e205，letter858fulla-verified.json b65406f67d42021b661c607b779a4aceb340eb771d5a15575a7730aa8804f136。Windows x64 MSVC 19.44.35230 /MD /O2 /DNDEBUG，独立 mcpp 定向工作区重编 39 源，未变依赖采用经核验的 all852base/stage，非主工程全库。144/144，Markdown 94、图表 15、cost 1、UI 8、渲染 17、结构 9。图表标签 60 组，UI 与渲染 194,481 种边界输入，双栏 40 组格式和剪切往返、80 次有向选区，未调用实际 IME。
- letter858fulla-native.json 78b02ba83c0d2dd0b07ce07c01ef00394743cb1480265ecdb22a7ed89459cf9e，原五样本 15/15；U+0860 实际独立形 477 → 词中形 941，100/150/200% 的 CPU 图集为 19×20、27×30、37×41。无文件、Noto Sans Syriac 缺字、Unifont 同形三项均拒绝。supplement855/hb856.json cf67af33e83c07796c5e802d59e09a728c748a279ca57f5d0352e14f78ed9013 来自同文件 HarfBuzz，619 例（576 个不同输入）；hb858a-400-compare.json 0d47cc1ab8980203c5aadee01e26ec677abe97bfdf9565408a711ca9bdd0dcf2、hb858a-700-compare.json 4e5a9cda3adab6b06635a041a62810191b6011969764997675c347380b8d89e7。按字节位置核对目标字形各 588/588，按整串字形编号出现次数仅 477/619；未比较视觉位置、像素或两字重间距。0712 0712 0860 0712 0712 仍得到 652 654 941 652 654 而非 652 653 941 653 654。短切片替换可能漏掉 0720 0720 的整词连字，未采用。其他差异包括孤立附标的虚线圆和 U+070F 伸展。
- 同一 858 版另从空 target 运行 scripts/dev/test.ps1，Windows Release /MT，架构 356/356、独立头 154/154。matrix858a.log 3b8dc7a0028d752f6586afa90dbcf92846124b48e3c8f1ce426d8de38eeb5b43，2,074.68 秒。r858/matrix858a-final-evidence/receipt.json 5443a33c37d451a5fec44f73b548e7c6cb0271b63e728fa67e71e6e3fe04bd24。按实际登记的测试名核对 510 个程序，无缺项或跳过。最终 test.ninja 的 226,268 次链接引用来自 1,511 个对象，Ninja 先决阶段 1,001 个对象、测试阶段 510 个对象和 510 个 EXE；核验时分开两段时钟。已闭合 Windows 该版架构与独立头缺口，并非后续测试工具版本或运行性能验收。

## 2026-12-28 · 859–861 · 连写像素对照与 B2 外部构建盘

- 859 版 8,819 项 3101d30bc2d92c5f95eb77bff91e497787e8e169458aff4809a905cdd3c775d4，860 版 8,819 项 4a6414469b590540958a56bf4279249beb10068e117d77387f51a47045f05811，均仅冻结输入，未单独编译。renderer_text_pixel_test 增加显式 --syriac-supplement 本地字体模式；三档各验独立形、整词词中形、富文本词中形、段首 ZWJ、阻断连接的 ZWNJ。859 设计的独立字母夹在两个 ZWNJ 之间无法检测“完全忽略断连”，860 改用三个 U+0860 之间插两个 ZWNJ，正例另查两字连续时的初形。两端实际墨量必须各 ≥20，二值掩码相差 ≥5 个像素。CPU 与渲染复用同一对照输入，按实际文件、字形、索引和字节位置确认。构造像素的负例仅检查比较逻辑。
- 861 版 8,821 项 f956e7a9a5950d594aa10cd8e2edd8288c2b0f378bd4a4262a05038393dc54d6；858 至 861 未修改生产源码和公开头。B2 原脚本在仓库盘容量不足时无法迁移同一四组对照；新增 --scratch-build 显式指定已存在的本地固定盘 build 目录，只接受单层新名称，拒绝路径逃逸、重定向与已有目录，默认策略不变。b2external861red.log 复现参数和目标路由缺失，b2external861green.log 首测 111/111，补充拒绝夹具后 b2external861suite.log 7b8cd5dc4a6fcca434cb2e7046945cc161a251a8f6647b4deb7cb84138c0e305，Windows Studio 279/280，唯一跳过是 Linux 专属驱动链接测试。未把 Python 夹具当作实际链接。
- letter861focusa.log 8435ef0fd9ee5e29d78a399ca21065891c5560a321a22c442cac3d3cc31fc284，定向 24/25。唯一失败为新像素结构守卫：简单查找 [test] 命中清单第 2 行的注释，未查到实际第 124 行的登记。862 版仅修改该守卫，按完整节名查找、忽略注释并增加前言和停用条目的反例；8,821 项 7fd2035c6f75e380793f7447d253482abe9d4efa57a5aed159a2c967cfc7c8e5。letter862focusa.log 4ad204e9734c948c46cbe8c4d2e93d5c7a35f797ab7156ab8c1b36ab462f07b5，重编 38 源、25/25，含 Studio B2 和像素结构，核验 bb897e747d7ac584570569871a3f0b70b873afc538616772df48ea7080c48488。letter862focusa-native.json 1fd607bcc6ccd6a55cc4394d71cc29ae46f11b854ec8ba85b301f63b6a823d61，U+0860 三档各上传两次、命中三次，其中 ZWNJ 必须命中更早的独立字形而非最后一项；旧 15 个样本与三项拒绝仍通过。
- pixel862 在该定向 /MD 工作区 19 个已验证对象基础上另编 14 个源，scripts/dev/build.ps1 生成 renderer_text_pixel_test.exe 4e36acaca8010bba00ee2767bf22b4b984ae4e3d962aba803a05b8bdb90eb7b6；只运行参数缺失与错误选项，均在创建窗口前返回 10，pixel862/checked.json f1287f731a9506b5d6e3807c07cdde5289d6c52958d7b9b1f4af408c8fe8aa59。本机两次会话检查均为本地锁屏，2560×1600、144 DPI、单屏。未启动 DX12 / Vulkan 窗口，未计入 GUI 或物理验收。
- b862configa：本机 x64 开发者环境，脚本指定 E 盘新 build/ 目录，实际四组 configure-only，冻结选中输入 6,807 项 1f83816518a01ffafe04a08939af30e63730cd73c64de15d707549ad789e359a。configuration.json bf1183b9fe0d66bc802354dcdaf55193816321b36af1be9b935624690d717c51；再次逐件检查四份回执、编译命令、目标及有序引用，b862configa-profile-check.json 67952b7dcb6f92c070a1c33bdee41d4d7fece9669c61ab666bd4b22302ff6aab。每组 1,617 条 C++、11 条 C，涉及 10 个目标、1,599 个不同对象和 13,819 次有序引用，均 /MT /DNDEBUG，依次 /O2、/O1、/O2 /Gw、/O2 /GL 及 /LTCG。不合并不同构建根，配置不产生 EXE、性能或体积结论。另建 b862fulla，采用相同输入摘要，从空 target 串行按完整入口运行四组及 --link-costs --text-ranges，不请求桌面。

## 2026-12-28 · 862–863 · B2 四组原件与完整诊断

- E:/cgpui-01a2a94fed/build/b862fulla 实建。profiles.json b76f5280333e434e0c4f56327a4058e205b6c234cd4a8d1b8357c021137f7ff4，输入同 b862configa。四组各 1,610 条 C++、11 条 C、14 个程序、1,614 个不同对象、19,406 次有序引用，前三组 COFF，末组全部 LTCG；同序、同工具、同直接导入。四个 verified.json 依次 667fe06368e97752b999381e6accf374f82cf15c3663fd1feca1ac29aca19efd、24224d126d8497b23e1a7a886c0643a3925bb5118838b27ce673cb7aca7db1fe、bbd270aa0be2a872df61eedee07091da9dd536bc652e95619c29c87c62017cac、e0380b5941deda6c942856a7e46e19a87033249adc4e4f730d11fcd8db1a52aa。Studio EXE 为 3,464,192 / 2,964,992 / 3,420,672 / 3,244,544 B，单程序原件 ZIP 为 1,636,076 / 1,421,685 / 1,621,309 / 1,549,530 B。分开记录 14 件与原 Ninja 动作，见 [四组同版实建](../../docs/size-experiments.md#windows-四组同版实建)。
- 原命令在 42 次诊断后退出 2，首项 LTO lab_studio_probe 遇到无标志合成数据行。独立重链 b862mapa/lab_studio_probe.map 579964fc3f067ccbf56128ffcb7a274aa39351da061aaf0f2e9d91a35d4668b6，第 11887 行 _Avx2WmemEnabled。失败夹具先 4/5 再 5/5，仅在 LTCG 接受精确合成归属并保留禁用符号检查，不计入函数。独立探针 12,006 个函数行，其中 108 个合成行。863 版 9c94b004a462faa08b3f82231a7c2d0e66ce3ad7899055d4e1280d510c70ed23，差异 5 项，选中输入未变。b2symbols863a.log f41dcfe1df95bb079687f5928710bc49720968b6b3d37e912e0c72d3740f8334，280/281，唯一跳过 Linux 驱动。独立 mcpp /MD 结构复测 2/2，letter863focusa.log e8caec6e8a877cc6bac88ef68ac02538ff31ba49609b8eae38103ae7eaef8e4b、核验 78f7ac186916ecca09dffbac5e7c743e67049c6207bf673229bee1f3b7317d0a。
- r863/fix.py 重验四组输入、工具、图、对象、实际原件、PE 与 ZIP，在新目录 b863fixa 单作业重做全部 56 次重链。link-costs.json ec5ba60b154a19a8631a3a577b7a96a25300cca447dad7830d902e3ad041a5b6；r863/b863fixa-verified.json 2cc9edc4b58fbe04d8a2871c78c906f252ff4dcea56383d1589803083f7ffc78。核对每件 EXE 除时间戳外逐字节一致、日志和压缩前后 MAP 摘要；56 份代码节的区间、未覆盖及尾部之和均等于原 PE 文件字节，直接对象与按包分账一致。Studio 单次 /MAP 墙钟 914.57 / 785.08 / 908.19 / 19,376.55 ms。LTO 该进程峰值工作集 4,649,349,120 B、提交 2,333,773,824 B，不代表应用内存。没有合并第一次的诊断，未测桌面交互、编译期 PDB 或干净发布。

## 2026-12-28 · 864 · Windows B2 原件分时复验

- 冻结 8,825 项 9c554b5d7627f1b77c98e2b4d3a4a67b5e82eb3a7f84b630defa1180ff2c9d12。新增 studio_msvc_recheck.py；先校验先前保存的完整原报告 SHA-256 和四组实际证据，再复制原件到同级新目录。拒绝配置报告、缺少日志摘要、伪造先前结果、越界和覆盖、对象或文件变化。默认不运行图形程序。新旧入口共用回放发布逻辑，Windows B2 对位图、SVG、示例及 Studio 探针逐个在启动前和退出后检查 exe 与本地接电解锁状态。
- b2recheck864red.log 首测新模块缺失，补实现与负例后 b2recheck864suite.log d5154bef1f81d17456c09517b3f818bcb85fc238687d4288ee40e2b97daa1739，Studio 291/292，唯一跳过为 Linux 驱动。独立 mcpp Release 定向 4/4（Studio、Windows 预设、SVG、Linux 结构），letter864focusa.log 8cdf7070c44c45d813d37b02443e514b420297ea4eff27eac94e1f21c5c47b60，核验 c02ccc475c351532e37cd19d4849cfe4bf3ff14d6c6fb182feb11a781b36ed5f。
- 真实 Windows x64 开发者环境，使用 b862fulla 在构建时保留的 b76f5280…7ff4 原报告摘要运行默认复验。b864reviewa/recheck.json 78bfbf0d545e87030dfe85465648ca9d48728f447ed360b9ec32c7cf3a00c4fc。独立核对 56 件和原程序及报告逐件同摘要，无额外文件；r864/reviewa-checked.json 65aa575e69764d92f8a6280ab532fd3bb1ad9193b76e21c323310cb3b98329f4。本次未请求第二轮重链或桌面；测试夹具中的锁屏和进程变化不算真实设备恢复。

## 2026-12-28 · 864–865 · C3 / C5 Windows B4 桌面与无窗边界

- b864deltaa/comparison.json dada78523a748ab883a966611d998f3f5920f26791dca4316be4e9355ed1fa06。对照第 850 版生产输入的 w852base 与第 862 版 b862fulla/release。排除工作区根路径后原 1,618 条命令逐项相同，新增两个 DirectWrite 源和图表 label.cpp。14 条边各自核对显式库和所有旧对象同序。旧版保留的 post853comparea.json 没有可重读的临时 MAP，故重验实际旧对象和 EXE 后做 14 次单独重链，再读 b863fixa 的 14 份 Release MAP。旧构建回执未在构建时固定 Ninja 日志，不比较耗时。
- [11 个示例](../../docs/studio.md#补充区连写与图表标签的链接成本)直接导入相同、归一化 PE 全不同。空窗 +6,144 B，图表 +13,824 B，Studio +13,312 B。均保留 DWriteFeatures 构造和 dwrite_select_font，仅图表和 Studio 有 paint_label 和 fit_name；另三项探针不计入 11 个示例。合计差额不按符号数摊派。
- b864modelsa/models.json 36eaec68be968d0b1c8ad30b3c626a6fa1437e464d1ca9b6673fa3fe18bd2d46。按原输入分别用 scripts/dev/build.ps1 配置 Charts、Markdown、Raster、UI、Core 五个归档，973 / 976 条配置命令。选中 784 / 785 个既有真实 /MT COFF，逐一核对各自桌面实建对象、摘要、源、编译参数和完整成员集。按两份配置图的顺序重放 mcpp link-output 与 lib.exe 归档，用 /LIST 逐件核对原顺序。两份回执 20b24589a362997ebbd9b3a007741d3c0c6758faf33b897553a5ecc0cb409883、cb29337992f69eef4eb7efea17886aa592972e9af4237af7f462a9b436d91edc。不是重新编译整套库或安装 SDK。
- b864consumea/report.json 011690a3d6977db35cff19188dffd163262dbcca83b03b87a2d3e72630ae2631。两版无窗消费者均经独立 mcpp Release 实建与运行，4/4。回执 356b2d4855232a308918b43f3aba6ecf7af97bce1f49588176aaaa513bc32800、d155229e0df619fe7843efc99279c792cec881b3d660ba76bf2959e550b9dfb1。Markdown 249,856 → 250,368 B、Notebook 307,200 → 307,712 B，各保留 9 / 21 个成员、只直接导入 kernel32.dll，均仅 .text 文件字节 +512、虚拟字节 +528，均有 text_grapheme，没有 DirectWrite 或图表标签绘制。
- 第 865 版 8,825 项 b577c9f7398b5b942afd6cc4782da443fd3d4f9421f3bc16af7abbbe0409ca11。原 Notebook 成员检查未覆盖拆出的 label，Windows 与 GNU 格式的单项负例均先失败。补检查后 SDK content 13/13，允许图表绘制项目使用标签。重新核对四份实际 EXE、MAP、两份 Notebook MAP 外部副本单加标签行均拒绝，11 行桌面表格数字与比较记录一致，b865auditmapsa/checked.json 98c7df100202f8821ff0d27410d9f9671937fc5b53d0725c48318c88080e1c03。Windows 独立 mcpp 定向结构 6/6，letter865focusa.log d4d4cd1b62248433af07b7ddacfebfcaff85f9e35234a778ed84030e05f310e2，核验 966fed47b7314f01e0db42577a0bca18652a2f6b283f7301e38de4fc3710482e。21 组 Python 回归 fixtures865a.log 47329766ef92ef96bd1e12e880d417cd37a588fde49ce0ec7c4b8e1a77c9a99b，917 通过、6 跳过，含 Studio 291/292、SDK 132/132。没有叠加计算定向测试。本机仍接电锁屏、单屏；未启动 GUI，不把软件或离线结果记作独立硬件验收。

## 2026-12-28 · 866–867 · Windows B2 独立编译信息、外置 PDB 和源码行

- 第 866 轮仅冻结 163 个构建工具，r866/tools.json 104db22df577710e2e410a37b4e47e392a92bebcc25ce38947e20251ec79c4b3。b2lines866red.log 初测 9 项不符、2 项出错；补实现后 b2lines866tests.log 136/136。只取 b862fulla 已固定的 6,807 个输入，原 inputs.json 1f83816518a01ffafe04a08939af30e63730cd73c64de15d707549ad789e359a。副本仅追加 ship-lines，输入摘要 54e114e25cd17dbb75dfa3dc8056e90290a68b03e02593db324cef9907a28c44。b866linecfga 的配置 1b035a5d16788f8701416fb8712862ff14f2041e47272d9fdb68ba3f27b90d06：1,628 条命令、10 项、1,599 个对象和 13,819 次引用；不代签实建。
- b866linebuilda/ship-lines/verified.json 8296bdebc67430456e4352e6adb0693bf9c85238ec097af763484051519de9c8。实建 1,610 + 11 条编译、14 项、1,614 个对象和 19,406 次有序引用。MSVC 19.44、mcpp 2026.12.13.2、单作业。仅加 /Z7，已独立与 b862fulla/profiles.json b76f5280333e434e0c4f56327a4058e205b6c234cd4a8d1b8357c021137f7ff4 的原 Release 核对，1,597,685,136 B 选中对象，1,587 件有 CodeView 行号、269,294 个行号子节；14 个链接动作合计 14,079 ms。
- 第 867 版 8,854 项 c5a1c6166a715a6517fc342d14f6d6474ee78167858fdc039aa8f648a186b36c。21 组 fixtures867a.log baed948d59cdbd14583b730d81fe767aee5cbbf390063c77e83e4107ddf6ac64，965 通过、6 跳过，含 Studio 339/340。独立 MSVC 定向 174/174，不重复计入。Windows 与 ELF 复用单成员 ZIP 与核对、解包模块；不据 Windows 夹具宣称 Linux 已原生复验。
- b867pdba/source-lines.json 926a207f9045de3203f221ecc7dad12dc5530238c4a8324efd2a1c0a34625ed0。[实测](../../docs/size-experiments.md#第-866867-轮实测) 28 次重链，14 对独立运行与符号 ZIP。每对按 GUID/age 校验、无 PDB 反例及 18 个公开入口准确行号通过。r867/b867pdba-checked.json 610c0606dfec8e2eaf76ff6d14e81d4a18675281e94bc9a868b7dd8a34d30567。初次额外探查 Studio .rdata 指定范围内首个差异未找到而停止，改用全部节的原始字节比较，r867/sections.json 1633109cf7aa5e9c1ad5c12b44a169b95fc296264f4c69164d065eca733f34a2。只加 /Z7 时 14 个 .text 均相同、.rdata 和 .data 均不同；另生成 PDB 后四项 EXE 各 +512 B，全部 .text 内容均变化。未从符号或同尺寸推断功能或性能。

## 2026-12-28 · 867–869 · Windows B2 受控异常的真实展开

- b867crasha 实编专用探针时 C2446，MSVC excpt.h 把 exception_code 展开为 _exception_code，未启动任何试验程序。改为 probe_exception_code，独立第 868 版 8,854 项 4575e981e07fe914fee1992ff6369d0731b85dca683a00628d315e970987b2ce。b868crasha 实际编译、链接与六种进程结果正确，首轮地址匹配拒绝出报告。原件保留：0x2d28 位于 [0x2ce9,0x2d39)，其 UNW_FLAG_CHAININFO 给出父记录 (0x2c60,0x2c98,0x9d198)，不是独立 MAP 入口。符号器单查确认 paint_panel 的行 27。
- crash868chainred.log 重现该漏帧。按 UNWIND_INFO 的槽数对齐读取 12 字节父记录，拒绝不匹配、反向、歧义和越界，不按相邻符号猜面积。中间一次负例自身错误地用单字节写父地址；改用 32 位后 crash868chainfix.log 19/19。第 869 版 8,855 项 9d3c5bd6e9b2028c704b730008c3c312bbb28d9b30f1cc31708f024b4e25aae4。复读失败原件得到 4 个准确调用点；在全新目录重跑完整链路。
- [b869crasha 的受控异常](../../docs/size-experiments.md#无窗-dock-受控异常) controlled-exception.json 2da380cbdf9ae5d3df5100969d16b8710670719b73ac7499861a4d82300e59f2。独立核对成对 ZIP 与真实 EXE、PDB、异常记录及四个调用点，r867/b869crasha-checked.json 47011b36c670dda897d7657b9b30414d4640a30dafb894662368e483c9306eeb。1,340 个原库对象 + 2 个新探针对象；前五项 0/2/3/3/0，双开关试验 0xe0475055，6 个返回 RVA 的第 0、1、3、4 帧解析到行 17、27、30、57。不附加其他进程、不写转储、不是 Studio 真实事故或干净环境分发。
- Windows 独立 mcpp 定向结构 6/6，letter869focusa.log f08e1f4e7837729091cd1ff6c59cfc1dea0a9197a2e75f2717f2da247dcaeaf4，核验 28d30a85337768ef5cc66fc6645f20ea01af7ab582641ab76d8d8ca489cee450。21 组 Python 回归 fixtures869a.log c0e9a96c9cdd50831fdf692247763f0c8eefd14613ae5100adc36119fa7869ed，966 通过、6 跳过，含 Studio 340/341、SDK 132/132。

## 2026-12-28 · 868–872 · C3 / C5 Windows 叙利亚文混排与真实 ZWJ 的绘制位置

- 第 858 版两个字重的 142 个整串失败位置相同，其中 103 项相邻 Beth 词中形不符。原 GSUB 的 init / medi / fina 只认基形，显式 medi 无法覆盖已替换的 init / fina。旧诊断保持其失败结论。仅在普通双向连写字母两侧均连通且恰一侧为补充区的边界，试验在私有 UTF-16 片段插入连接上下文。保留所有普通基字、附标与显式控制符，不能修改 UTF-8 原文或按字形 ID 过滤。
- E: 的 rsy868/sy868a 私有单 TU 对照：用第 865 版源、第 862 版同源对象和第 852 版未变库。真实本地字体 Serto Antioch Bible 2.00，摘要 a7a63179338326564f96e80970eb58c6b6690118664ab588b29be9362e15405a，未复制或发布此字体。参考为先前同文件 hb856.json cf67af33e83c07796c5e802d59e09a728c748a279ca57f5d0352e14f78ed9013。651 输入 × 两个字重 × 新旧路径，2,604 行，sy868a.log ea59885e41cfc0114ac6523508dc5355db909ed9680b56bd67fa8ff646daa888。report.json 3cf7bbd34d131d4a1edf54646eb985deaa85d24ea2bb39d9e1c018989eadc5b1。候选已各改善 78 项，但额外真实 ZWJ 对照的 24 项中 20 项位置不符，检查未过。
- 样本 619/620：普通字 medial 与末字的进距 14.296875、19.078125 不同。插入真实 ZWJ 的对照中两字同属一列，被从左到右放置，而非按 RTL 的独立塑形簇放置。rsy868/origin_replay.py 1dba233f431915b465f63f2882746dd466f64a22ba2ea86af694d027090dc6a3 复算 2,604 行一致，排除把同簇内附标一起反转。新实现仅对含 ZWJ 的 RTL 多簇列按字节簇倒序、簇内原序，保留编辑列和逻辑索引。临时上下文在置入共享 builder 前全段验证；簇与临时控制符混合、非零进距、缺字、非有限进距、覆盖不完整时使用原段，不保留部分试验字形。
- 第 870 版 8,860 项 8f07a8c4a41d974c27609ceffab4d725bb20fc3faea78f9a9150056e545f2a08 后测试文件仍有修改，未拿它编译。第 871 版 1261e4ca0a849b5340c1521546eaf4d6f00496202ecf1bb4c49fe4303120eb5e，letter871focusa.log 4932fc9e26c7007d1e4763c7ee50e35314e1a5e5aac058ec988705213492556c，32/33；native_text_shaping_structure_test 的局部 joining 与已有变量同名，C2374。仅为新变量重命名。
- 第 872 版 8,860 项 9adcae75edd56849c0baf704bcdbf85b2779598747601aad7c9cb351b1e95212，隔离 mcpp Windows x64 Release /MD。letter872focusa.log 2521f2ff2585fc8dbe3a7e479d0e373b68d841e8ecd5691411927da7b3abecc6，33/33，核验 8f73ee4cc7e564f75d5782467b1c787edf2b1bc8327830829bfbd459b3872c4b。letter872focusa-native.json ee5a1e217cc670cd28a64c69249a6744df2a0b6a1de9b9aa3eeffe8310b46afc：五种文字 15 项、U+0860 CPU 图集三档、拒绝无连写、无覆盖、缺文件及错误选项。新增 --mixed-words 的 12 对 × 2 字重 × 3 档缩放 = 72 项通过。21 组 fixtures872a.log ab1993721eb9d8781c9d558c4553c6216403be506aa1bf64458e147b8fff2629，966 通过、6 跳过。
- sy872a 预检遇其他工具链活动，未构建。新 sy872b 过两道门，重用第 872 版已核对的 19 个支持对象，另编一个无窗对拍程序，1/1。sy872b/report.json 80b39282fd009ee9d147ab504c64a4f17d8366e9c4ef7b62d896801a949e7da5，实测 650 词 × 2 权重，原 619 项口径不变，另含 12 对控制和 7 个边界词，排除只存在于旧试验的强制回退开关。原样本目标各 588/588，整词字形多重集各 555/619（+78，0 退步）。常规字重簇、字形、进距、原点全核对，旧版 327，仅塑形试验 393，本版 408，保留所有原通过项。未过 211 项按首次差异分为簇或 ID 64、总进距 55、控制符独有 x 差 92。不称为全字体、跨平台或 GPU 验收。
- 接续第 872 版 Windows Release 全组 letter872fulla.log 7b42b6f998a270eef3578ef1e640bf3ad5194a5359a6854fd7d862ba3647fab0，Markdown、图表、文本和结构 149/149，核验 ece5491d1b88ecacfe983e62252cc035dd10f8df3cb58fc557cadc3101630cce。

## 2026-12-28 · 873–875 · C2 键盘操作与 C3/C5 Alaph

- 隔离构建仍在 E:/cgpui-01a2a94fed。第 873 版 8,860 项 23f9e8451f126ee74bdb2481baf2372656625dc19bdbc9849249a84e5a33f7aa。初次准备同名 paint.cpp 被拒，表格测试不链接无关 charts 单元。letter873focusa.log 5f2a38eba667adaf6749e2d520535b5f99cd09fbf2ac1fb4d8518a73857387ae，表格与结构 14/14，核验 ac5cc8ffde9e1267538e58eb0250fa6d677c0ef00710a5374e88f71fef7dd379。鼠标和 Ctrl/⌘+Enter 使用同一查询切换逻辑，保留筛选与业务键。
- 原 64 项按字形分为 U+070F 伸展 30、前置孤立附标 18、Alaph 16。alaph873a.log 99442e0fac9fa48713c793a2daf57e6c7e4be20b91bb9f33104138e69a51cbfd：794 词的 6 路诊断，各两个字重。在 0712 0710 0860 中仅加 med2 或同时关 fina 仍为 652/649/477，只加 ZWJ 得 652/648/942，后字误连。ZWJ 后跟 ZWNJ 得 652/648/477。另测 0710 0710 的末字 fin2。alaph873red 以原对象跑特性范围、上下文和本地字体三项均先失败。alaph873green 初次对照的范围测试引用了旧版四项数组头，与五项对象布局不同，结果弃用。alaph873b 统一私有头和三个相关实现，4/4，含透明附标后的前导连接符。
- 第 874 版 8,861 项 7aa7a9608302539d6955ad7c73995614f036bc57bdc41cd197011c70b09d18a5。Windows 隔离 mcpp Release /MD，45 个支持单元及 149 项回归，letter874fulla.log 3b692da0f5621bad4056d0132c12920cb12a91076369ed7e637a89e46c405013 全过，核验 052ab059dc835f4c074146e9ced3903b14f32ac0bbfb5923dbb847d161d51c02。letter874fulla-native.json b0cf9c240776466b248ff1c2b4d86aa9715eec3489a9c7412cae986c1125b57a：原五种文字、CPU 图集和反例，原 72 个混排对照与 90 个 Alaph 位置形检查。fixtures874a.log 72c87fb04d4ca89b0757dcb3bf2905c267d91159b510c88ab4c284621f38a4d7，21 组 Python 966 通过，6 跳过。
- sy874a 取同版 19 个已核对对象再编原对照程序，1/1；2,888 行逐行等于 alaph873b 实测。receipts.json 5270333f64afe7d68febd1db27756167331714a65e5198687b9e1e6f74cabd94，verified-score.json f9de4423dcc19db97118710e756397df4e31a41603cbd12fc8c1b12a7fb0c71e。原两权重 588/588，整词各 555 → 571/619，常规字重严格位置 408 → 424，无新失败。另 794 词每字重 Alaph 匹配字节 916 → 1,143/1,143，整词 558 → 758，剩余 36 词均带前导控制符和附标。两套语料有重叠。只核对同一字体的字形、进距和位置，不代表设备像素或其他平台。
- 第 875 版 8,864 项 1f6586c3861f11c41c868d0f5d4a5dc5981ba6a1bef4f268da0c24a8f772d9a1。新增 S/W/H/M 与 Shift 反向操作，切分 keyboard、semantics，稳定焦点反馈活动格坐标、离屏状态和逻辑尺寸。letter875focusa.log d37bc9bc51249a65ec21973ab775899a587e969fccc53929e53fd91c97b73025 15/15，核验 88e7436f8ee925940180880e2150226b3d69a39b2d0410b4aff4e0abe300ff37。测试使用 TestApp、临时文件和预编辑事件，未动真实剪贴板或物理设备。

## 2026-12-28 · 876 · C1/C2/C4 组合

- 第 876 版 8,864 项 45eea5a1b7ac6f14e6440a80355983a8d1339905dfbe8042888395896546354b。两道预检后，独立 mcpp Release /MD 64 个支持单元、43 项测试。letter876fulla.log a011f9d2c359c977428dfb09e93e72c013a6bd0a69f3cfbc048984dd888bafe2，核验 b262988d31f6c2e494a16fe0fc04bcf227f906695a180a1842b9369d5afe1a04。Dock 12、表格 14、日期 7、账本工作台 4、视口 1、结构 5 均过。含前一轮 15 项，不累加。
- 路由测试从主窗提交两次日期辅助功能调用，子窗第 3 行记录 467 经 S 降序到第 14 行，M 移到第二列、Shift+M 回第一列。主窗 S/M 未误投；Ctrl+Enter 仍由 Dock 放大，Ctrl+M 回停后排序和记录未变。Windows 本地接电锁屏、单屏；未运行可见窗口或物理 T3/T4。不以隔离 Release 代替工作区整建、独立 SDK、B4 体积或真实读屏。
- 另用第 872 版原始 19 个支持对象复跑同一组 1,444 输入 × 两权重，sy874before/receipts.json 69199170838a45eabcd76e07be6dfeac5c6c38be60151357d8751b7fcb407f57。实测 2,888 行分别与 sy872b 和 alaph873a 的原路径完全一致。核对 26 个本轮代码、测试和清单文件仍匹配 876，新增文档内链及锚点 16 项有效。

## 2026-12-28 · 877–879 · C6 / C7 键盘入口与交错复现

- 隔离目录 `E:/cgpui-01a2a94fed`。第 877 版 8,867 项 cba9e5dfbf51eac0e307d5fe6a4a76aa4f07015078a376ea3cfecc01801ea82a。第一次预检遇并行工具链未开始；两道预检通过后，旧版按 T、→ 未选中 A，letter877redb.log 0eb4f783715bf1a4bf45ad6254cd86e08846cbea0c8a00f6ff7addaa5474df6d。mcpp 日志用 FAIL 而不是 FAILED，首版核验器的 failed 数组为空，不拿这个数组替代原始 0/1 的失败记录。
- 第 878 版 8,870 项 727ba752b6ecdc45f8335c0977f9638a321e2e526f8e49f853106f3dd2d0059f。Windows 隔离 mcpp Release /MD，固定 852 安装库、编入变动文字单元及全部 PDF、PDFium、地图基础包和资源源文件。75 个支持单元，PDF 29、地图 8、资源 9、结构 3，49/49。letter878fulla.log a603fb6ef7322d231844b115c5991c20b31b7b43a77fd9c3cdc8a78119f5759c，核验 9f834cafa207dbfa9851344d27ee52b78454624c1cf8925f012831454cb4b5d9。PDFium DLL 42d87f68957d745ce9377dfb1d8d63691e19082a7ec29ff421d22779d3142b29，300 页 atlas.pdf fc2a47656d9e416b186d01ec6e54b0452cd2628c031e1a5aa96ebdcaa8487417。首八页 3,803 B，逐步与独立读取的文字层核对，越界不翻页；未写系统剪贴板。地图同一要素的三个世界副本均有外框，列表只访问一次，变更选择不上传覆盖层。
- 第 879 版 8,871 项 66deaf08562778b0e399a620f51f5f332352635841ccdbe43777778ba82daa63。复用第 878 版同源对象，两个新增断言均停在预期位置：纹理重传间隙全选仍保留旧字；松开反向拖选就按 Shift+→ 时，提取未完成便丢失了原起点。letter879reda.log 7d3d58fc873d661cc19b11a87b37e609bac5220cbac4181b3778dcfb3daf4df8，核验 84f79eb44a132ee5c463b901c9d72f77109e310705ec7b23bb8178b64fb46dc6。此轮仅为失败复现。

## 2026-12-28 · 880–884 · Studio、地图、PDF 与 3D 输入

- 仍在 E:/cgpui-01a2a94fed 下冻结源码、两道预检后单任务 mcpp Release /MD，未在 D 盘生成构建目录。第 880 版 bb1c6c8d001e61c5df48e8a28dfa0f03618814f8a5a48b74cd86d645032de8d7，171 个支持单元，PDF 29、地图 8、资源 9、Studio 14、结构 4，共 64/64。letter880fulla.log 633f8daf79e2c0897ca279de204ca5d8a00800dbb441bbddd59aa04390059bc6，核验 b1f1bc1119781b015352f36e02e11ecae3017c91562dad0e593c4f882ff754d7。两项 879 复现均过，真实 300 页样本首八页 3,803 B；200% TestApp 同窗地图和 PDF、浮出与回停、内存剪贴板通过。不是系统剪贴板或屏幕实测。
- 第 881 版 23deaf52df2e0ee1854435eae96dfdc7e995a5d78db57f4aa0387858857bf668，重编 SceneView 和 glTF 示例等 19 单元，复用同源 169 单元，letter881fulla.log aeaa153d6c174eb40224d78905391dd1695867d12fcba3f66f469475a9c91f48，38/39。Esc 取消本视口旋转之后、按钮抬起之前，原方向键用例失效。
- 第 882 版 2123a7caf90f6aaf67964af4a7044e62f615542c4e569cb52cd787c086a4d51f，仅改测试，letter882reda.log eaaa6295a3cf1556c2b7c81b23e99d1673390ac5b63ba038cc4b963e1b641429，1/6。第 883 版 82f60de4c284cfea6dd5f6d695bd5e3b9082eff01fda51c9845a8026e0bd3eee，letter883reda.log ba516cfd614d8c3bac9d9274585c7fa1d7b5c13e60cb221a586ad500d1652b20，1/7。确认 3D 取消后运行时仍记录本元素的拖动；地图补松键后仍会因重复 Esc 清空，满屏要素的选择描边在裁剪框以外。Studio 放大后 N 丢失；PDF 无选区且纹理待传时吞掉 Ctrl+A。两版都通过了显式失焦和回停后再次选页。
- 第 884 版 c83dea6a5cf3579c62846649175ba6599ac6f5491e7b318fd657624065430ecb，letter884reda.log caab3b7427e6fac5392c26d8504e4c4427a8e856579d4d14dbbc4f2e1313ac3f，6/9。上述 3D、地图、Studio N 和 PDF 全选修复通过，但只将焦点还给面板默认控件会使日期字段和 Markdown 查找框失焦。两项先在旧测试复现，后移入独立用例，保持原文件行数限制。fixtures884a.log 1f584b3db35944c3383333ae84bd9dc235363367210422cd03c9a5cf01722c92，六组 Python 409 通过、1 跳过。
- 882–884 的 PDF 队列用例未清旧选区，放大后页面会跟随旧活动端，不能据此确认点击的是空白。另加清选、同点点击并等待 no_text 的前置检查后，以完全相同的测试对照新旧键盘实现。blank884reda.log 旧版停在第 116 行，核验 5b5141c87e2b7c001e239e292188ded71477eaeb91b8bb3e611b5c84a3ab0c5d。
- 此对照的旧日志 f9c6af147bf5d5b810ae53b16cb3b14abac86c1694d853df8aa235b0c92b17c3；blank884focusa.log 6d04d607b80813f2dd2f4377c1d0759eda57b2fc4e428a3a8ec77fbfa73d14c4，新实现 1/1 通过，核验 f38fdf51f225d6d44fe7a0fe61b60c2fb00054284f67929cfe208e317c436e28。

## 2026-12-28 · 885–887 · C1 / C4 / C5 重建控件树后的焦点

- 第 885 版 6470360f226bb6208a44e09056e9a8770cdc0a55d1d420f36c9e4619031a6a48，letter885reda.log 64bece9adf6b6eea1af937cfc3a52a6a304c6789168bf2aa686c10dfdba17976，核验 4412e356160f3d309dddf8dcd7440e345220edc00231b604c24479f2d827474d。17/18。通过稳定节点的 id_out 找回同窗字段，Studio 放大还原、原日期字段、查找、替换和预览通过；账本结束日期输入 20 后 Ctrl+Enter 被日期提交占用，未放大。
- 第 886 版 8198f90ecbd35a0237860589c2cfe514b88b09c19b4630b723823d06e7e61e15，letter886reda.log 33de4fbb610793b5cb33192297dfd665bcbf6408e229a62b6f2af982b89f98b5，核验 a224d00fb86adee94a46ea14f55965f9c417c6c5b1a38a8efe4cd1f3d7a7de65。1/2。显式取消、异常及歧义处理通过；Studio 日记组 200% 从 2400 × 1380 缩到 2400 × 760，左窗日期低于最小高度，右侧 Markdown 查找失焦。
- 第 887 版 8,876 项 97a90be2f7af41f5659c41cecdedfafb2d98ac3e78da10b03e7d5a9d011e66e7。letter887fulla.log 2dc21bea8044beb756aad5cdbd8a841671554b43939b8c96c34e7ee57085777e，93/94，未生成成功回执。新增 Studio 缩放、PDFium 300 页（前八页 3,803 字节）与浮窗回停通过。账本日期已能放大，但下一次普通输入后不是 202，停在第 24 行。fixtures887a.log 8edef8cb59cd9bb446b99c6116774fa61fa145c7858291ad251aca7709dd515b，六组 Python 409 通过、1 跳过。均为 Windows 隔离定向验证，不计原生键鼠、IME、T3/T4 或正式 SDK。

## 2026-12-28 · 888 起 · 焦点持有者消失、输入法结果与分隔条

- 第 888 版 8,878 项 2f802cbc0aef64c473124a7c71f97e92137702b89588c4ae997f847e628d232f，仅改测试、发现清单与结构守卫。第一次遇到并行编译未开始；letter888redb.log 69563ddec68737d5994e26330708418581a650f9d16d95c9061c9ee9fd876443，1/4，核验 f1287f1d04302c5d61dbdf7a5f6f521448b3d7e98c686c1d15a01f98dfa32730。Studio 日期消失后意外激活笔记预览（该版文字未变，不能称其复现了正文改写）；账本日期放大时预编辑提交后不是 202，单元格切日期后迟到的周边文字删除也改变了新字段。点击日期后直接放大一项已过。
- 第 889 版 8,880 项 ac8f7fc599a4191998c9df5082216bf5c4afd6df6e177d25d9833e05388df5ae，letter889fulla.log 3aa4500b7eb1679c87d02841466cff8dfa5bac7c347efd902954a6c9d46f3a7f，核验 22ff68eb0e2814d60f27948dea05ac5446454710f5c33c85818bc741c2867d51。Windows E 盘隔离 mcpp Release /MD，固定第 852 版基础库、复用 150 个同源对象，重编 55 个支持单元，包括全部 10 个 Dock 源文件。100/100：Studio 16、3D 18、地图 8、PDF 29、资源 9、账本 5、Dock 2、UI 3、结构 8、独立头 2。新树安装后刷新窗口输入快照，日期隐藏时退到标签条，两个宿主共用按窗口处理的预编辑取消；隐藏回归把插入点移入可编辑标题内。真实 PDFium 两个标记均在；输入、剪贴板、DPI 和浮窗均为 TestApp。
- 第 890 版 7990fc42496ebd425497ffbb6907cb23b5c54a75c35a2234e31524c8616bebad 只补两项 Studio 用例，未跑出对照结果。第 891 版 4cfc1a87f0c39d6a2d61d2d443178daf36e84fa07d126831344fea4b8a7a066e，加分隔条焦点查询和两宿主的恢复条件、账本跨最小宽度测试，以及窗口安装后到下一帧之间按实际焦点变化同步编辑器。相对 876，共 84 个变更文件与快照一致；增量 36 个文档链接（7 个锚点）、空白及 TOML 检查通过。不是 C++ 验收。
- 第 890 对照和第 891 定向两次等待均未通过构建前空闲检查，前者遇并行工具链，后者即使无冲突也未连续达到 3,200,000 KiB 剩余提交额度。第 891 版仅生成 E:/cgpui-01a2a94fed/letter891focus/inputs.json 0412edcb652f9af22745ec2951e5cf7369694576fcc3d0ee1c6bd1f89bfb492b，34 个待编单元、159 个复用单元、40 项测试。优先用同版 r891/check-trial.ps1 focus a 180 接续，沿用 878 的 PDFium 与 atlas.pdf 环境变量、两道预检和单任务限制。r890/check-trial.ps1 red a 180 只作旧版对照，需看逐项日志，不凭外层退出码。WMI 本次仍只报一块活动显示器。
- 第 891 版 Python 前两次预检未开始，第三次通过轻量夹具的独立额度检查。fixtures891c.log 7f23247a90d27f06d082b45a1acd37924948729d011ca8e7a5efb8009a9832fb，地图、矢量样本、资源清单、Studio、场景、Markdown 六组 409/410 通过，唯一跳过为 Linux 驱动符号链接（studio_elf_preset_test.test_rejects_redirected_driver）。不代替待跑的 40 项 C++。

## 2026-12-28 · 892 · Dock 同次往返与图表原值查阅

- 第 892 版冻结清单 8,886 项 15d3334ebba7264d1c2f5e3bc5b9997daf785c4e16e885f61787a44bd6b94ded。相对 891 变更 32 项与本地同摘要；增量空白、TOML、8 个文档链接（3 锚点）和 Dock 手动结构守卫 17 个文件的文本约束静态核对通过，不是运行 C++。
- [往返复查](../../scripts/dev/dock_manual_round_trips.py)新增 --round-trips。只有面板 3 从原主窗到同一浮窗并返回才累计比例、预览、撤销与字节变化；不拿关闭当作捕获释放。两个旧版反例均复现 clear_later 错计：同数拓扑改变、清空后又出现预览。现分别中断、记新输入。第 892 版 dock892b.log 69aef29f3744f632ce046848bc95633301b20de0775ecc42638386403d3d2c8e，Dock 55、链接映射 1、图表脚本 25 共 81/81。三种选项组合复算历史十份 v2 和四份 v3 共 19 实时样本，默认摘要 14 份相同；v2 附加选项拒绝，v3 全是预检。dock-replay892b.json 08cc17bc0f23c265e2f5a263f851165191798b3c600646ec5c1273c6a86f97f5。另核 46,656 种六步组合，5,692 种同段双向、23,255 种中断；首条离开时浮窗不活动不算离开。仅单块活动显示器，未做 T4。
- [图表键盘拾取](../../src/charts/keyboard_pick.cpp)先读原始邻点，在分桶首尾或行情条内按下标跳过长缺口。主图 Shift+左右逐点、Shift+上下按 x 切序列，Esc 取消；行情同步明细，Studio 跨面板清键盘提示。SDK 头部只加成员函数，两个无窗口消费者的映射检查排除 keyboard_pick。合成链接测试不代替真实链接。
- 用第 892 版检查器复查第 852 版 Windows 的 all852base 和 all852leaf 各两份历史映射，图表、组合笔记各 52、21 个可见归档成员，members892.json 36fc4610d821603b39474b964b09f7b32893bc67ec347dcdf94d484e4f79e143。仅证明旧映射兼容，不代表新版实链或体积变化。
- E:/cgpui-01a2a94fed/letter892focus/inputs.json df741b9607c582eddc018ba853b63c69b944e9dfdcfc9a9f61e03afc02cadb0e 已备：固定第 852 版基础库，复用 140 个对象，待编 54 个支持单元（含所有图表及其示例支持单元），61 项测试。letter892focusa.samples f7116f2ace14e05d0364c021cba7a264523db25890a48ad6a0280d744eb980a8，36 次预检剩余提交额度 1,078,364–2,477,608 KiB，未达到 3,200,000 KiB，未开编。环境恢复后 r892/check-trial.ps1 focus b 180 需第 878 轮的两个 PDF 环境变量，保持原有两道资源检查、单任务。第 891 版 40 项、890 对照均另计。
- 第二次两道预检通过。letter892focusb.log e1ff82ef49f0b4208cc04e5453e508025962b3aa00936a969c7a5b1411fb4aad，核验 aba3287b50b906e33979e3b8d69b9bff8fab7db6fe14d8b99e8cd0cef9c068d7。第 892 版 Windows mcpp /MD Release 隔离 61/61，实际构建和运行 340.14 秒；图表 16 项、Studio 17 项、账本、分隔条与输入法、地图、3D、Dock、结构及头检查均在内。PDFium 300 页、选择 8 页 3,803 字节。第 891 版目标 40 个文件全包含，其中 39 个同摘要，仅 Studio 结构守卫加查 signal_pick。不是 891 原冻结版重跑，非 890 旧版反证，不代表实体键鼠或读屏。

## 2026-12-28 · 893 · C3/B4 非行情消费者按需链接

- 第 893 版 8,889 项 325ef2880106cc7630c991d24ecce1348c5b8ee1a2a2b6ea28eb95451aa2e426，相对 892 变更 16 个文件同摘要，4 个增量引用及 12 个结构约束静态核对。普通曲线布局、指针和键盘拾取、栅格化不再直接引用行情函数，独立 chart_market.cpp 在 add_market 成功时安装同一只读函数表。无新增公开 API 或每序列分配。测试覆盖同一个 Market 同时作为蜡烛和普通收盘线，以及不同 Market 的拾取与绘制。
- SDK 合成映射先有 12 项反例未拒绝，改后均拒绝；新版检查器对第 852 版两组图表、组合笔记共 4 份实际 MAP 都明确拒绝了 market 或 market_raster。不是新二进制体积数据。第 893 版定向 55 支持单元、140 复用对象、63 项测试准备清单 letter893focus/inputs.json 94e5497c3f0730cabe0b77feb11d53d60c96d03f634b9bc70b34007102af6fd8。
- b893marketa/report.json e7954eee70ae966045ceb2835e92476e7cc2e24c0e1c9f0c98386220e0fc28ce。第 892 / 893 版回执 bd27f36b4bad9eb4bc02090da59c9756a3000172e4b8a25ba0ee68d4691e32c4 / d49c8f4e381e0afc3c096aab8f10a76779176b2c8f1a37fab91319d550726c0f。mcpp 2026.12.13.2、MSVC 19.44.35230、/O2 /MD，分别实建 17 / 18 个图表对象的完整静态库，/LIST 核名。两组相同源码的 SDK 图表、笔记与第 893 版混合四序列对照均实链和运行 6/6。公共头同摘要，其余库沿用第 852 版。链接 MAP、EXE、直接导入、文件及虚拟段与测试输出均单独核。普通图表 390,144 → 385,024 B、笔记 112,640 → 107,520 B，各去掉且只去掉 market 与 market_raster，.text 文件各减 4,096 B，虚拟各减 4,256 B。完整行情测试 745,472 → 745,984 B，仅多 chart_market，.text 文件增 512 B、虚拟增 208 B。三对直接 DLL 名分别不变，图表库 1,939,798 → 1,959,198 B。不是桌面主图、安装包或归档下载差值。
- 第 893 版 Windows 隔离定向 letter893focusa.log a68810e4a687cd719bba52d758c61585f0968d334f09b8c3f02bc52efeacdd72，核验 ebad03cc530b3e2397b7c611f1bcb5a1d94370306cfceefa7d81a4503c3bc45c。63/63，300.50 秒，含新混合行情测试及行情结构检查、原来的 61 项，PDFium 300 页前 8 页 3,803 B 同前。另跑第 893 版 SDK 映射 1 项和图表工具 25 项 Python 回归均过。与第 892 版有重复，不累加成独立覆盖。
- b893relinka/proof.json 46d30c7f5bcaa3282dd3af04e0aa18371f90c424243999e9f36a6b94bc7b14fc。三个程序两份消费者对象 × 两版图表库交叉重链共 12 项，核验原始链接输入、各库摘要、12 份链接映射、导入及各节文件/虚拟大小。六份原配对和四份普通消费者交叉配对与相应图表库所在版本的实建程序逐字节相同；两份混合行情交叉配对大小、节、对象、导入一致但 EXE 字节不同，不推定具体原因。未运行这些诊断重链件。

## 2026-12-28 · 894 · P6 与 CG1 回退复核

- E:/cgpui-01a2a94fed/800 冻结清单 d0869f18618be719772b65316ce043a6ed29a610c6111f143422d307180a7927，8,362 项。mixed800c.log 89050a17cf11844a901ce61d6b50d9892bdf61aa54c16e6fd6d5b846c87742b4，-commands.json a505a1e3752ac77751b1063e1f4970178e812402e85b4fdc96da3e3c40b8a354，-verified.json 98923addcd81e9fab666b18e189646e7d3dcce66574010f009ddffca2303c2d1。Windows 隔离 mcpp Release /MT，复用 1,336 个同源对象，另编 21 个支持单元、10 项无窗、1 个探针。6 项行为及 4 项结构 10/10。
- lab_vulkan_damage.exe 1,248,768 B，2c8d0c9a69819011321c4f3e48d5a5074187534d2a42d5ccf82157f4c2246235。lease800a/leases.json e20c16be0448c5cb05a8012bb2787781fedb5ab924220bb9a9bf848404b2ae4e，Windows 本地接电解锁，单屏；父进程持有租约时 5 种几何与 5 种混排启动均在建窗前退出 6、仅输出忙提示。后续非法参数遇并发工具未取得完整回执；lease800b 第二次主机检查未准入，稍后确认 WTS 已锁屏。未做逐像素、插桩、无转发或性能测试，P6 默认仍关闭。
- P5 第 796 版 8,342 项复核。theme796a 候选输入 e6422525a8789b2ba91faf0bfb4a1d526d1704bbff947399ee2315b814fad424。初次空闲检查通过后，theme796a.samples 0ef81164b5cbf9bf8e91750257e52a5fa603c7eb6dc89cf84ec9e2eef25ad76b 共 70 次剩余提交额度 2,286,992–3,783,800 KiB，未连续三次 >3,200,000 KiB，未开编。
- 第 894 版 8,894 项 7683a3a614f4fd89fdcc4a28bb7ee2ee7a0e960eae67f7487fe3d49440a5ab5b。旧版重试误收 32 个矛盾前缀或末步，r894/history-red.log d30b35ede05c4bd84210cf686e40442f39630525c1edb4fd8e3301942d4c7f98。另复现首次派发误标为序号倒退和独立检查接受超大计数。现在先按请求、回执及断言先后顺序核对失败，再启动全新尝试；手动允许换版，三次对照要求同构建。保留 17 种实际失败回执与第 2–22 步中断、全部确认后退出超时的重试能力。
- r894/preview-full.log 08e9379e5a49490ecee47e9802adeb365ad76f6ca68049cfb3df48b9b78a0752，预览 Python 168 通过、1 跳过（需显式授权的真实 clang-repl），含回退 13 项。r894/audit_replay.json 820b04c99723caba9e2261ff48315318f94708fe5fc67369b887f0d81762d56a，26 份存量像素报告 × 3 个重试入口，仍仅原 6 份按原像素场景获准。独立核对 C++ 与 Python 三份配置正文及诊断列号。不是在原生桌面运行 CG1 三进程。
- letter894focusa.log 2b746e1c0570fe5c9fec38641ab5e61be9dd998c2999adfe6e4a4e36b94ef54c，-verified.json e0f2d511fe80e90d28a021517666112b6c706b482102e4081d0e4e5cbf8ed3a6。Windows mcpp Release /MD 单任务，隔离定向 21/21，含 15 项行为、6 项结构。实际编入 15 个 inspector 与 component_lab 支持单元，devtools 与 UI 等基础库固定用第 852 版；非本版全量构建。不测并发编译下的性能。两种缩放下第 2–21 步均经实际 PreviewHost，首尾设备身份拒绝、额外读回拒绝。仅 TestApp，非实机 T2–T5。

## 2026-12-28 · 895 · 光学凭据与程序准入

- 第 895 版 8,894 项 fdf2872c75ff0b6d75e5d6d2867c4cfc5790e20d2a9f3a154426c5a30d2cfab7。原版 r894/native-red.log e006be5faf3ebdc541c6ed15633d593ad8cc13de36712bcc7939d54c87356f21，千分缩放 99、32,001 和帧计数 2,147,483,648 仍可被旧检查器按成功解析。r895/native-green.log 4dc9a891b95e628342d09c2e1aed8bcb800aabc6febaa88336a1fab72c9d6a2a，19/19 合成测试通过，含两侧端点；不代表已观察物理输入、显示器出光或实际时延。
- letter895focusa 遇工具链冲突未开编。letter895focusb.log ac891b7941c3db18316fa240d15d6514361c8e80f1830dc509ddbe997f165dd2，-verified.json 22bdbb1b239fee6204c27488aa223605f422b7eb33731ee8a6643ea6fc2d9b94，-cli.json c7574fb90d4d5c0d1cb3e7723c421a780cddce7210bbbaeae898208e70bcda5b。隔离 Release /MD，同一第 852 版基础库，8 个支持单元，光学会话、光学结构与桌面租约结构 3/3；实建 lab_progress_optical.exe 1,862,144 B，8d7499a7f082ddc4083f0a92b7f6351c7f9e222df299e8429a003fa28936f3bb。持锁检查合法 lease-check 和 64 位标识均仅忙提示退出 6，缺参、空字符串、含空格、非法符号、65 字符、双参数均仅用法提示退出 2。不运行交互窗口；真实退出、超时、适配器与采集仍须另验。
- P5 第 796 版 Windows 隔离 Release /MT 第二次通过资源门，1,328 个同源支持对象，theme796b.log 0437126eb6ceefcd7ab42742a718e48bcbea914f3536c32396fcb40c72287658，-verified.json 065ee14d25bc8431bc0a5a1ed302695902fd11fee6474ad224d73fc2f9112a01，-lease.json bd4573bff4a0acd044f99425877faffa16b0b1547ec4bf49a8a84ef25b821bc3。场景、轨迹和存储 3/3，1,001 条命令三帧均 18 笔 3,690,441 B，清空后追加为 0。lab_static_theme.exe 2,163,712 B，d4f14166fc5343b6ef690ece4ac75d0709bfb5bcea4dfaf51594fbd149ef6a39。DX12 与 Vulkan、稳定与切换、普通与观察、未预留与预留 16 种组合均在占用时退出 6。不是运行真实后端，不测帧时。

## 2026-12-28 · 896 · 可重复的建窗前检查

- 第 896 版 8,896 项 e412d7c69a75049aa1fe2bda6f8ca2780ad90fb9de418b3d9ccd5fdc7c60a966。把固定模式与错误参数从进程、租约操作中分离。--invalid-args 单独运行，仍先由父进程持有租约，子进程忙提示不代替参数拒绝。r896/results.json 838ea3ed77fa1f7f9977eecb64ef0ca82811c315561031885d01f89000a7ab82，Python 302 通过、1 跳过（未授权真实 clang-repl），包含原租约 11、新参数 4、Progress 33、静态主题 28、局部重绘 39、光学 19、预览 169。重复项不累计为新覆盖。合成超时只验中止后续命令并释放租约，不算实机超时。
- letter896focusa.log.preflight dda7804f5f93b330510490e0986a04b758c640fb9d6e678727611660828d9095。首次通过提交额度采样后，第二道 WMI 与进程联合预检 90 次为 2,076,960–3,509,908 KiB，未连续三次通过，未开始编译。letter896focus/inputs.json e6c7b23281be31a0aa2039554d71e80068fa72597cb7da1c418f6b7034022f03 已备，一项光学会话和五项结构。静态另核 Win32 守卫三个文件的行数、操作顺序与 26 个词项，静态主题两个脚本的行数与词项。不拿静态检查或此前运行代替本版 C++。
- 第二次通过两道预检。letter896focusb.log ce6ea4fa4e546bfeac9a43e954c9e230f22dca92b8bd83af826985d512d73765，-verified.json 3fa513caa391e302ea5789f57d4bc2e3774fd0f70ce9045e4a45227d310969d0。Windows 隔离 mcpp Release /MD 单任务，光学会话与五项结构 6/6，覆盖新脚本分层。不是全工作区回归。
- checks896a/verified.json b317666a46d8c20e093098308d6d62d89bf0fac0a45877c6956c8873d76674bb。最后一轮 Windows 本地已解锁、接电，单屏 2560×1600、144 DPI、240 Hz。先验三个版本的原始回执、程序摘要和入口源码，均与各自实建对应。用第 896 版脚本重跑第 895、796、800 版的占用拒绝 1、16、10 项，结果与各自前次相同。另跑 --invalid-args 各 6、6、4 项，全部仅在解析时退出 2；含此前中断的局部重绘三项及无参数一项。没有开窗，未做真实交互、原生双后端回放、硬件适配器和光学验收。WMI 仍只有一块活动屏。

## 2026-12-28 · 897 · S6 工作区链接与 C3 键盘选区

- 工作区快照与回执根目录 E:/cgpui-01a2a94fed。第 896 版 8,896 项 e412d7c69a75049aa1fe2bda6f8ca2780ad90fb9de418b3d9ccd5fdc7c60a966，原版 verify 通过，首次 compare 仅三份收尾文档不同。external_metal 的 bin 先走 programs 再走 tests，原 ext896a.log a01016137cb97c9d6c4234a5b0f860420c237b61f75c97c9ffe5840db2590b8a 内同名 Workspace 行两次；r812/per_member.py 复验两次均拒绝。未改原记录。r897/per_member.py e53a00a57e605bca1d1c9ff4924ff4323e0ce581c23448e6954353016541dcd7 从清单判断是否应有程序阶段，逐段检查名称、架构、测试编译与通过清单，全局和每边同时核实 ldflags 和 c_ldflags。r897/exercise.py 在新构建覆盖图前对原图和日志接受原件、拒绝 14 项日志与 8 项链接标志变体。
- 单成员 Windows mcpp Release /MT。ext896a-tests/receipt.json 08a554000254972a614e8d22de169e928b3e0f34f7b61c87c7e5e46dbe4cbcfb：4/4，每程序 206 个输入，209 个不同对象。native896a 无交流电未开编。核实缓存可复用后仅做单任务无窗增量，native896b-tests/receipt.json 0183cf63621126f4b36d308abd3040d32ce47d03efaf5840698a9cb532fceeeb：3/3，每程序 205 个输入，207 个不同对象。neutral896b-tests/receipt.json b9736b790277ac0e9ef53ef31bb5365dcad5d790e8e789ad1f612c26b0e5e7b7：20/20，每程序 202 个输入，221 个不同对象。每组归档当次 Ninja 图、历史、编译库、对象和程序摘要，外部和帧内两组各自仅引入对应工厂，中立组不引入任何原生工厂。Windows 不是 Apple SDK、Metal 运行或性能证据。
- 第 897 版 8,898 项 37fd1f35c9a521db745ae769f87f01cd98495f88c62e914f5093f7f67a6ceb24。行情概览保持全轴，使用最近同步的详情范围处理键盘选区。letter897charta.log f101b1af719a0d3452c176ab7b7818fcd37e70e508e6498a7da3603c4360eaf6，-verified.json 335576b60da443ca06cb44d620b0cbf54f32e0b86d4575bace1b892467c1c458。Windows 隔离 Release /MD，22 个图表与场景实现单元配第 852 版基库，4 项行为、3 项结构与 1 项独立头均通过，未重编完整 SDK。Python metal_member、sdk_content_members、offscreen_consumers 共 8 项通过。

## 2026-12-28 · 898 · S6 非空借用别名

- 第 897 版用新测试和第 896 版未改实现跑 letter897reda.log f6b5d15bc4cff7774edef1025419f2d30c0d8f5fbc1c3e3a5fe32c8a43417d30，-verified.json befadac889647c90b4c4a4b231bcdb9d05cb883efd615064ac37a409e392623b。帧内绑定、Metal 规划、外部提供器、绘制分别退出 11、1、1、9。空 shared_ptr 的非空别名不能续命；区别无状态和合法的子对象别名。控制块存在不证明自定义删除器或别名目标一定正确。
- 第 898 版 8,898 项 4668c52f07e35a2aef52699d439d5c16f3ada22084fd6ba98550cd5cb3f60a2b，仅 5 个实现、1 个结构守卫与 2 份文档改变。letter898focus/inputs.json 2ede129cddc209da56a1270e5b96be694f020c6abc60bebce541ec7d2b5dde08，12 支持单元与 15 测试。letter898focusa.log.preflight e243cd3f0ce9c4d2e5ad09b622e0b05edcd834f55873f7aee83c7bdd5aaf0edd，电池 39%，未开始构建。接电后用 r898/check-letters.py focus、build/devtools/r5/r0-792/gated-e.ps1 letter898focusb letter898focus guards all 110、r898/check-letters.py focus letter898focusb 依次复查，勿将第 896 版结果移用。

## 2026-12-28 · 899 · I2 命令范围与 S6 复核（尚未实建）

- 第 898 版之后，NativeSubmission 只给非空但无控制块的借用句柄返回 invalid_argument，真正空句柄保留原 unsupported_platform；子对象测试改为在整批拒绝、第二台设备重新绑定成功后才显式录制一次。上面的 letter898focus 只用于复核中间版，不能代替这两项变化。
- PaintSample 末尾增加一个局部 Rect，按 UI 绘制种类读取，不重复执行布局，不复制资源。检查窗只使用所选票据：先在预览坐标下设置窗口裁剪，再合成两轴映射和命令仿射，绘制独立的琥珀色边框及浅色填充，不沿用原透明度。新增 panel_paint_outline_test，扩展 paint_trace_test 与 live_effect_structure_test。接电后新建同源快照及空构建目录，使用 scripts/dev/test.ps1 --profile release -p tests/devtools、tests/architecture、tests/header_cleanliness 以及 S6 三成员分别复验，单任务并逐成员归档。禁止用第 852 版 UI 静态库运行本版 PaintSample 用例。再跑两后端 Progress 检查窗、普通关闭观测对照，区分真实硬件和模拟票据。
- E:/cgpui-01a2a94fed/r899/subset.json e9b4085c22011dc73b67c06eb078b29516f4183edc986bcda05356f046f88c0f 是 39 个相关文件的局部摘要，不是第 899 版整树冻结。check_subset2.py 复查三个工作区成员的原始归档与程序工厂；前一静态检查遗漏换行的第四处禁止词列表，修正解析后核对八处守卫、九种命令与 mcpp 清单（Inspector 45 个源码、Devtools 39 个测试、Charts 18 个测试）。python.json 637c6589e6c0a8fad4be4a1dff9b4b56071755fa0f833ae14af899a1d673c76c，七组 Python 夹具 34 项通过，含第 897 轮的八项。仅一块活动屏，电池 28%，未运行新增 C++ 及窗口测试。

## 2026-12-28 · 900 · C3/C5 连接控制符与 U+070F 差异归因

- E:/cgpui-01a2a94fed/r900/replay.py --red 连续两次复算同一批 2,888 行，核对 sy874a/receipts.json、verified-score.json、同文件 HarfBuzz 基准、输入和日志。首个最短反例 #15（0860 200C）：控制符 x=26.9375，参考 0。原始 619 项 424 通过、48 簇或字形、55 总进距、92 仅控制符 x。pen.py 对 12 对混排词的两个字重检查 42 个控制符，旧记录 42 个全部偏离笔位，典型 #620 为 27.046875 而非 19.078125。控制符必须保留。
- metrics_check.py 直接核对已固定字体的 Windows Unicode cmap、head、hhea、hmtx：U+0020 的 ID 为 2，进距 510/2048 em，32 px 对应 7.96875；原 1,444 项两个字重中独立控制符的偏移 460 个为该值、216 个为 0。55 项总进距差均来自 57 个 U+070F（ID 414，hmtx 为 41，原生 0、参考 0.640625）；48 项首错分成 18 项孤立附标多虚线圆、30 项伸展相关。未按具体字形编号、字体或固定宽度补偿。
- 实现限定条件为恰好一个 UTF-16 连接控制符、一个零进距字形、非零并匹配当前字面的空格 ID。只清横向偏移。E: 的 r900/analysis.json a0d6f487dd5f5bdd9ead9f16ea54289dd05b515ca7f0fece15dbd05ea4c5df94 含六份代码摘要和回放脚本摘要。按旧原点减去相应横偏的离线模型得到 484/619，42 个混排控制符均落在笔位；不是新程序实测。32 项剩余 control_x 均首尾含 ZWNJ，旧 CGPUI 默认段落 LTR，参考单段 RTL，新增三条显式 RTL 对照，不改原分母或段方向。两组离线双向文本夹具 9/9，fixtures.json 391e66dfef0251f35fdfa78369eb30c794699189fd733033710dafbbe52bcd91，第 899 轮局部 39 项仍一致。
- 未接电、电量 20%。本轮未建整树快照或编译。接电后在 E: 新建完整同源版本复验 S6、I2 及文字，重编 text_dwrite_joining_test、两套相关结构守卫、text_cursive_raster_test，原本地字体 --syriac-supplement 与 --mixed-words、原 619 项和两权重、额外边界词分别对照。不要复用旧版 PaintSample 基库。原 424/619 仍是最后核实的实际分数。

## 2026-12-28 · 901 · C3/C5 段首虚线圆与缩写伸展对照

- E:/cgpui-01a2a94fed/r901/contrast.py 读取已固定的第 874 版原生记录，复用 r900/replay.py。使用同一份本地字体和 HarfBuzz 15.0.0 逐行重现原 619 例后再改一个条件。contrast.json 两次复核一致，SHA-256 82f979dbb26ec0251c66742fd6d4195926fe0dd486986fa68e559d9d1533a7e7。未改写历史回执、程序或原评分。
- 开启 BOT 仅改变 18 个 U+0732 起首样本，叠加禁止虚线圆后 619 例全数还原。BOT 组两权重的整词字形多重集相符；常规字重下 15 个仅 x 差、2 个同时含控制符 x 差、1 个总进距差。按单 RTL 段倒排簇且保留簇内次序的离线对照仅能解释其中 15 个，不据此更改段落默认方向或字形。
- 单独禁用 stch 恰好改变 30 个参考样本。原生 19 个与禁用后的字形多重集相符，11 个多两个零进距无轮廓空白，常规字重下其中 7 个还少伸展部件。余 4 个也不能忽略空白计为通过：#334 左端部件原生归属字节 5，参考归属字节 3；重排不能改变归属。30 例中另有 7 个总进距也不同，不重复加入首错 55 例。不得拿常规字重基准验合成粗体位置。
- 本轮仍无交流电，未编译；第 898 版仍是最后完整快照。接电后另建新版本，补跑第 899、900 轮所列回归，并区分真实 LTR、显式 RTL 与参考端 BOT 设置。

## 2026-12-28 · 902 · 连接控制符双向边界

- E:/cgpui-01a2a94fed/r902/boundary.py --red 从第 874 版默认方向原始记录复现 #15、#285 两字重共四个末尾控制符 x 多 7.96875 px，首位对照未偏移。新增 Windows 专用 text_syriac_boundaries.cpp，由 --mixed-words 调用。三个边界词分别用默认、显式 LTR 和 RTL，以同字面独立字母进距和空格字形为准；未改生产实现。旧第 900 轮 text_syriac_words.cpp 已在 r902 同名备份并核对摘要。
- check2.py 复核 Windows 专属登记、七个结构条件、三个行数限制和其余五份第 900 轮源摘要。r902/inventory.json 局部六项 bdcbcc44a6e7bf7a2d86609649d7fe275db0f887817b484ca29999d961e1998d。电池 5%，无交流电；未编译。接电后按第 899–901 轮同源重建，隔离测试也要加入新支持单元。最后整树快照仍为第 898 版。

## 2026-12-28 · 903 · Windows 三成员回归与换机交接

按换机要求在本轮结束后停止开发。此处记录交接点，不表示全部计划或原生 Metal 验收完成。完整清单见同目录 task_plan.md。

- 源码快照 8,902 项，对第 898 版有 24 项增改。903.json 的 SHA-256 为 46351bf6ded38079a27ae23c672e6cddc80ff1c6c9ae3ac60fcbf7a954027c05。用全新构建目录、Windows x64 MSVC 19.44、mcpp 2026.12.13.2、Release /MT、单任务，三个成员分别执行 scripts/dev/test.ps1 --profile release -p tests/<成员>。每组结束即核对清单、编译参数、链接图、对象、程序及源文件摘要，未混用其他版本的库。
- external_metal 4/4，单程序 206 个链接输入，ext903a-tests/receipt.json 1b5512112373c889c1594f1b8db170168b0085d919746662af9cdda524d07eb4。native_metal 3/3，205 个输入，native903a-tests/receipt.json 1c47589110ad7c1749d3f5fb557f3b1eadf38820b87272ed46b058f49719c338。renderer-neutral 20/20，202 个输入，neutral903a-tests/receipt.json ca0fefeaceaeb5c6acee8be6f9d387cdffb03a48d1609eadaf04abddf5fbb122。前两组各自只链接对应 Metal 工厂，中立组均不引入。
- 新机如继续，先按仓库说明安装 mcpp，使用全新构建目录。优先复验 tests/native_pass、tests/devtools、tests/charts、tests/renderer、tests/architecture 和 tests/header_cleanliness。PaintSample 布局已变，UI、检查器和消费者须同版重编。文字另按 docs/native-text.md 使用获准的本地字体运行 --syriac-supplement 与 --mixed-words；第 874 轮 424/619 仍是上次实测，离线推演不计通过。原生窗口、独立平台、真实设备及正式 SDK 项仍按计划分别验收。
- 旧机 E:/cgpui-01a2a94fed 下的临时工作区、原始证据及私有字体不在 Git 内；build/、target/ 等本地输出也不随克隆迁移。需要历史对照时另行保留原件；编译数据库含旧机绝对路径，不能直接当作新机配置。
