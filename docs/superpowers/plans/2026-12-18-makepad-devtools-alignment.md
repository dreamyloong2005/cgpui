# CGPUI 对齐 Makepad：开发工具、高级组件、性能与发布体积

2026-12-18 · **开发工具进入 M4 Linux 验证与 I3 预览，组件及体积工作线独立验收**。基线：CGPUI `f98762ff` 加本地工作区，Grid 扩展尚未提交；[Makepad main @ 15cf31c3](https://github.com/makepad/makepad/tree/15cf31c3a0f67f762acf7c382b8322554b6415d3)。已落地内容和复测命令见 [Component Lab 基线](../../component-lab-baseline.md)、[M1 帧观测与 TestApp 定位](../../frame-observation.md)、[M2a 检查窗](../../frame-inspector.md)、[M2b 热更新](../../live-reload.md)、[M2c 自定义效果](../../custom-effects.md)和 [M3 源码更新与绘制检查](../../live-effects.md)。其余新增类型、文件、命令、指标为拟议内容，不是当前 SDK 承诺。

## 0. 总路线：四条工作线共同验收

| 工作线 | 必须交付 | 依赖关系 |
|---|---|---|
| M0–M5 开发工具（本文第 1–7 节） | 自定义 Shader、热更新、可视化调试、自动化测试 | M0 定实验夹具，M1 提供共享观测，M2a 提供真实像素；M3 只代表开发工具首个完整示例，不代表全部对齐。 |
| [C0–C9 高级组件](2026-12-18-makepad-components.md) | **完整 Dock 停靠系统、DataGrid 数据表格、图表、日期选择器、Markdown 编辑器、PDF 阅读器、地图、音视频、3D 视图** | 九项都是计划内交付；按包选装，不要求应用全部链接。每项先做可交互样例 A，再做完整目标 B。 |
| [P0–P6 运行时性能](2026-12-18-makepad-performance-size.md#2-makepad-的机制如何迁移) | 可见区索引、增量排版、有界加载、绘制复用、紧凑提交和增量上传、局部重绘对照 | P0 与 M0 同步，P1–P3 跟组件走；P4–P6 只根据实测收益启用。 |
| [B0–B4 应用与 SDK 体积](2026-12-18-makepad-performance-size.md#4-cgpui-二进制瘦身实施) | 最终消费者基线、可选包隔离、独立 size 预设、资源清单、CI 预算 | B0 在新增组件前建立，B1 从第一个组件开始执行，B4 每批报告，不等全部开发结束再裁剪。 |

### 长期目标与边界

**M3 Windows 示例已贯通，M4 先推进 Linux 窗口验证和 I3；R1 的 [C1 Dock](../../dock.md) 已进入预览。** 下面是 CGPUI 的长期范围，不是 Makepad 已有能力清单，也不扩大 M3 的验收范围。正式目标要求交付可用能力，但不要求应用默认链接；实验和预研可在给出证据后停止。

| 优先级 | 类型 | 纳入范围 | 明确不做 |
|---|---|---|---|
| P1 | 正式交付 | S2–S5 采样、网格、计算管线与受控 GPU 命令；H4 重建恢复、H6 版本化状态迁移；T4 硬件矩阵、T5 物理端到端验证 | 不移交框架队列所有权，不迁移活对象内存，不把模拟结果标成物理实测 |
| P2 | 正式交付，按需启用 | S6 后端原生扩展及外部渲染结果合成；I5 已运行的 CGPUI 开发应用主动授权检查 | 不自建通用 3D 引擎，不接管外部引擎运行时，不附加任意进程 |
| P2 | 独立实验 | H5 仅替换显式注册、ABI 兼容的函数或模块；I4 受限参数编辑 | 不承诺任意 C++ 函数原地替换，也不以重启冒充替换 |
| P3 | 技术预研 | H7 在独立开发工具进程评估 JIT | 不承诺与任意 C++ 程序等价，不给常规应用引入 JIT 运行时 |

本表的优先级 P1–P3 与性能专项的阶段号无关。S、H、I、T 分别表示图形扩展、热更新、检查器和测试。依赖按各节说明执行，不按编号强制串行。

### 分批实施与退出条件

以下是跨工作线的先后关系，M、C、P、B 的编号不互相对应。原有 M 系列的工期估计不覆盖新增工作。

| 批次 | 开工与交付 | 退出条件 |
|---|---|---|
| R0 基线 | M0 + C0 + P0 + B0，建立空窗、hello_window、工作台与 progress 的 Release 消费者。 | 记录同设备同后端的可复现帧、分配、运行依赖、主程序与解压目录字节；未具备环境的平台保持待测。 |
| R1 桌面与数据 | M1、M2a/b/c；B1 和 B4 基础检查。先做 [C1 Dock 跨平台适配与自动化](2026-12-18-makepad-components.md#dock-执行顺序)，再用 P1 交付 V1 可见区与锚点，推进 C2 DataGrid、C4 日期。 | 工作台内日期筛选表格、跨栏停靠、浮动再合并、布局恢复；三个组件独立消费，空窗不带新增模块。缺设备不阻塞其他组件，不能据此关闭 C1 B。 |
| R2 内容与交互 | M3、C3 图表、C5 Markdown；二维几何批绘、P2、B2。 | 百万点流式曲线和万块文档分别对照全量路径；同功能 Release 与 size 预设比较，保留正确性与延迟证据。 |
| R3 文档与地图 | C6 PDF、C7 地图共用 Q1 有界资源队列，P3、B3。 | 文档和地图的真实加载任务均可取消、有预算、离线可测，数据和依赖许可清单齐全；首屏不等后台全部完成。 |
| R4 媒体与视口 | C8 音视频、C9 3D；G1 离屏颜色/深度目标、采样与设备恢复；按热点评估 P4/P5。 | 带声视频播放、seek、静态模型旋转/拾取、菜单覆盖、设备恢复与资源释放。G1 必做，不等待 S2–S6 公共扩展。 |
| R5 联合验收 | 汇总并复核前面各批次已执行的 M4 平台验证与 T4 实测；P6 独立实验；B4 对照所有单包和组合消费者。 | 每项 B 阶段、平台和已选提供器分别有场景证据；报告未通过项、性能差异、单包净增与组合体积。单列 T4/T5 证据及缺口，不以构建或低层通过代替实测。 |

**R1：[V1 与 DataGrid](../../data-grid.md)、[C4 日期选择器](../../dates.md) 已与 Dock 在[独立账本工作台](../../ledger-workbench.md)组合预览。** 已验证已提交区间筛选、跨栏、浮动合并、布局恢复、业务键和撤销。Win32、X11 与受限 Wayland 已有程序事件验证，后两者为 WSL2 软件 Vulkan。[独立 SDK 消费](../../sdk-packaging.md#workspace-component-measurements)已覆盖 Windows /MD 和 WSL2 host-coupled 本地安装子集。Win32 双后端单屏 T3 已通过跨窗回停，[手动观测](../../dock.md#双屏手动观测)可记录捕获与位置变化，但不推断物理拔屏。正式归档、macOS 编译及 Metal、原生 Linux 桌面和 T4 实物双屏仍须补测，不等整个 M4、M5 或 R5。某个平台或设备可用就先验对应项，无需凑齐矩阵。R5 仍缺证据的项目不签收。见 [Dock 验收记录](../../dock.md#dock-验收矩阵)。

**R2：[图表](../../charts.md)与 [Markdown](../../markdown.md)已进入独立预览。** 已完成百万点与万块文档模型对照，Windows、WSL2 X11 与 Wayland 桌面程序输入验证，补了 30 轮插入 / 撤销到成功帧的主机计时。[表格行列编辑](../../markdown.md#表格编辑的范围)已在上述四条窗口路径验证 15 帧双栏状态与五步撤销。[内容 SDK](../../sdk-packaging.md#content-component-measurements)在 Windows 和 WSL2 各跑八种组合、56 项 CTest，拆开图表拾取、事件及文案对象后另有等功能对照。[Ctrl+8 工作台](../../studio.md#笔记与信号同帧压力)同帧追加数据与编辑笔记，区分静态、历史和全景。[C++ 和 JSON 围栏](../../markdown.md#代码围栏高亮)与[表格对齐](../../markdown.md#表格列宽与对齐)均区分像素和属性验证。[查找替换](../../markdown.md#查找替换)、[列表与引用续写](../../markdown.md#列表与引用续写)和[矩形多格操作](../../markdown.md#矩形多格选择与粘贴)沿用单份源码与文档历史。双栏读回发现并修复了 [Vulkan 选区与光标漏绘](../../renderer-planning.md#vulkan-text-selections-and-carets)。[B2](../../size-experiments.md)已测 Windows 归档、Linux 段回收与五组 Studio 编译参数。Linux 部分首帧 P95 退化，不改默认；Windows 完整矩阵、同功能交互 P95 和正式分发仍待补。

**R2 编辑与体积复核**：[多行任务和引用](../../markdown.md#多行列表与引用)支持有向选区、一次撤销和 Studio 浮窗接续；[超宽行](../../markdown.md#超宽行窗口)按字素切换为源码窗口，另测首次中文绘制和静态重画。四条桌面路径均完成八帧和六帧回放，注入事件与平台输入法实测分列。[九单元 B2](../../size-experiments.md#万块增量模型复测)和[十一程序 B4](../../studio.md#markdown-多行编辑与超宽行)区分编译开关、功能增长和无窗归档对象。

**R2 Windows B2**：[六组链接对照](../../size-experiments.md#windows-桌面链接与外置符号)实测 14 个目标。当前 Release 已有未用代码回收和相同函数折叠的效果。外置 PDB 能恢复公共名称，源码行仍待带调试信息的全图重编译验证。

**R2 标题编辑**：[多行标题和段落](../../markdown.md#多行标题和段落)在万块场景验证双栏、撤销重做、八帧像素和未改标题对照。[无窗链接](../../sdk-packaging.md#content-component-measurements)另查 ELF 符号与 PE 时间戳归一化，不能只数归档成员。

**R2 行内编辑**：[组合格式](../../markdown.md#行内组合格式)复用解析配对，Windows 双后端各 18 帧。仅检查画笔属性无法发现装饰线漏绘，故对相同选区逐帧读回并核对邻行。[工作台](../../studio.md#行内组合格式的链接成本)另验浮出、回停、逐级撤销及 11 项链接。

**R2 跨行编辑**：[跨行组合格式](../../markdown.md#跨行组合格式)按可见正文决定整批开启或移除，在标题、段落、列表与引用之间保留结构、方向和一次撤销。[工作台](../../studio.md#跨行组合格式的链接成本)覆盖浮窗接续和换组后重做。八帧功能回放与宿主延迟、实体输入分别验收。

**R2 字形与命中**：[共享富文本测量](../../renderer-planning.md#rich-text-fonts)支持按字重和样式选择原生字形。[Markdown 双后端对照](../../markdown.md#粗体与斜体字形)分别核对四种字体覆盖、删除线与复原帧。重跑了第 734 轮原件的解锁 DX12 路径。帧读回仍属 T2，非输入设备或显示器验收。

**R2 性能复查**：[十万行表编辑](../../markdown.md#长表插行删行与撤销)支持局部插删行、跨行修改及撤销，破坏表格结构时回退。[十帧重排探针](../../markdown.md#编辑后的可见行重排)逐次累计布局，另验[链接成本](../../studio.md#长表结构编辑的链接成本)。[图表上传](../../charts.md#原生窗口的图像上传核对)用五个独立负载逐帧复核渲染器诊断，另用读回查像素。DX12 压缩的是中间 CPU 副本数量，不是 GPU 传输字节。

**R3：[PDF](../../pdf.md) 与[离线地图](../../maps.md)已共用 [Q1](../../resources.md)。** 首批覆盖 300 页合成 PDF、[连续阅读](../../pdf.md#连续阅读)、[跨页搜索与高亮](../../pdf.md#跨页搜索与高亮)、跨反经线离线地图、快速切换取消、缓存和每帧传输预算。B 阶段已加入文字选择、书签、链接确认、[缩略图](../../pdf.md#缩略图侧栏)及[本地离线包](../../maps.md#本地-xyz-归档)。[可选的 ZIP 读取器](../../maps.md#归档按需链接)不进入 Studio，外部库和数据按 [B3 清单](../../resource-manifest.md)分开盘点。已增加[本地 MVT 与样式](../../maps.md#本地矢量瓦片)、[授权 HTTP 入口](../../maps.md#授权-http-瓦片)和[快照到期](../../resources.md#快照到期)。无授权公网测试；真实 HTTPS、正式分发、长会话和设备验收保留。

七个编辑入口已[按需接入文本剪贴板](../../studio.md#按需接入文本剪贴板)。[私有 X11 验证](../../pdf.md#独立剪贴板验证)覆盖 PDF 反向拖选、跨客户端读取与清除，不能替代 Wayland、Windows、macOS 系统剪贴板或实体键鼠验收。

**R4：[本地音视频](../../media.md)已接入 Windows MF / XAudio2 和 [Linux AVI、libsndfile、PulseAudio](../../media.md#linux-本地播放)。** 静音验证顺播、定位、重开、[按设备 ID 切换](../../media.md#指定音频输出)与关闭。Windows 另验最小化恢复与[30 分钟连续时间码](../../media.md#30-分钟连续时间码)，根/附加窗共用[零尺寸暂停](../../frame-readiness.md)。Win32 与 WSLg 另测倍速、字幕、全屏和 Studio 隐藏恢复，独立播放器与 Studio 共用[按变化刷新](../../media.md#按变化刷新)。[设备变化通知](../../media.md#设备变化通知)已接入独立播放器；Linux 通过[虚拟输出移除、同名恢复与控件路由](../../media.md#linux-离线与虚拟输出回归)。WSLg 默认端点两次长播失败，[并发短测](../../media.md#短样本与其他进程同时绘制)仍有超时；独立 Linux、macOS、物理声画同步与设备热拔尚未签收。

**R4 / C8-B 预览**：[Motion JPEG AVI](../../media.md#motion-jpeg-avi) 和 [macOS 本地播放](../../media.md#macos-本地播放)分开验。先验文件解码和无设备 PCM，再验 Core Audio 设备及 Metal 窗口，最后核对[四个可执行文件的直接导入](../../media.md#macos-直接导入核对)和打包开销。Windows 隔离解码、模拟事件和合成 Mach-O 不能替代 Apple SDK 编译、设备切换、原生全屏和实际链接。

**R4：[C9 / G1](../../scene3d.md) 已有可选的场景包和独立视口。** Windows DX12、Vulkan 实测交叉网格逆序遮挡、菜单合成、重用、预算拒绝及受控设备重建后图集重传。非场景消费者不携带 G1 着色器；后端通用接入代码的成本另计。[受限 glTF 2.0 / GLB](../../scene3d.md#本地静态模型) 已支持嵌套静态节点、不透明 PNG 贴图及异步换源。Windows 双后端及 WSL2 软件 Vulkan 通过连续切换；PDF、地图、模型加载复用[私有任务组回收](../../resources.md#任务记录回收)。

**R4 资源复核**：[离屏压力](../../scene3d.md#离屏资源压力)暴露 X11 同步续帧递归导致的栈溢出。已让第二次连续同步请求[交回事件循环](../../frame-readiness.md)，不改变帧准入的退避机制。Windows DX12 / Vulkan 与 WSL2 X11 / Wayland 软件 Vulkan 各通过 10,320 个场景帧及 513 个无场景帧；另测[单窗重建](../../scene3d.md#重复开关)。独立图集探针曾遇到 Wayland 图像准入超时，不能用长跑通过替代。持续运行、真实跨屏、独立 Linux 硬件和 macOS Metal 仍需独立验证。

**R5 首轮：[Studio 联合工作台](../../studio.md)已组合 C1–C9。** 五组布局覆盖浮动回停、编辑状态、隐藏暂停和跨池竞争，已测 Win32 DX12 / Vulkan 与 WSL2 软件 Vulkan（Linux 跳过媒体）。[Wayland 帧准入](../../studio.md#wayland-等待)和[九个单项对组合的体积](../../studio.md#windows-体积盘点)已有实测。[体积候选的窗口回归](../../studio.md#体积候选的窗口回归)已分开核对普通版、SVG 归档版与 Linux 回收版；Linux 组合主程序单用段回收减少 59.87%，不是发行包比例。[Linux Studio 独立预设](../../size-experiments.md#linux-studio-独立预设)已验证两次新构建的文件与归因一致，分离符号后运行文件为 3,631,520 B，外置依赖单列。[同源五组实验](../../size-experiments.md#linux-studio-优化矩阵)已量化 Os、Oz 和 LTO 的额外收益与首帧、联合场景的 P95 退化，不批准替换默认 Release。Windows 锁屏时失败的三项 Vulkan 桌面像素回归已在解锁后串行通过；不以联合示例替代各组件 B、M4 跨平台、T4/T5、P6 或正式发行验收。

**M4 首批**：[Linux Slang 双窗探针](../../live-effects.md#linux-预览与双窗回归)已经过 X11 / Wayland 原生窗口的 Vulkan 保存、回滚、恢复和换窗检查（WSL2 软件渲染，T2）。[I3 时间线预览](../../frame-inspector.md#i3-时间线预览)已接入 A/B 事件、成功帧和重载决策，修正子窗将广播唤醒当输入的反馈循环。新增[逐节点与动作返回记录](../../frame-inspector.md#派发明细与刷新请求)、同窗刷新请求及处理器耗时。已按[派发开销对照](../../frame-inspector.md#派发开销对照)减少深路由的诊断容器扩容。H2 继续使用独立的源码监督流程，不从 stdout 接受控制命令。

**M4 受控进程**：[Progress CG1 会话](../../preview-session.md)用继承的专用管道实现七类请求，默认拒绝读回，显式授权后按票据核对帧与图像。修复建窗前定时器未唤醒、TestContext 子窗输入误投主窗和调整尺寸后样本缺失。创建应用前先检查首条传输帧，退出时先释放管道，再单独核对原生进程是否按期结束。Win32 DX12 / Vulkan、WSL2 X11 / Wayland 软件 Vulkan 已验证双窗动作、拒绝与复位。

**H3 可变容器预览**：在[固定布局](../../live-reload.md#h3-固定布局预览)基础上，[受限行列容器](../../live-reload.md#h3-可变容器与状态)可重排、换型、删除及恢复两个注册叶节点。按窗口、键和类型保留身份及局部状态；换型、删除时即使窗口暂停绘制，也清理失效焦点、捕获、手势和组合输入。含可编辑节点时 CG1 即使获授权也拒绝导出像素。仅覆盖 Progress 与程序级输入，不等于通用布局语言、系统 IME 或跨进程迁移。

**M4 失败记录与回放首批**：[F7 未采样绘制](../../frame-inspector.md#未采样绘制与等待区间)显示最后检查点，合并连续等待区间，不发布失败图像。对已成功呈现的[Progress 双窗断言](../../preview-session.md#失败记录与重试)，可查看脱敏事件、树和失败区域，重新授权后在独立会话复跑。Win32 双后端与 WSL2 X11 / Wayland Vulkan 四组正常预期、故意不符和重试均已核对。[第二场景](../../preview-session.md#控件换型与滑块恢复)覆盖聚焦滑块换型、失焦、移除和恢复。两场景合计 [24 次会话](../../preview-session.md#两个登记场景复测)。仅覆盖登记场景；通用场景回放、[Wayland 短会话总时延](../../preview-session.md#可变容器与短会话复测)、macOS、Linux 物理环境、T3、正式 SDK 和可选包外部消费等仍待验；不关闭 M4，不算 I5 或 T4/T5。

**第 835 轮 M4**：增加[无截图的热更新回退](../../preview-session.md#无截图的热更新回退)。第三个登记场景只看双窗状态、帧、派发和诊断，区分重复提交、拒绝与复原。两种像素检查仍需授权，本场景拒绝授权。固定回执与原生三次独立进程分别验证，不能用历史像素会话代签。

**第 894 轮 M4**：[无窗宿主](../../../tests/devtools/preview_rollback_test.cpp)在两个 Progress 视图上经实际 CG1 解码、解析、事务和按键派发跑过第 2–21 步。同尺度与模拟 100% / 200% 都验证了重复配置、错误列 116、两窗分别走步长 5、还原步长 50。Windows 隔离 Release 15 项行为、6 项结构通过。无窗首尾查询必须拒绝设备身份；不是 T2。脚本另核对首个失败断言和异常退出的先后，并把三次对照限定为同一个构建，修复后手动重试则可换版。

**M4 默认 SDK 观测消费首批**：新增[无窗口 CMake 样例](../../sdk-packaging.md#headless-frame-observation-consumer)，仅链接 `cgpui::cgpui`，验证两窗刷新来源、UI 计时、退订与旧帧持有。WSL2 已将当前工作区 11 份 Release 库与公开头置于独立前缀，在源目录外编译、链接并通过 CTest，原有窗口样例也能呈现。Windows x64 对 12 份本地 `/MT` 库逐一检查运行库指令后，外部直接编译链接运行通过，不是 `/MD` CMake 包。不是干净提交制作的 SDK，不替代该发行包、macOS 和可选工具包的隔离验收。

**M4 可选 SDK 工具消费**：[独立的工具版](../../sdk-packaging.md#optional-development-components)按需导入 `cgpui::devtools`、`cgpui::ui_testing`。Windows 本地 /MT 和 WSL2 Release 已在仓库外验证单项和联合消费；后者还验证同一批库生成的两套默认程序逐字节一致。拒绝跨前缀、缺库和未知必需组件。正式归档和原生平台不能以此签收。

M5 是独立于 R0–R5 的长期交付批次。可提前建设硬件测试环境，不让高级图形接口或 JIT 预研阻塞九类组件。R5 通过不代表 M5 已交付。

**每批合入要求**：行为测试 + 模块结构守卫 + Lab 场景 + 指定平台结果 + P0/B0 同口径差异。新组件没有资格反向进入基础包。未选中的组件、解码器或开发工具进入最小消费者即阻断。性能实验无收益可保留原路径并记录结论，不能以降级功能、移除回退或把文件移到首次下载的方式宣称瘦身。

## 1. 开发工具交付目标：用同一个示例验收四项能力

开发者运行一个 C++23 示例，拖动滑块改变进度条；在编辑器里修改主题和像素函数，保存后预览更新，滑块数值与键盘焦点保留；点选进度条能看到布局、裁剪、着色器版本和本帧绘制统计；CI 用同一场景复现交互并比较像素。

| Makepad 参照 | 首个工作流 | 后续交付与边界 |
|---|---|---|
| [Shader 示例](https://github.com/makepad/makepad/blob/15cf31c3a0f67f762acf7c382b8322554b6415d3/examples/shader/src/main.rs) | S1 由用户提供 Slang 像素函数，框架管理矩形、裁剪、混合和后端 | S2–S6 逐步开放 GPU 能力；嵌入式 3D 视图由 C9 单独交付 |
| [Relax 热编辑](https://github.com/makepad/makepad/blob/15cf31c3a0f67f762acf7c382b8322554b6415d3/docs/agents/live-ai-workflow.md#L24-L53) | H1/H2 主题、参数、Shader 原地更新 | H3 受限布局，H4/H6 重建与状态恢复；H5/H7 不作为恢复路径的前提 |
| [Storybook](https://github.com/makepad/makepad/blob/15cf31c3a0f67f762acf7c382b8322554b6415d3/apps/storybook/src/registry.rs) 和[检查命令](https://github.com/makepad/makepad/blob/15cf31c3a0f67f762acf7c382b8322554b6415d3/docs/agents/app-remote.md#L87-L102) | I1/I2 控件预览、点选高亮、布局检查 | I3 时间线和失败帧回放，I4 实验性编辑，I5 授权检查；不是全量 IDE |
| [Counter UI 测试](https://github.com/makepad/makepad/blob/15cf31c3a0f67f762acf7c382b8322554b6415d3/examples/counter/tests/ui.rs#L14-L32) | T1/T2 用同一组定位器查语义和渲染像素 | T3 系统集成、T4 硬件矩阵、T5 物理输入到屏幕输出分别验收 |

**先做 Windows DX12 闭环，接着用 Windows Vulkan 验证接口可移植性，再验 Linux Vulkan、macOS Metal。** 某后端未通过前只报告该后端未就绪。移动端沿用[独立计划](android-ios-development-plan.md)，不阻塞桌面；不得用桌面结果替代真机验证。

## 2. 先解决共用问题：一次观察，多个工具消费

**M4 原生回归补测**：[Progress 五项检查](../../frame-inspector.md#progress-原生回归)已串行验证 M1、M2a、H1、S1 和 H1 + S1。Win32 DX12 / Vulkan、WSL2 Xvfb X11 / WSLg Wayland 软件 Vulkan 共 20 项通过。修正双窗票据同步重入时先报错后成功退出的问题，按实际窗口句柄、设备、帧序、像素和拒绝版本验收。[普通 H1 每组 50 次保存](../../live-reload.md#双窗保存复测)另核对两窗帧序和分位数，四组 P95 均低于 250 ms。Cocoa 仅提供基础检查入口，尚无本批 Metal 实测；保留 T3–T5 和完整金图待验。

**M1 首批实现**：[FrameObserver](../../../include/cgpui/ui/observation/observer.hpp) 在两条窗口路径采集成功帧；[Locator](../../../include/cgpui/testing/locator.hpp) 和 [Driver](../../../include/cgpui/testing/driver.hpp) 已独立为 `cgpui.ui-testing`。工作台同名项、动态容器、静态借用内容、多窗口隔离及失败帧已覆盖。

第 750 轮补上 [T1 虚拟滚动定位](../../frame-observation.md#定位虚拟列表)：按容器和当前帧寻找后代，区分预加载与中心可见，限制滚轮次数并重验事件路由。十万行 TreeView 在末帧仅采集 12 个节点。没有为普通应用引入测试依赖，不代替系统滚动和真实设备验证。

**M2a Windows 首批实现**：[截图票据、双窗口探针与独立检查窗](../../frame-inspector.md)已在 DX12 和 Vulkan 验证。进度条仍为普通矩形绘制；右方向键由运行时注入。已验证 I1 基础选取和 T2 原生纯色像素，不代替自定义 Shader、绘制归属、样式来源、进程协议、完整差异报告及跨平台验收。

**M2b Windows 首批实现**：[H1 文件热更新与参数预览](../../live-reload.md)已在 DX12 和 Vulkan 验证。修改 Progress 的背景、间距和进度条两色可原地更新，检查窗区分当前资源版本和截图版本。普通矩形路径每个后端各保存 50 次，保存到观察到双窗口成功帧的 P95 分别为 182.191 ms、176.516 ms，含防抖。

**M2c Windows 首批实现**：[S1 矩形 Shader](../../custom-effects.md)将同一份 Progress 源打成一个包，DX12、Vulkan 均在硬件窗口验证 25% → 75% 像素变化、裁剪、平移、旋转、半透明和遮挡。检查窗可选 `--effect`；双窗 H1 参数更新通过，不包含 H2 源码编译。ABI 仍为候选，Metal 和跨平台验证待补。

**M3 Windows 首批实现**：[Progress 源码热更新与绘制归属](../../live-effects.md)。DX12、Vulkan 硬件窗口各通过同批主题与 include 更新、错误保留旧版、修复、附加窗口关闭隔离和故意失败的局部差异报告。各 50 次保存到观察到双窗成功帧 P95 为 1,453 ms、1,204 ms。仅覆盖单效果、显式标记的 UI 命令与 T2，不代表通用多效果管理、Grid 调试、真实设备恢复或物理端到端通过。

**第 836–837 轮 H2 复验要求**：未改动的文件只复用 include 解析结果，仍逐次读完并检查完整图。按[同版双窗对照](../../live-effects.md#同版双窗对照)分别测试 v1 和 v2。语法错误和错目标两条路径都要证明间距 20 → 8 的编辑确已尝试、失败后两窗仍为 20，修复时程序与配置一致。逐次计时结束后检查 r6–r55 发布与两组已知程序相符，缺摘要的历史计时不作新版通过证据。

### 2.1 现状与接入点

| 已有实现 | 复用策略与缺口 |
|---|---|
| [主窗口帧流程](../../../src/ui/runtime_renderer_frame_results.cpp)、[附加窗口帧流程](../../../src/ui/runtime_window_frame_results.cpp) | 主窗口 `after_render` 早于布局，且应用可自设回调；两条流程都接入独立观察器，不占用或覆盖应用回调。 |
| [ElementTree](../../../include/cgpui/ui/element_tree.hpp)、[容器自有子项](../../../include/cgpui/ui/element_layout_nodes.hpp)、[静态树](../../../include/cgpui/ui/static_element_tree.hpp)、[工作台](../../workbench-widgets.md) | 运行时节点、容器内部子元素、静态 span、应用安装的 WidgetTree 必须分别取样。不能只枚举 `preorder_ids()` 或以 `render()` 返回空值判断窗口没有元素。 |
| [无障碍树生成](../../../src/ui/element_tree_accessibility.cpp)、[ViewInputState](../../../include/cgpui/ui/runtime_input_state.hpp)、[帧统计](../../../include/cgpui/ui/runtime_diagnostics.hpp) | 复用角色、名称、选中状态、焦点、捕获、悬停与统计。另存布局路径、裁剪和绘制归属；调试元数据不改变系统无障碍树。 |
| [render_view](../../../src/ui/render_view.cpp)、[RenderFrame / Renderer](../../../include/cgpui/renderer/renderer_frame.hpp) | 在本次 `present()` 前申请读回，成功后立即复制像素。不能只在帧后读取 `last_frame_pixels()`，它可能保留旧图，且存储是借用的。 |

### 2.2 共享的数据契约

以下字段是逻辑模型，不规定二进制布局。预览、检查器、测试驱动使用相同 schema 版本和选择器实现。

```text
FrameKey     = session + window_id + window_generation + present_sequence
FrameSample  = key + size + dpi + backend + resources_revision
               + nodes[] + input + counters + optional(capture_id, pixels)
NodeSample   = sample_local_id + parent + optional(runtime_element_id)
               + key_path + role + name + states + logical_bounds
               + optional(clip, transform, z, style_source, grid, paint_range)
CaptureTicket = request_id + window_generation + surface_epoch + min_sequence
```

1. **身份。** `ElementId` 不是跨帧定位器。优先用窗口别名与显式 `ElementKey` 路径；静态树/工作台可注册由业务 ID 派生的测试键。名称与角色只作备选。局部节点 ID 仅在该快照有效；未注册稳定键时不承诺跨帧跟踪。重复匹配返回候选路径，禁止默认点第一个。
2. **采集。** UI 线程在最终布局就位后复制节点，绘制时按需记录命令区间，成功呈现才提交本窗口样本；失败只保留失败原因，不推进成功序号。静态树的 span、字符串视图和渲染器借用像素必须在有效期内复制。用实际安装的树判定来源，避免将容器子项重复加入。无可访问内部结构的自绘对象只展示宿主及其绘制区间。
3. **截图。** 请求先入窗口队列并触发重绘。只有同票据申请成功、同一帧 present 成功、窗口与 surface 仍匹配、读回有效，才返回图像。尺寸或设备代际变化使旧票据失效；`frame_not_ready` 等待唤醒，恢复中不得复用已尝试 present 的 frame。无读回支持返回 `unsupported`，禁止用旧图补齐。截图失败不改变应用正常呈现语义。参见[历史捕获用例](../../../tests/renderer/renderer_capture_history_test.cpp)。
4. **并发与成本。** 客户端仅消费自有不可变副本；所有检查、修改和输入回到所属 UI 线程，销毁窗口自动取消请求。关闭工具时不新增遍历、复制、GPU 读回或后台线程。启用时默认只留每窗口最新样本，统计环形缓冲 120 帧；只按请求截图、查看细节或导出，限制队列、像素和快照字节，超限明确报告。
5. **进程边界。** 首版 C++ 进程内 API；M4 由开发者显式运行的监督进程启动预览子进程，以继承的专用管道交换版本化消息。受控预览允许 `windows/tree/pick/act/wait/capture/reload`，消息带请求号、窗口代际、超时和错误码。I5 另用只读权限集，不继承预览控制权限。禁止任意求值、任意进程附加和网络监听。默认屏蔽输入文本/敏感值；截图和原始事件只向明确授权的会话开放，敏感区域遮盖或拒绝导出。关闭工具不能留下可控入口。

## 3. 自定义 Shader：让应用写效果，不接管 GPU

### S1：第一个可发布的矩形像素效果

采用现有 [Slang 链路](../../shaders.md)，应用效果使用[独立打包器](../../../scripts/dev/pack_effect.py)。现有 `compile_shaders.py --check` 继续检查框架内置产物，不把用户文件写入框架的 generated 目录。

```cpp
// 初始化时载入完整 .cgeffect 字节，保留成功的句柄。
auto progress = cgpui::EffectProgram::load(bytes);
if (!progress) return std::unexpected(progress.error());
// View::paint 内按本帧值填槽，颜色为非预乘 RGBA。
cgpui::ShaderParams params;
params.v[0][0] = fraction;
params.v[1] = {0, 1, 0, 1}; // fill
params.v[2] = {0, 0, 1, 1}; // track
paint.draw_effect(bounds, *progress, params, fallback_color);
```

```hlsl
// progress.slang：入口由框架包装；左上角 uv=(0,0)，y 向下。
float4 effect(EffectInput i, EffectParams p) {
    float fill = saturate(p.v[0].x);
    return i.uv.x < fill ? p.v[1] : p.v[2];
}
```

- **ABI v1。** 框架提供固定矩形顶点阶段；输入为局部 UV、逻辑尺寸、DPI、应用显式提供的时间。参数为 8 个 16 字节对齐的 float4，共 128 字节，未填槽清零；公共输入另传，不假定全部放得下 Vulkan push constants。返回线性直通 Alpha 的 RGBA，包装层统一处理不透明度、混合及输出编码。首版禁止用户资源绑定、纹理、存储写入和自定义顶点布局。只加载受信项目的效果，反射校验不等于执行沙箱。
- **打包。** 默认 v1 包包含 DXIL、SPIR-V 两套顶点和像素阶段，检查反射、大小、阶段和校验值。旁置清单记录源、包装层和各阶段哈希、编译器与参数。运行时无需 Slang/DXC。M3 支持[受限本地 include 依赖快照](../../../scripts/dev/effect_sources.py)，仅改配置不重编。
- **第 801 轮，单目标候选。** [CGEF v2](../../custom-effects.md#固定后端与-metal)只编所选后端，MSL 分阶段打包，设备建立管线，接入双窗 H2、Cocoa 五项检查与 B3 清单。单独跑[错目标与恢复](../../custom-effects.md#错目标原生验证)。MSL 输出、Apple 原机编译、原生像素、错误恢复各自验收；不得把旧的双包、离线编译或合成日志当作本次通过。此前 Cocoa 仅有基础入口的说明只适用于早期版本。
- **提交。** `PaintList → EffectPaint → EffectDraw → RenderFrame::draw_effect`。在[命令转换](../../../src/ui/render_view_commands.cpp)单独分派，[几何规划](../../../src/renderer/planning/effect_geometry.cpp)沿用普通矩形的变换、裁剪和透明度。每次绘制冻结参数，经顶点属性传递，按效果统计命令与提交数。效果是批次边界，不跨效果重排或复用旧整帧命令。
- **资源寿命。** [程序句柄](../../../include/cgpui/renderer/effect_program.hpp)拥有不可变字节码；DX12、Vulkan 在各自设备上按程序实例懒建管线，设备资源或相关渲染通道退役时释放。不跨实例按内容去重。空句柄和不支持效果的 Renderer 可画指定占位；[选择代理](../../../src/renderer/renderer_selection_metadata.cpp)转发后端能力。H2 在切换前[逐窗预建候选](../../../examples/inspector/prepare_progress.cpp)，预建失败不修改场景。真实设备丢失及恢复另验，不能吞掉后端错误。
- **验收。** 100×20、DPI=1、进度 0.25，像素 (10,10) 为绿、(60,10) 为蓝；改 0.75 后 (60,10) 为绿。另测同帧两组参数、透明度、裁剪、旋转、前后遮挡、坏包、未支持后端、重载中的设备丢失与窗口销毁。先过 DX12，再以相同输入在 Vulkan 和 Metal 检查，不允许占位色冒充成功。

### S2–S6：可选 GPU 扩展

**[S2 首批：可分离图像滤镜](../../image-filters.md)** 已在 Win32 Intel DX12 / Vulkan、WSLg X11 / Wayland 软件 Vulkan 逐像素对照，另验不读回的重复帧、分配复用与回收。Windows 两端有受控设备重建回归。输入、横向中间与纵向结果按角色分开，复用 G1 同类离屏颜色目标与 UI 合成路径，不要求链接 3D 包。本批为固定三点核的可选候选，不是任意用户纹理绑定或通用 pass，未冻结 ABI；Metal 与独立 Linux 另验。

**[S2 换序与 Metal](../../image-filters.md#跨帧换序和换源)**：新增三端共用的槽位规划，按快照身份而非 UI 顺序保留上传，另验换色后相邻块和预算拒绝。旧版 26,885 点结果不覆盖新版 28,005 点与暂存计数。macOS 候选接入独立 Slang 包、队列内上传、两遍渲染和 UI 合成。验收须分别提供 Apple 原生编译、硬件探针、资源退役和 Mach-O 分包结果；离线生成源码或 CPU 对照不能代签。

**[S3 首批：自定义网格管线](../../mesh-passes.md)** 在相同四条路径验收了两套用户编写的顶点与片段函数、布局重排、分段索引、深度、混合及 UI 裁剪，每条 114,240 点。Windows 另验受控恢复。仅支持单流位置和颜色，不开放任意属性或绑定；与 G1 共用深度附件实现而非固定光照程序。程序包、原生资源与普通位图互相独立。Metal、独立 Linux、P0 和发行 SDK 待验。

**[S3 单目标与 Metal 候选](../../mesh-passes.md#metal-候选路径)**：同一源直编 CGMP v2，与 S1 共用包格式校验，与 G1 共用颜色和深度附件，与 S2 共用槽位规划。单独核对编译、加载、设备像素、失败后换序恢复和 Mach-O 分包；Cocoa 探针必须提供一份不含 MSL 的反例。S4 计算和 S5 采样不因 S3 接入而通过。

**[S4 首批：计算分桶与显示](../../compute-passes.md)** 在 Win32 Intel DX12 / Vulkan 和 WSLg X11 / Wayland 软件 Vulkan 完成非整组输入、存储缓冲区、计算写到片段读、逐桶对照、超限拒绝与资源退役，每条 127,296 点。Windows 另验两端受控恢复及 Vulkan 未提交输入替换。首批仅一维无符号累加，不是任意存储程序。Metal、独立 Linux、P0 和发行 SDK 待验。

**[S4 单目标与 Metal 候选](../../compute-passes.md#metal-候选路径)**：CGCP v2 直编，MSL 组宽绑定到内核名。按输入数、桶数和宽高复用私有分配，不复用上次的累加结果。S3/S4 共用原生探针外壳，但分别核对帧序、像素、预算、错目标拒绝和恢复。Metal 必须在原生 Cocoa 硬件运行带错目标的 137,088 点序列；另验 Slang 实际反射、Apple 设备建管线和 Mach-O 分包。S5 采样图不在本项内。

**[S5 首批：受控渲染图](../../render-graph.md)** 已实现 S2、S3、S4 结果 → 一或多层采样网格 → UI。编译时检查声明与实际访问、环、过期名称和预算；帧准备合并隐式依赖，去重并按先写后读录制。第 585、587 轮上述四条路径各核对 107,712 点，另验未读回重排帧、附件回收和 Windows 受控设备重建。每个采样网格只读一个同尺寸 RGBA8 输入，不开放任意 GPU 命令或 S6 原生句柄。Metal、独立 Linux、P0 和发行 SDK 另验。

**第 809 轮 [S5 Metal 候选](../../render-graph.md#metal-候选路径)**：CGGM v2 从源直编；沿用 S3 参数，片段独占纹理 0。共享帧计划先检查所有隐式依赖再录制，诊断分开统计被裁剪的图像与实际提交。原生验收分为独立 MSL、外置包正常运行、S3/S4/S5 逐一换错和六个 Mach-O。真实 Slang 生成阶段不等于 Apple 设备已编译执行，模拟日志也不计入硬件验收。

**第 811 轮 S5 编译检查**：真实负例中反射和包装器读取均保留。打包器还须拒绝生成函数忽略采样形参的程序，保护上次可用包和回执，并复核有效阶段字节不变。不是通用 MSL 数据流证明。

**[S6 首批：原生离屏录制](../../native-passes.md)** 已提供独立 DX12、Vulkan 入口。外部代码仅在当前帧内绘制框架提供的 RGBA8 目标，随后由 UI 合成。第 634、635 轮上述四条路径各对照 61,440 点，验证跨设备拒绝、遗留帧、在途引用、附件回收和手动缩放，Windows 另验受控重建。

**第 810 轮 [S6 Metal 帧内候选](../../native-passes.md#metal-候选路径)**：单独选择 `native-metal`，不引入 Vulkan 适配器。按渲染器绑定，统一预检，逐目标使用独立编码器；每批保留回调载荷至命令缓冲完成。原机验收须核实两窗使用同一块 GPU 仍拒绝跨窗借用、61,440 点、18 批 66 次录制及 9 个附件退役。设备重建、外部纹理导入和独立队列仍须单列，不由此签收。

**[S6 外部图像](../../external-images.md)**：第 668–670 轮同四条路径验证提供器自有纹理、一次性完成信号、Dock 显隐与覆盖、拒绝及退役，每条 21,984 点。后续[独立生产队列](../../external-images.md#独立生产队列)实测 Intel DX12 fence 和 NVIDIA Vulkan 时间线：生产已提交但未放行时，UI 继续刷新三帧；放行后按完成点合成。两端分别比对 14,640 / 19,248 点，另验受控重建。单图形队列 Vulkan 明确拒绝，不改变普通设备要求。[scene3d.external](2026-12-18-makepad-components.md#外部渲染结果合成) 的真实跨屏、拔屏、Metal、独立 Linux、P0 和发行 SDK 仍待验。

**第 811 轮 [S6 Metal 外部图像候选](../../external-images.md#metal-候选路径)**：提供器自有纹理与帧内绘制共用预算，不共用附件所有权。支持同一命令流录制、一次性发布和独立队列的 Metal 共享事件。检查未发布图像、重复纹理、两种缓存回滚、异步退役与队列阻塞期间的 Dock 刷新；正常和独立队列各自核对像素、完成批数和关闭。真实硬件、设备恢复、Darwin 链接和可见桌面压力不由此签收。

**S6 恢复和环境对照**：修正 Vulkan 提交与退役等待连续失败后复用未触发 fence，以及[九处设备和交换链创建失败](../../../tests/renderer/vulkan_device_recovery_create_outputs_test.cpp)误销毁输出。[独立客户端对照](../../external-images.md#wayland-独立客户端对照)同一程序在 WSLg 上 5/10、私有 Weston 上 10/10。保留 WSLg 超时和锁屏下桌面背景失败。第 731 轮在解锁单屏对照时，Vulkan 弹窗和 DX12 图像批次的原版及重建版均通过了真实桌面采样。

**[S6 第 728 轮压力](../../external-image-pressure.md)**：新增按设备代际延迟创建和复用 DX12 独立 DIRECT 队列的可选入口，跨隐藏保留、设备重建后旧标记失效。6 对 Windows 实测另验进程句柄与 DXGI 局部预算；同设备连续六批暴露的字形查询历史增长已修正。普通绘制不创建生产队列。锁屏、WSL2 软件 Vulkan 和受控移除仍不代签可见桌面、物理设备或 macOS。

**[G1、S2–S6 可选 SDK](../../sdk-packaging.md#optional-offscreen-components)**：第 703、704 轮从实际本地归档解包后，Windows 新增 15 个、WSL2 新增 12 个独立 CTest，检查公开头、受控输入、组合链接、间接依赖与实际装载对象。原生完成点加入后重编，两端均再次通过；新增工厂与后端装载隔离检查。两端未请求组件的 GUI 与观测程序均与各自基础包逐字节一致。没有分发应用程序的着色器，不是干净发行或 GPU 验收。

S1 在 DX12、Vulkan、Metal 验证后再稳定后续公共接口。G1 是 [C9 视口](2026-12-18-makepad-components.md#c9--3d-视图scene3d) 的内部离屏能力，不依赖公共扩展。以下各项按后端独立记录支持状态；不支持时显式返回原因，回退路径另测。

| 阶段 | 前置与交付范围 | 最小验收场景 |
|---|---|---|
| S2 采样与多通道滤镜 | S1 + G1 颜色目标。声明只读图像、采样方式和中间纹理，禁止同一子资源同时读写 | 两遍横纵滤镜对照参考图，验证边缘、透明度、缩放和中间目标回收 |
| S3 自定义图形管线 | S1 + G1 深度目标。声明顶点布局、索引、网格、顶点与像素入口、深度及混合状态 | 交叠网格交换绘制顺序后遮挡正确；拒绝错误布局、越界索引，UI 叠层仍可裁剪 |
| S4 计算管线 | 复用效果包的目标选择和反射校验，另定义 Compute Shader、Storage Buffer、工作组与 dispatch 上限，不依赖 S3 | 对非整组长度数据分桶，与 CPU 结果逐项比较；验证计算写入后绘制读取、超限拒绝和设备重建 |
| S5 受控 Render Pass | 复用 S2–S4 的资源契约。应用声明输入、输出和依赖，用受限编码器录制；框架负责排序、屏障和生命周期 | 计算结果 → 离屏网格 → UI 合成，检查读写顺序；拒绝依赖环、未声明访问和过期资源 |
| S6 原生后端互操作 | S5 之后，按后端提供独立的 DX12、Vulkan、Metal 适配入口；首个消费者是外部渲染结果合成 | 同设备离屏结果与 UI 叠加；错误设备、格式或同步条件应拒绝，窗口关闭和设备更换后旧句柄失效 |

**命令所有权**：仅向受信扩展借出当前 pass 范围内的资源和录制上下文。禁止接管提交队列、交换链、present 或自行释放框架资源；原生扩展不是任意 GPU 命令沙箱。每个后端都要验证扩展前后的普通 UI 绘制、跨帧资源回收和失败诊断。计算与多 pass 的性能收益按 [P0](2026-12-18-makepad-performance-size.md#p0--建立可比较的测量环境与-m0b0-同时) 单独对照，不能仅凭 GPU 路径可运行就替代默认实现。

## 4. 热更新：明确哪些能保留进程

| 变化 | 路径 | 保留与失败行为 |
|---|---|---|
| H1 颜色、间距、Shader 参数 | 监听声明过的资源，解析为类型化补丁。主题复用 [Theme](../../../include/cgpui/ui/style_tokens.hpp) 和 [set_app_theme / set_window_theme](../../../src/ui/runtime_theme.cpp) | 在原始主题副本上重建，保留窗口覆盖；删除配置恢复默认。参数变化不编译 Shader。 |
| H2 Slang 源码及 include | 根据依赖图只重编受影响效果，创建候选管线，帧边界替换 | 编译或管线创建失败继续使用最后成功版；首次无可用版本才用占位。显示文件、行列、后端和日志。 |
| H3 布局与组件属性 | 仅为声明过的预览场景提供受限 JSON 配置：键、容器、间距、布局、可见性及已注册动作；不引入通用脚本 VM | 以稳定键和类型恢复状态。被删除、重命名或换类型的节点按策略丢弃状态；焦点失效时释放捕获、取消组合输入，不把输入转给新节点。 |
| H4 C++ 逻辑、头文件、依赖 | 监督进程调用 `scripts/dev/build.*` 构建独立候选产物，新进程启动并完成首帧握手后再切换 | 明示为**重建重启**。仅恢复应用主动导出的版本化数据，如滑块值、展开项、滚动锚点。构建失败保留旧进程；不迁移裸指针、GPU 句柄、任务、IME 或未保存文档。 |
| H5 受限替换（实验） | 只对预览程序主动注册、ABI 兼容、无跨模块对象所有权的函数或模块实验；在无在途调用的安全点切换版本 | 用相同进程 ID 和新行为证明替换。ABI 不符、仍有任务或回调时拒绝切换，保留旧版本或显式转 H4，不能把重启计为 H5 通过。 |
| H6 状态迁移（正式） | H4 先支持同版本恢复；H6 按稳定业务键、类型和 schema 版本校验字段并显式转换。对象布局改变时由新进程构造新对象，不复制旧内存 | 测试字段改名、新增默认值、删除、未知版本及损坏快照。必需状态转换失败则不切换；可选字段仅按声明恢复默认并报告。 |
| H7 JIT（预研） | 在独立工具进程对同一预览逻辑比较 LLVM/Clang JIT 等候选与 H4，不预设采用哪种工具链 | 记录冷启动、增量保存至成功帧 P50/P95、峰值内存、工具包体积、诊断和平台限制。无法证明收益或隔离时保留 H4，不在发布应用中加载 JIT。 |

**H4/H6 联合验收**：先验证同版本重启，再把进度条状态由 v1 的整数百分比迁移到 v2 的归一化数值。旧进程在 75% 导出，候选首帧应显示 75%，按仍有效的业务键恢复焦点。切换前核对快照版本；期间若旧状态已变，重新取样或放弃候选。注入构建失败、迁移失败、首帧超时，旧进程须仍可交互，候选不遗留窗口和子进程。H6 不依赖 H5 或 H7。

**Progress 首批已验证**：[双窗交接与版本确认](../../rebuild-progress.md)在 Win32 DX12 / Vulkan 和 WSLg 软件 Vulkan X11 / Wayland 通过 1→1、1→2、2→2 和八类失败。第 593–596 轮四条路径还通过了[真实编译失败和传递头、直接头、入口增量重编](../../rebuild-progress.md#可重复的传递依赖测试)。仅限无外部写入的 Progress；显式触发、全新进程，不是 H5、H7 或任意应用对象迁移。macOS、独立 Linux 及正式 SDK 另验。

H1 [已实现的配置](../../../examples/inspector/progress.live.json)（由场景注册允许修改的键和类型）：

```json
{
  "schema": 1,
  "scene": "progress",
  "theme": {
    "colors": { "demo.surface": "#182231" },
    "spacing": { "demo.gap": 14 }
  },
  "parameters": { "fill": "#00FF00", "track": "#0000FF" }
}
```

场景的 C++ 模型拥有进度值；配置不反序列化整个 View，也不覆盖交互值。[H1 解析器](../../../src/devtools/reload/live_config.cpp)拒绝 `fraction` 和 `effects`。M3 的 H2 由[独立监督脚本](../../../scripts/dev/watch_effect.py)显式指定入口；[工作线程](../../../src/devtools/reload/effect_feed.cpp)验证候选包及配置，按内容复用程序，UI 线程对所有目标预建管线后在帧间替换。未来扩展至多个效果时再加入稳定逻辑 ID 与依赖图，不能让未受信 JSON 任意指定源文件。

第 812–814 轮：独立验收编译失败、回执或包被占用时的发布回滚、合法包缺少当前目标时的[双窗预建拒绝](../../live-effects.md#同版双窗对照)。按同一可执行文件比较双目标和单目标的六步、换窗与各 50 次保存，核对发布字节及实际成功帧。错目标不同于设备丢失，合成日志、无窗编译和旧版窗口结果不代签本版原生回归。

**H1/H2 更新协议：** 文件保存 → 100 ms 合并同一批变更 → 内容去重 → 工作线程解析/编译 → 按需在所属设备准备管线 → UI 线程在下一帧开始前提交 → 成功帧报告版本。每批使用单调 revision，迟到的旧任务直接丢弃。关联主题和 Shader 同批准备，任一失败整批不切；多窗口各自确认成功帧，不宣称跨显示器同时呈现。候选被拒绝、窗口关闭或设备代际变化时释放未使用资源。无变化不请求新帧。

**约束：** 只读项目明确列出的源文件，监听器忽略输出、临时文件和缓存；编辑器原子换名、重复事件、坏 JSON、非法浮点和缺失 include 有专项测试。H4 首先验证 mcpp 的产物隔离和依赖发现，仅接管无外部副作用的预览目标，构建目录与运行中映像分离；新进程不能与旧进程同时写业务数据。不要在同一地址空间卸载仍持有虚表、模板对象和回调的 C++ 动态库。

**H5 实验结论**：保留为[独立的注册函数替换测试](../../preview-experiments.md#h5-同进程替换注册函数)。Windows 与 WSL2 分别在同一 PID 和同一 Progress 实例上接续，拒绝不兼容、旧版、任务或回调占用时的切换。必须提前登记且严控所有权，不把它放进一般应用或作为 H4 的默认替代。

**[H7 预研结论](../../preview-jit.md)：不采用。** 第 671、678 轮 Win32 Intel DX12 / Vulkan 比较同一双窗步长变更。独立 Clang REPL 仍依赖 H3 的登记动作，典型延时与直接重载均约 31 ms，增加 106,137,088 B 工具。长尾在逆序对照也出现在无 JIT 路径，不能归因于编译。保留 H3 与 H4/H6；此实验不开放任意 C++ 求值、活对象迁移或正式 JIT 运行时。

**[H3 请求长尾定位](../../preview-reload-latency.md)**：第 707、708、717、718 轮 Windows 锁屏，不运行 JIT。32 个 ≥400 ms 请求中，11 次重载、21 次按键，全部有一次主命令列表或图形队列原生提交调用本身 ≥400 ms。逆序两轮均触发严格门槛。第 731 轮解锁复测，两个后端共 1,252 次请求均未达到阈值。第 732 轮加入仅限临时入口的单窗、并排和覆盖三组对照，3,756 次请求均未达阈值；普通 CG1 仍要求双窗身份不同。线程计费不能代替调度跟踪，不能将 CPU 侧调用区间写成 GPU 执行时间或认定锁屏为原因。

## 5. 可视化调试：预览场景 + 检查器

在现有 [Widget Catalog](../../../examples/api_parity/public_window_examples_widget_catalog/main.cpp) 之外增加独立的 `examples/component_lab`，不改变历史对标示例的入口。每个场景有稳定 ID、构建函数、可调参数、初始状态与预期断言，预览和测试引用同一个场景库。

```text
┌ 场景 / 窗口 ───┬──────── 实时预览 ─────────┬ 属性 / 事件 ─────────┐
│ progress       │ [进度条：75%]              │ key: demo/bar        │
│ grid-form      │ 轨道、裁剪、命中边界叠层    │ rect / clip / DPI    │
│ virtual-tree   │                            │ effect: progress v7  │
├ 元素树 ────────┤                            │ focus / capture      │
│ demo > bar     ├────────────────────────────┴──────────────────────┤
│ demo > slider  │ 帧序号 · 命令数 · 资源上传 · 重载错误 · 事件轨迹  │
└────────────────┴───────────────────────────────────────────────────┘
```

- **I1 选取。** 先用独立检查窗口展示快照与帧图，在帧图上点选，不给业务窗口注入点击。坐标先扣除缩放预览的留白，再按实际 framebuffer 与逻辑视口换算。在线精确拾取使用运行时同一命中逻辑，并核对帧代际；历史帧仅显示保存的几何候选，不能假称复现任意自定义命中。支持选中节点与父级、键路径搜索、窗口切换；检查器窗口不检查自己。
- **I2 布局。** 展示盒子、实际布局、裁剪、变换、层级、主题来源。Grid 从本次布局结果提取轨道、名称、间距及 subgrid，**不可为调试再次调用** [layout_grid](../../../src/ui/element_grid_snapshot.cpp)。Grid 依赖未合入时功能可关闭。首版缺少来源的值标为未知；源代码跳转仅对显式记录过源码位置的调用点开放。
  - [Grid 检查窗](../../frame-inspector.md#i2-grid-轨道检查)使用 `lab_inspector --grid` 进入，不替换 Progress 示例。主窗和附加窗的[动态布局样本](../../frame-observation.md#同帧-grid-轨道)按成功帧发布，默认关闭。分别验收：重测不增加布局次数、轨道与最终放置吻合、历史帧只按保存边界选取、工具无输入转发、每个后端的目标读回与设备信息。`--grid-smoke` 不代替物理测量或全平台验收。
  - 第 774 轮 [CSS Flex 检查窗](../../frame-inspector.md#i2-css-flex-检查)使用 `lab_inspector --flex`，默认不采样。检查[同帧行和子项](../../frame-observation.md#同帧-css-flex-行与子项)的方向、排序、固定和分布间距、自动外边距及溢出。重测替换、折叠子树预算、历史帧与点击空白分别登记回归。`--flex-smoke` 与 `--grid-smoke` 共用双窗和读回核对；需用同版头重编，按后端单列实测与未开启时的体积成本。
- **I3 时间线。** [F7 预览](../../frame-inspector.md#i3-时间线预览)默认关闭，最多 128 条，可冻结翻阅，不复制输入正文或图像。按窗对比派发与成功帧时的焦点、指针捕获者，标注观测序号；同步捕获通知不再覆盖原始按键记录。已显示输入目标、事件消费、绘制提交与丢弃、上传、重载诊断。每事件最多 32 条[实际处理结果](../../frame-inspector.md#派发明细与刷新请求)，区分目标、冒泡、合成点击、视图及作用域动作；指针捕获是目标重定向，不虚构捕获阶段。已记录派发内同步失效请求及含嵌套调用的墙钟耗时。已支持未采样绘制的检查点与 Progress 失败用例复跑。已显示[六类异步刷新来源](../../frame-inspector.md#异步刷新来源)、目标窗与回调编号。按 [F8](../../frame-inspector.md#f8-渲染器分段)查看渲染器六段，按 [F9](../../frame-inspector.md#f9-ui-分段)查看 UI 构建、布局、绘制与转交四段。[双窗校验](../../frame-inspector.md#异步请求与分段实测)覆盖四组 T2，已可复跑进度条与[滑块换型](../../preview-session.md#控件换型与滑块恢复)，其他场景尚未登记；[现有统计](../../../src/ui/runtime_renderer_diagnostics.cpp)未提供的数据标为 N/A，不把 0、API 墙钟或 present 次数解释成 GPU 时间。调试叠层不参与命中、布局、无障碍树或默认截图。
- **I4 实验性编辑。** [F4 临时编辑](../../frame-inspector.md#i4-临时参数编辑)仅在 `--edit --live` 下启用，支持 H1/H3 的六个字段、32 步撤销、整组重置及显式导出差异，不回写源码。关闭检查窗恢复最后一次接受的配置。[四条 T2 路径](../../preview-experiments.md#i4-双窗与包隔离)已核对双窗、错误回退和关窗恢复。不扩展授权检查或远端命令。
- **I5 已运行应用的授权检查。** M4 的子进程协议稳定后，允许主动启用检查功能的本地 CGPUI 开发应用发起一次性会话，由用户确认目标窗口、数据范围和时限。只读树与统计是默认上限，截图需单独授权并脱敏；不开放输入、重载、任意求值或网络监听。与 I4 编辑、受控预览子进程的动作权限隔离。验证未启用、拒绝、过期、撤销、断连和窗口重建后旧会话均不可用，普通发布构建无检查入口。
- **I5 进程内首批**：[用户授权与只读面板](../../local-inspection.md)绑定示例的 Progress A、范围、代际和时限。已验证未启用与终态拒绝、跨观察器及同 ID 重建；Win32 双后端和 WSLg 软件 Vulkan 双窗口系统均经自动授权、拒绝、撤销、空闲过期。未开放截图或外部附加，未将程序注入算作真人确认。可选库无窗消费和常规程序链接已复核，正式分发与其他平台另验。

## 6. 自动化测试与物理验收

| 层级 | 驱动与目的 | 必测失败 |
|---|---|---|
| T1 确定性逻辑 | [TestApp](../../../include/cgpui/ui/test_app.hpp) + [TestRunSeed](../../../include/cgpui/ui/test_runner.hpp)，模拟输入、虚拟时钟、任务完成，查语义和布局 | 重复键、隐藏禁用、节点回收、焦点丢失、窗口关闭、超时；不生成伪 GPU 截图 |
| T2 真实渲染 | 原生窗口接收与 T1 同语义的输入步骤，执行 GPU 绘制，按 CaptureTicket 比较像素 | 截图残留、DPI、resize、透明混合、坏 Shader 回退、设备恢复；注明事件是程序注入还是 OS 输入 |
| T3 系统集成 | 每平台独立运行小型 OS 输入用例，验证窗口激活、IME、系统菜单和可访问性 | Win32 已验证 [UIA](../../preview-session.md#win32-系统无障碍实测)、[原生菜单加速键](../../preview-session.md#win32-原生菜单实测)、[IMM32 定位](../../preview-session.md#win32-双窗输入法定位)与 [Dock 激活和取消](../../dock.md#系统事件与窗口复用)。Win32 解锁后 DX12、Vulkan 各三次单屏跨窗回停通过；私有 Xvfb 的 XTEST 跨窗回停通过。真实中文输入法组词、独立 Linux 桌面与 macOS 仍待测 |
| T4 真实硬件矩阵 | 按实际 GPU、驱动、显示器及输入设备建表。覆盖集显和独显、多屏异 DPI、触摸、窗口跨屏与设备恢复；逐项记录输入来源 | 软件回退不得填硬件行；缺触屏或第二块屏幕时相应项待测。程序注入只能验该硬件的渲染部分，不能证明实体按键或触摸路径 |
| T5 物理输入到屏幕输出 | 使用真实键鼠或触控操作，以外部高速摄像或同步触发器与光学传感器观测按下到屏幕区域变化 | 未捕获输入起点、目标物理屏幕、输出变化或有效时基的样本不计为通过。窗口截图、GPU 读回和 present 时间都不是物理出光证据 |

**证据不互相替代。** T1–T3 复用定位器与场景断言，T4/T5 复用场景和预期而非强制使用合成输入。每条结果标明层级、场景、平台、实际后端、设备、输入来源、输出观测方式及通过／失败／待测。M2a/M2b/M2c/M3 的运行时按键与真实窗口像素属于 T2；即使使用硬件 GPU，也不自动升级为 T4 或 T5。

**T5 首个用例**：预先聚焦进度条，物理按下右方向键，观察进度由 25% 到 75% 时条内 (60,10) 附近从蓝变绿。记录逻辑坐标到面板区域的映射、刷新率、相机帧率或采样率、时基校准与测量误差。先核对动作结果，再报告有效次数、失败及丢样原因；做延迟比较时每组至少 50 次有效动作，报告 P50/P95。没有设备或校准记录则标待测，不用 H1 的 250 ms 保存目标作输入延迟门槛。

第 817 轮新增[外部采集与离线复核](../../physical-progress.md)。按同一时钟上的按键和面板标注逐次检查动作，保留失败与丢样，按单组计算延迟区间。合成夹具不计入样本；仍需真实采集、校准凭据和独立复核，脚本不签收 T5。

拟议接口示例（测试驱动伪代码；每步失败立即终止并留证）：

```cpp
auto scene = driver.open("progress", {.width=400, .height=240, .dpi=1});
auto slider = scene.by_key("demo/slider");
slider.focus();
slider.press("Right");                   // 场景约定从 25% 到 75%
scene.wait_for_value("demo/slider", "75%");
scene.expect_focused("demo/slider");
if (driver.has_real_pixels()) {
    auto image = scene.capture_next_present("demo/bar");
    image.expect_linear_rgba8(60, 10, {0, 255, 0, 255}, 2);
}
```

**执行契约：**

- 定位器每次重新解析，限定窗口、祖先路径和业务键；无结果、歧义、过期或被遮挡均明确报错。真实指针点击检查当前命中；语义 invoke、控件赋值和指针输入是三种操作。虚拟列表先滚动到目标再定位，不能点击已回收节点。异步等待以条件和成功帧为准，限定超时与最大步数，禁止固定 sleep。持续动画不要求全局空闲。
- 必须截图的 T2 套件启动时断言真实读回能力及**实际后端**，不能因为示例中的条件分支而跳过。固定场景尺寸、字体、颜色模式、时间、seed 和缩放。先核对帧号与区域，再统一编码及 Alpha 语义。纯色内部采样初始容差每通道 2/255；文字先断言布局、基线与墨迹范围，再用同平台基准图。抗锯齿边缘使用显式区域容差，不用全局放宽掩盖错误。
- 基准按 OS、后端、设备类别、DPI、主题、字体哈希分组；缺少基准时标未验收。更新必须显式批准，不在失败重跑时自动覆盖。失败输出至 `build/devtools/runs/<run-id>/`：步骤、seed、版本、后端、资源 revision、脱敏树和事件；像素用例另附 expected / actual / diff、尺寸与色彩元数据。区分首跑失败与重试成功。
- T1 每次 PR；T2 在可用的 Windows DX12/WARP、Windows Vulkan、Linux Wayland/X11 Vulkan、macOS arm64 Metal 分组执行，软件与物理 GPU 分开。重载风暴、设备恢复、真实 OS 输入放夜间或发布前。缺少平台运行器记录未验证，不给跨平台通过结论。
- T4 在对应设备可用时首测，之后按平台定期回归；T5 在发布候选与输入/呈现链路重大变更时执行。用例、设备清单、外部测量记录与构建版本关联；只保留获准采集的目标区域。无硬件的 CI 可以完成低层回归，不能签署相应物理验收。

## 7. 文件归属与实施顺序

按 [架构边界](../../architecture.md) 单向依赖。下面为建议的叶文件名；公共头只放声明和值类型，非模板实现放聚焦的 .cpp / .mm。兼容聚合头只转发；不将新实现堆进大型 runtime、平台应用或 renderer 入口。

| 模块 | 公开入口 / 实现归属 | 结构与行为测试 |
|---|---|---|
| 观测与帧事务 | `include/cgpui/ui/observation/{frame,node,observer}.hpp`；`src/ui/observation/{dynamic_tree,static_tree,frame_sample,capture_ticket}.cpp` 和私有头。两条窗口路径只调用薄桥接 | `tests/ui` 动静态、多窗口、聚合容器、应用回调并存；`tests/architecture` 禁止依赖工具包 |
| 效果命令与资源 | `include/cgpui/renderer/{effect_program,effect_draw}.hpp`、`include/cgpui/ui/effect_paint.hpp`；`src/renderer/planning/effect_geometry.cpp`、各后端独立的管线、录制与回收文件 | `tests/renderer-neutral` ABI/顺序，`tests/ui` 提交，`tests/devtools` 原生像素，`tests/architecture` 结构；后续补 `tests/renderer-dx12` 恢复 |
| 场景、检查与重载 | 可选 `packages/devtools`，`include/cgpui/devtools/` 和 `src/devtools/{scene,inspect,reload,session}/`；`examples/component_lab`、`examples/inspector` 只负责装配界面 | `tests/devtools` 场景与版本协议，`tests/ci` 监督进程和打包器故障注入；正式 SDK 不默认链接工具、监听器和检查服务 |
| 驱动 | `packages/ui-testing`，`include/cgpui/testing/{locator,driver,expect}.hpp`、`src/testing/`；TestApp 适配器和 native 适配器共享查询与断言 | `tests/ui-testing` 查询、等待、回放；T2 复用同一批场景。运行时不反向依赖测试库 |
| 长期扩展 | S2–S6 的公共资源描述与各后端实现分开；H4/H6 的进程监督与状态转换分开；I5 使用独立会话权限校验。依赖方向见[分包约束](2026-12-18-makepad-performance-size.md#高级能力的依赖隔离) | 各可选包需有独立消费者、失败用例和依赖守卫；H5/H7 用隔离实验目标，T4/T5 的设备控制与采样脚本放在应用之外 |

新增包、示例、测试目录必须登记[根工作区](../../../mcpp.toml)；新增源码子目录像 [ui 包的 observation](../../../packages/ui/mcpp.toml) 一样显式登记。新增测试文件进入对应 suite 的 `[test] discover`，同步独立头检查、结构测试及有关 CI 清单，例如 [Windows 公共像素清单](../../../scripts/ci/windows_dx12_inventory.py)。新增虚函数必须提供旧 Renderer 的默认行为，做第三方模拟实现编译测试；重建 SDK 与消费者，不能假设 C++ 二进制 ABI 不变。

### 分批合入，避免四个子系统互相等待

| 批次 | 前置 | 最小可验收交付 |
|---|---|---|
| M0 基线和夹具 | 无 | 用普通矩形实现 progress；采集关闭工具的开销、初始化、主题、静态树和多窗口对照，固化常量和 seed。 |
| M1 观测与定位 | M0 | 进程内样本 + T1；两条窗口路径、嵌套容器、静态树和工作台都能定位；旧句柄和重复键测试通过。 |
| M2a 取图与检查 | M1 | [Windows 首批已验证](../../frame-inspector.md)：T2 截图票据 + I1 检查窗；两窗口分别为红蓝，失败帧不得返回前一张图；关闭窗口不悬挂。 |
| M2b 资源更新 | M1 | [Windows 首批已验证](../../live-reload.md)：H1 + 参数预览。确定性测试注入 100 次变更及跨批乱序；双窗口原生探针核对焦点、滑块值、窗口级主题、像素与错误回退。 |
| M2c 自定义效果 | M0，可与 M1 并行 | [Windows 首批已验证](../../custom-effects.md)：S1 中立契约、打包器、DX12 及 Vulkan 像素与双窗 H1 参数更新；形成 v1 候选，Metal 通过后再冻结。 |
| M3 首个完整演示 | M2a/b/c | [Windows 首批已验证](../../live-effects.md)：H2 + I2，执行下方脚本。保留应用主窗，使用附加窗口 B、C 验证关窗与票据隔离；只在 Progress 场景宣称四项能力贯通。 |
| M4 跨端与工具完善 | M3 | Linux 与 macOS 原生矩阵、独立预览进程协议、I3、H3、T3 和 SDK 外部消费；分别报告缺口。 |
| M5 长期交付 | M4，按工作线独立验收 | 图形 S2–S6、重建与迁移 H4/H6、授权检查 I5、硬件与物理验收 T4/T5 分别记录示例、失败用例、平台证据与体积。H5、H7 和 I4 单列实验结论，均不阻塞正式路径。 |

**M3 联合验收脚本：** 启动 progress → 25% 时确认右侧蓝色 → 聚焦并按键至 75% → 确认 (60,10) 变绿 → 修改间距，确认布局变化但进度条仍为 100×20、焦点不丢 → 将填充从绿改红，检查 revision 与红色像素 → 制造 Slang 语法错误，旧版本和红色画面继续有效 → 修正为绿色 → 打开第二窗口并关闭第一窗口，确认票据隔离 → 导出一次故意失败的差异报告。颜色采样均以进度条局部坐标计。

**初始性能目标，须在 M0 固定机器后复核：** 未启用时新增观察器的逐帧堆分配、读回和遍历均为零；开启只读观察时，1,000 个已物化节点的额外 CPU 时间 P95 ≤ 1 ms（不含主动截图）。本地增量保存到同 revision 首次成功 present，主题 P95 ≤ 250 ms、示例 Shader P95 ≤ 2 s，计入防抖；预热后各测 50 次。记录编译器、驱动、前后台、CPU/GPU 与缓存状态。超标先报告分段耗时，不把目标写成已测结果。

**实施后的回归入口**（PowerShell，新增 suite 需先注册；不是本次执行记录）：

```powershell
$env:MCPP_JOBS = '1'
./scripts/dev/build.ps1 -p examples/component_lab
./scripts/dev/test.ps1 -p tests/architecture
./scripts/dev/test.ps1 -p tests/ui
./scripts/dev/test.ps1 -p tests/ui-testing
./scripts/dev/test.ps1 -p tests/devtools
./scripts/dev/test.ps1 -p tests/renderer-neutral
./scripts/dev/test.ps1 -Renderer both -p tests/renderer
./scripts/dev/test.ps1 -p tests/renderer-dx12
python scripts/dev/compile_shaders.py --check
```

Linux、macOS 走同目录 `build.sh` / `test.sh` 并补平台原生验证。发布前分别验收工具启用和禁用构建；普通应用无需安装检查器、监听脚本或着色器编译器即可运行预打包效果。
