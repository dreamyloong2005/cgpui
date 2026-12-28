# CGPUI 开发工具对齐方案

- [x] 核对 Makepad 参照、CGPUI 帧统计、绘制命令及现有计划。
- [x] 核对两条窗口路径、主题和像素读取的限制。
- [x] 写出四项能力的分阶段接口、示例与验收条件并检查引用。

初轮仅设计；后续按“开始实现”推进下方 R0 首批，不改动现有工作区的 Grid 和移动端代码。

查找输入状态时旧路径 view_input_state.hpp 不存在；已用声明定位 runtime_input_state.hpp。

## 追加范围：组件、性能和体积

- [x] 核实九类组件和 Makepad 性能、体积机制及本库可复用基础。
- [x] 将交付依赖、性能实验、体积预算与合入门槛接入主计划和专项文档。
- [x] 校验本地引用、固定版本上游路径与验收覆盖。首轮检查误将 P50/P95/P99 百分位识别为阶段，已限定到阶段标题/表格首列后复核通过。

## 开始实现：R0 首批

- [x] M0/C0：建立独立空窗、按钮与 progress 目标。用 TestApp 交互、PaintList 和结构守卫验证。
- [x] P0/B0：真实窗口首帧/稳态探针与按构建结果识别的发布消费者体积报告。
- [x] Windows Release 构建、定向测试和[可复现的本机记录](../../docs/component-lab-baseline.md)，列出剩余验收项。
- [x] 修正 Vulkan 将缓存字形误记为新上传的诊断；真实 `ab → ab → abc` 窗口回归和聚合饱和测试。
- [x] 第 763 轮 R0 [静态树与主题切换](../../docs/component-lab-baseline.md#静态树与主题切换)独立负载与登记。固定 1,001 节点，普通与观察路径分开；成功回调、准入重试、奇偶分组和交错进程的 8 项 Python 合成测试通过。
- [x] 第 764 轮 [双组离线复算](../../scripts/dev/compare_static_theme.py)及[原始记录复核](../../scripts/dev/benchmark_evidence.py)。两组分别重算，不跨组相减。静态树、P6 和图表合成测试分别 13、29 和 25 项通过。
- [x] 第 764 轮 Windows Release 定向重链：静态树、轨迹、桌面租约和三个结构守卫 6/6。未计入主工程或正式性能数据。
- [x] 第 776、777 轮第 773 版 Windows 主工程 R0 静态树和轨迹 2/2，结构定向实跑，计时程序八种占用拒绝和链接输入核对通过。
- [x] 第 779 轮 [Windows 静态主题交错测量](../../docs/component-lab-baseline.md#第-779-轮windows-静态主题实测)。DX12 和 Vulkan 各两组，每组 6 对，48 进程、57,600 个计时帧；没有一致的切换收益，DX12 多次准入另查。
- [x] 第 780 轮 [按准入次数拆分回调](../../docs/component-lab-baseline.md#按准入次数拆分回调)。离线组内按一次与两次尝试比较，不跨进程合并帧。15 项 Python 夹具及四组原日志复算通过。
- [x] 第 781、784 轮有序无障碍事件归并、Windows UIA 树索引和 Provider 复用。定向通过重排、失败重试、对象寿命、结构及分配检查。1,001 节点稳定拓扑的索引替换不含入参复制为零次普通分配。
- [x] 第 789 轮用第 787 版 Windows Release 复验 [UIA 非空旧槽退役](../../tests/platform/win32_uia_duplicate_lifetime_test.cpp)。重复、截短与相同 ID 重建从旧版残留 1 个引用变为 0，旧对象退役与新对象导航通过。
- [x] 第 787 轮 [同负载跨版交错工具](../../docs/component-lab-baseline.md#同负载跨版本对照)与原日志离线复算。静态主题 24 项合成测试通过。未将单版报告拼为跨版结果。
- [x] 第 790–792 轮，[索引峰值计量](../../tests/platform/win32_uia_tree_peak_test.cpp)及重挂优化。Windows Release 定向通过首末建表请求失败、回滚、重试与销毁；只重挂时跟踪峰值 114,612 → 71,796 B，重排和混合恢复原版峰值。
- [ ] 同负载原生帧时、准入与唤醒等待、真实读屏另验。减少临时索引不等同于跳过平台发布。
- [ ] R0 其余项：其他平台原生配对、完整性能对照、符号与链接归因、外部 SDK 和其他操作系统验证。不能从行为回归推断优化收益。

测试驱动使用 --profile release（mcpp test 不认 --release）；缺实现的首次场景构建如预期被 scanner 拒绝。隐藏原生窗口的初次 DX12 测量没有完成；改用有界的前台窗口进程以获得真实 present，拒绝用隐藏或未呈现的运行作样本。

## 继续实现：R1 / M1 首批

- [x] 双窗口路径采集、按成功呈现发布、失败与关闭清理、代际与会话校验。
- [x] 容器内部、动态与静态树、工作台 WidgetTree，按帧登记键及采集预算。
- [x] 独立 ui-testing 定位、点击、聚焦、按键、语义动作、按帧等待；真实 DX12/Vulkan 语义探针和关闭采集的同口径基线。
- [x] 第 750 轮 [T1 虚拟滚动定位](../../docs/frame-observation.md#定位虚拟列表)：十万行 TreeView 在预算内定位、语义选择和回收，拒绝预加载误判、重名、遮挡、错误捕获和未处理事件。
- [ ] 后续：完整 CPU 分段开销、裁剪与变换、系统级滚动；R1 其余组件及 R0 跨平台验收未关闭。

## 继续实现：R1 / M2a

- [x] 绑定会话、窗口、成功序号、surface 和设备的像素票据；覆盖帧等待、失败、拒绝、取消和关闭。
- [x] Windows DX12 / Vulkan 双窗口真实读回、键盘注入与独立检查窗；历史帧仅返回边界候选。
- [x] 1,000 节点 TestApp 配对对照，连续 ID 查找与采集容量优化，见 [M2a](../../docs/frame-inspector.md)。

## 继续实现：R1 / M2b

- [x] H1 受限配置、单文件监听、去重和防抖、单槽版本交接；确定性测试覆盖 100 次变更和跨批乱序。
- [x] 进度条主题、间距和颜色预览；保持焦点、滑块值、窗口主题；错误保留最后有效版本，删除恢复默认。
- [x] Windows DX12 / Vulkan 双窗口文件保存、像素与成功帧版本校验，分别测量 50 次，见 [M2b](../../docs/live-reload.md)。
- [x] B4 首批：增加[发布体积比较](../../docs/component-lab-baseline.md#比较两次发布体积)，核对两次构建设置、初始阈值、PE 段和 DLL 导入。
- [x] 第 749 轮 [B4 五个程序](../../docs/component-lab-baseline.md#五个程序的链接检查)：Windows x64 MSVC 实建、可选 MAP、链接输入与功能、后端和嵌入证书策略，比较同版报告。已接入 Phase G，未在远端执行。
- [ ] `hello_window` 相对 M2a 增加 108,032 B，超出 65,536 B 初始阈值。第 749 轮重验两版 EXE、ZIP 和 PE，缺同版 MAP 与原始对象，需找回链接证据或做同版隔离对照。不拿当前 MAP 代替，不调整基线。

## 继续实现：R1 / M2c

- [x] [S1 Windows 首批](../../docs/custom-effects.md)：独立打包受信单文件 Slang，校验 DXIL / SPIR-V 四段包，提供中立加载、参数快照、占位和结构测试。
- [x] DX12 / Vulkan 真窗口验证同包 25% → 75%、多组参数、裁剪、平移、旋转、半透明、遮挡和 H1 双窗口颜色更新。输入来自 TestContext，仅记 T2。
- [x] [关闭效果的五个消费者](../../docs/custom-effects.md#关闭效果的消费者)复测通过，EXE 相对 M2b 增加 10–14 KiB；保留 M2b 的独立超限调查。
- [x] 第 801 轮 [S1 单目标代码](../../docs/custom-effects.md#固定后端与-metal)：保留默认 v1 双包，按目标直接生成 v2，加入中立装载、Metal 管线与绘制、错目标显式拒绝、B3 清单和[独立错目标探针](../../docs/custom-effects.md#错目标原生验证)。未用旧 v1 实测替新版本签收。
- [x] 第 802 轮[原生 MSL 冒烟用例](../../tests/renderer/metal/metal_effect_pixel_test.mm)登记至 macOS 矩阵；[Progress](../../scripts/dev/probe_progress.py)及 Windows H2 补单目标选择，启动参数、模拟报告及反例通过。最新冻结版 Python 257 通过、8 项需要真实工具链未跑。
- [x] 第 809 轮 S1：Slang 对 Progress 实际生成两个 MSL 阶段和反射，按这些原始输出回放打包器并独立逐字节复算，CGEF v2 为 3,144 B。不是 Apple 设备建管线或完整 CLI 验收。
- [x] 第 810–811 轮 S1：Windows Release 定向装载夹具与结构程序通过；Slang 直编 Progress 双包和三种单目标包，核对实际阶段与[四组体积](../../docs/shader-targets.md#从源直编的四组对照)。
- [x] 第 811 版独立 Windows 无窗消费者以公共接口加载 32 个真实包，核对 95 段、48 种图排列、173 个拒绝用例。未采用全工程或 GPU 口径。
- [x] 第 812 轮：[发布回滚](../../scripts/dev/shader_publication.py)处理 Windows 旧包或回执被读者占用，修复替换包失败后回执已切换的问题。实跑含工具链 429 项，32 个有效包逐字节不变。非断电事务。
- [ ] S1：按当前单目标包验证错目标前后恢复和双包窗口回归；macOS 原生编译、独立 Linux / macOS 像素、真实设备恢复仍待验。S1 ABI 未冻结。

## 继续实现：M3 Windows 首批

- [x] [H2 源码热更新](../../docs/live-effects.md)：单个受信入口、include 快照、外部编译、双后端预建、主题和程序共同提交，失败不推进成功版本。
- [x] 第 801–802 轮把[单目标 H2](../../docs/live-effects.md#macos-预览与双窗回归)接入监督器与双窗探针，在报告中区分打包请求和实际后端；Cocoa 五个检查共用安全退出。尚无新版原生结果。
- [x] 第 814 轮：[同版双窗对照](../../docs/live-effects.md#同版双窗对照)及目标不兼容时的预建拒绝用例已实现。核对最终 CGL1、程序包、回执、依赖与双窗确认帧。新增 15 个无设备 Python 测试通过。
- [x] 第 815–816 轮：Win32 探针先取独占测试锁，离线工具共用编译期限，队列与退出等待受同一总期限约束。版本查询失败不再写入回执。[语法回滚](../../tests/ci/live_effect_syntax.py)核对实际阶段错误来源、固定位置、r3 旧文件与 r5 恢复，单列编译器异常退出。模拟超时与包装层错误均不能出具有效矩阵。
- [x] 第 817 版八个程序四种目标实际打包 32 份，与 812 版逐字节一致，十组工具测试 57/57（含 H2 真实编译器两项）。复核四组 ZIP 和 104 个合成 Mach-O 嵌入反例；不代签 GPU 和窗口。
- [x] 第 832 版 B3 [有界读取](../../docs/shader-targets.md#离线检查的读取上限)：修复 831 四项 Metal 夹具内存错误，Metal 48/48。对照 817 的 32 个真实包，原始字节、阶段与 4 份阶段复用报告不变。Python 校验峰值中位数从 4,194,798 B 降到 44,940 B；非发行体积、工作集或 GPU 性能结果。
- [x] 第 836 版 H2：短读续读、按实际内容复用 include 解析、[计时保存逐次验证发布](../../docs/live-effects.md#同版双窗对照)。单轮未变输入 Python 分配峰值中位数，Progress 两文件 540,275 → 18,422 B、32 文件 556,121 → 30,737 B。无设备回归 698/704，跳过 6 项。不是保存耗时、进程工作集或发行体积。
- [x] 第 837 版 H2：两类拒绝都核对实际尝试的源与间距；错目标 r4 同时比对 r3 源码、预建拒绝确认与换回原目标前的发布。8 项漏检反例先失败，修复后 16 组共 700/706，另核验 360 次输入图变化和 14 组分块读取边界。
- [x] 第 837 版另用 Slang、DXC 和 spirv-val 实测 57/57，含上轮跳过的 4 个工具用例。双目标及三种单目标共 32 份程序和回执与第 817 版一致；H2 真实生产者另核 r6 / r7。故意写坏的 r4 四次均报 1:36 后异常退出 3221225477，隔离和恢复通过，不签收编译器稳定性。
- [x] 第 838 版 Windows Release 隔离定向 12/12：EffectFeed、配置、布局、控件、文件、时序、参数、拒绝与四项结构。不是完整架构、双窗或 GPU 实测。
- [ ] H2：实际运行同版双包与单目标各六步双窗回归及各 50 次保存；逐次核对 r6–r55 实际发布摘要，Slang 出错、设备预建失败和物理显示分别记录。
- [x] I2 在 Progress 示例展示显式标记的 UI 绘制序号、图元、层级、裁剪、变换及参数或间距来源。未标记不猜测。
- [x] DX12 和 Vulkan 均通过 T2 联合脚本、附加窗口切换、局部差异导出；每后端 50 次保存实测。
- [x] [未开启预览的体积与分配](../../docs/live-effects.md#未开启预览的体积与分配)复测；五个 EXE 增加 1–4 KiB，普通分配中位数未变。
- [x] 第 751 轮 [I2 动态 Grid 轨道检查](../../docs/frame-inspector.md#i2-grid-轨道检查)：同帧采样、共享轴与线名、双窗切换及冻结帧叠层；Windows Intel DX12 / Vulkan 各测两窗，另验[关闭采集的五程序链接](../../docs/component-lab-baseline.md#i2-grid-关闭时的五项对照)。
- [x] 第 774 轮 [I2 CSS Flex 检查](../../docs/frame-inspector.md#i2-css-flex-检查)实现与登记：使用正在执行的布局，主附窗按帧保存行、排序、外边距和间距，折叠重排释放旧子树的 Grid 与 Flex 配额。F6 查看子项，点击空白不冒充命中。
- [x] 第 782、784 轮 Grid 父级、兄弟间轨道和线名配额移交，以及只观察 Flex、绝对与固定定位折叠场景，修正后 Windows 定向回归通过。
- [x] 第 784、785 轮：第 775 版同版重编，Windows 主工程 UI 观察 8/8、开发工具 35/35（含 Grid 和 Flex 面板）通过。新边缘用例的 783 版定向回归另列。
- [x] 第 791 轮第 775 版 Windows 观察结构 5/5、独立头 2/2；[检查器](../../docs/frame-inspector.md#i2-css-flex-检查) DX12 / Vulkan 各三项，布局共 24 个目标像素。保留程序输入与硬件端到端的区别。
- [x] 第 792 轮 [关闭观察的 Progress 配对](../../docs/component-lab-baseline.md#关闭观察时的-progress-配对)实现；28 项 Progress 夹具与十项原基线测试通过。
- [x] 第 792 轮 [I2 Flex 关闭时五项体积与 MAP 对照](../../docs/component-lab-baseline.md#i2-flex-关闭时的五项对照)，五项 EXE 增量 0、0、512、2,048、0 B，直接导入相同。
- [x] 第 855 版 Windows 结构 353/356、独立头 154/154；三处误把完整头测试清单当作单一观察模块。第 857 版起检查实际登记及各自独立头测试的大小、直接包含和类型，保留 855 失败记录。三项在第 858 版隔离定向回归中通过。
- [x] 第 858 版 Windows 主工程 Release 从空目标目录复跑同版架构 356/356 和独立头 154/154。按最终构建图和实际执行记录核验全部 510 个程序；不代签后续版本。
- [ ] 未启用时原生性能对照。独立平台另验。
- [ ] 第 899 轮 [I2 绘制命令范围](../../docs/frame-inspector.md#i2-绘制命令范围)：实现九种命令局部矩形采集和 F6 叠层，新增投影、裁剪、主附窗及历史帧用例。已核对登记和静态边界。PaintSample 尺寸改变，须同版重编 UI、Devtools 和 Inspector 后实跑，另验原生预览、关闭时开销与体积。
- [ ] I2 其余布局类型和复杂变换、多效果、真实设备恢复与跨平台验证另验。Arch WSL2 已同步，因宿主提交额度不足主动中断编译，未执行测试。工具进度不代签 C1 Dock 等组件。

## M4 · 跨端预览与时间线

- [x] Linux X11 / Wayland 软件 Vulkan 的 H2 预览；[CG1 双窗会话](../../docs/preview-session.md)和 [H3 可变容器](../../docs/live-reload.md#h3-可变容器与状态)已覆盖 Windows 和 WSL2。WSLg 短会话退出与握手分开记账，不宣称延迟已经解决。
- [x] [I3 派发明细](../../docs/frame-inspector.md#派发明细与刷新请求)：双窗目标与冒泡、合成点击、视图、动作、滚动与拖选、无障碍。同窗同步刷新请求、嵌套墙钟、限额和冻结，独立成本对照。
- [x] [F7 未采样绘制](../../docs/frame-inspector.md#未采样绘制与等待区间)和 [CG1 双窗失败证据与重试](../../docs/preview-session.md#失败记录与重试)：检查点、连续等待折叠、同票据区域断言、显式重新授权及首跑隔离，四组 T2 已测。
- [x] [F8 渲染器六段 CPU 时间](../../docs/frame-inspector.md#f8-渲染器分段)：摘要和明细原位切换，按 A/B 窗口与票据的帧和版本逐段核验。
- [x] [异步刷新来源](../../docs/frame-inspector.md#异步刷新来源)与 [F9 UI 分段](../../docs/frame-inspector.md#f9-ui-分段)：六类回调、目标窗与回调次序、嵌套作用域隔离；四段 UI 墙钟与 F8 独立。
- [x] [换型、失焦与滑块恢复](../../docs/preview-session.md#两个登记场景复测)：带编辑器时只验树；恢复后只读 B 窗滑块中心带。两场景四组环境共 24 次，首跑及重试分开留证。
- [x] 第 835 轮 [无截图的热更新回退](../../docs/preview-session.md#无截图的热更新回退)：双窗 22 步、负对照第 11 步停止、脱敏记录及全新进程重试入口。5 个固定回执用例通过，26 份历史像素报告的重试准入与旧版一致。
- [x] 第 894 轮 [首错复核](../../scripts/dev/preview_rollback_evidence.py)和[同构建三次对照](../../tests/ci/preview_rollback_audit.py)：按命令逐项核对两个窗口，异常退出不覆盖先发生的断言错误。回退场景 13 项 Python 测试通过，26 份历史像素记录中 6 份仍只可按原场景重试。
- [x] 第 894 版 Windows 隔离 Release 21/21，含[真实命令处理与模拟双窗](../../tests/devtools/preview_rollback_test.cpp)：比较同尺度、B 窗模拟 200%，第 2–21 步走 C++ 处理，首尾设备查询与额外读回均须拒绝。仅 T1。
- [ ] 运行新场景正常、负对照及重试三个独立进程，核对原生双后端及各桌面结果。固定回执不代签。
- [x] [默认 SDK 无窗口消费者](../../docs/sdk-packaging.md#headless-frame-observation-consumer)：不链接 devtools / ui-testing；WSL2 单独安装目录、本地 Release 库、CMake 链接运行。Windows x64 在源码树外直接链接本地 `/MT` 库运行。工作区集成不等于正式归档验收。
- [x] [可选 SDK 工具组件](../../docs/sdk-packaging.md#optional-development-components)：基础与工具版分目录、分归档、分图。两端本地库实际消费，单项与组合案例分别运行，WSL2 两份前缀的默认 GUI 与观测程序各自字节相同。
- [x] [T3 / Win32 双窗系统 UIA](../../docs/preview-session.md#win32-系统无障碍实测)：修复初始窗口标题、无名根和虚拟子项宿主，DX12 / Vulkan 各两次独立系统 RangeValue 写入和 CG1 条件复核。
- [x] T3 / Win32 [应用菜单栏与加速键](../../docs/preview-session.md#win32-原生菜单实测)、[双窗 IMM32 坐标](../../docs/preview-session.md#win32-双窗输入法定位)：验证禁用、替换、清空、主子窗隔离，以及同一逻辑锚点缩放和共享输入上下文切换。真实中文输入、鼠标菜单操作另验。
- [ ] 更多场景的失败记录与回放；正式 SDK 干净归档的默认及可选消费、T3 其余用例、macOS 与物理 Linux 仍待验。程序输入不覆盖 T4 或 T5。

## R1 · C1 Dock（预览）

- [x] [可选组件、独立消费者和场景工厂](../../docs/dock.md)：三栏六页、横纵嵌套、栏内重排、跨栏、外缘、最小尺寸、焦点及键盘替代。
- [x] 预创建浮窗、候选校验、失败回滚、整组浮动、面板关闭确认、回主窗、双槽及版本化文件。文档与撤销历史留在应用层。
- [x] Win32 坐标转换与程序输入回停、语义及后端读回，TestApp 模拟 200% 和重建会话恢复。
- [x] 按 [C1 B 执行顺序](../../docs/superpowers/plans/2026-12-18-makepad-components.md#dock-执行顺序)实现 Win32、X11、Wayland、macOS 适配和能力报告，处理运行时缩放、拓扑变化、窗口复用、位置与尺寸恢复及全组回收。Wayland 不声明定位能力。
- [x] 同批补 T1 模拟拓扑变化、T2 分平台探针及结构守卫。Win32 双后端、X11 跨窗命中及 Wayland 命令回停分开验证；两条 Linux 路径为 WSL2 软件 Vulkan。
- [x] [系统事件探针](../../docs/dock.md#系统事件与窗口复用)：修正建窗首焦点和 X11 指针抓取。Win32 DX12 / Vulkan 激活、Esc、失焦取消、复用和原生关闭；私有 Xvfb 上 XTEST 跨窗回停。
- [x] [解锁后单屏回停](../../docs/dock.md#2026-12-21-系统探针记录)：两后端 T3 各三次跨窗通过；T2 Vulkan 三次通过、DX12 首次失败后两次通过，保留首次失败记录及新增命中诊断。不用关闭代替回停。
- [x] [回停命中与关闭检查](../../docs/dock.md#回停时的原生命中与关闭检查)：区分同一次命中与工作区位置，关闭进度检查避免同步重入。490、492 WSL2 压力和 493 Win32 启动恢复分别验收。
- [x] [Win32 单屏回停复验](../../docs/dock.md#回停时的原生命中与关闭检查)：第 458、460、483、491 轮找不到可用栏中心；第 731 轮解锁后已有和重建版本分别在 DX12、Vulkan 命中第三栏主窗并回停，恢复和撤销通过。T2，不代签异 DPI 或拔屏。
- [x] [手动观测入口](../../docs/dock.md#双屏手动观测)：分别报告显示拓扑、已有呈现帧、应用捕获与平台捕获、面板和撤销状态。日志 v2 拒绝误拼接不同会话；预检和手动观察都不自动判定物理验收。
- [x] 第 766–767 轮 [延迟定位实现](../../docs/dock.md#运行中恢复)和[手动日志 v3 离线计数](../../scripts/dev/dock_manual_placement.py)。新增窗口状态、待定位目标、活动窗口连续性；旧版十份报告原样复算。待办清除不是实际移动成功。
- [x] 第 770 轮旧版 TestApp 复现恢复遗漏，767a Windows 定向构建的 Dock 十项和四项结构 14/14。v3 [单屏预检](../../docs/dock.md#双屏手动观测) DX12、Vulkan 各验默认与离屏文件启动，共 4/4。
- [x] 第 777 轮 Windows 第 773 版主工程 Dock 10/10、Studio 13/13，含[恢复后补定位](../../tests/dock/deferred_placement_test.cpp)和跨组回归。
- [x] 第 794 轮 [Dock 日志 v3 过渡计数](../../scripts/dev/dock_manual_transitions.py)：同窗增减缩放分相邻与未呈现间隙，显示器减少区分拖动且捕获、仅捕获、空闲和未知，三种非普通状态分别核对还原。32 项 Python 通过，14 份旧摘要不变。不是双屏或实体输入签收。
- [x] 第 835 轮 [同源捕获与预览清理](../../scripts/dev/dock_manual_recovery.py)：减少后按连续有效源窗区分当次、延后、平台未知、接管、中断和待定。46 项 Dock Python 通过，14 份默认摘要不变。仅离线观测，真实拓扑变化与输入另验。
- [x] 第 892 轮 [同一次面板往返](../../docs/dock.md#同一次面板往返)：schema 3 按原主窗、同一浮窗和工作区代次关联双向缩放、两端预览、撤销及回停后的窗口和订阅数。同数拓扑改变、预览消失后重获不再误算清理。55 项 Dock 夹具、46,656 条合成序列和 14 份历史摘要复查，不替代实物。
- [x] 第 795 轮 [浮窗四态恢复探针](../../docs/dock.md#浮窗四态恢复探针)实现与登记。X11 分开单轴保护与双轴确认，客户区尺寸改由 X 服务器读取，最小化另核 ICCCM 和映射状态。Win32、Cocoa 也核对自有浮窗。AppKit 自动探针返回主循环后判定结果，不让提前退出代替验证。
- [x] 第 797 轮用 796 冻结版 Win32 Release 验证 Dock 12 项、结构 5 项和[双后端四态](../../docs/dock.md#浮窗四态恢复探针) 8 个独立进程。普通状态立即恢复，最小化、最大化、全屏等还原后恢复，均保持原窗、5+1 标签和文档撤销；仅本机单屏。
- [x] 第 797 版加 Win32 最小化和最大化还原矩形核对，重载前后及保持期逐次读取同窗原始值。不是依据当前可见外框推测。
- [x] 第 813 轮：[四态串行检查器](../../scripts/dev/check_dock_placement.py)与 6 个夹具。第 799 版 Win32 单屏 DX12、Vulkan 另验主窗或最小化浮窗提前关闭，4/4 均按预期退出 4。
- [x] 第 816 轮补验第 799 版 [Win32 窗口四态](../../docs/dock.md#浮窗四态恢复探针)：同版完整 8/8，最小化、最大化均确认还原矩形未提前改变。检查器补启动前摘要、严格 UTF-8 与完整行尾，超时阶段只作诊断。
- [ ] 有窗口管理器的 X11 和 macOS Metal 四态恢复、实体拔屏和跨屏仍须分开验收。
- [ ] macOS 原机编译、Metal 往返与启动恢复探针；不能用其他后端代替。
- [ ] **环境就绪即测**：按 [Dock 矩阵](../../docs/dock.md#dock-验收矩阵)分别记录各桌面 T3、真实读屏、T4 双向异 DPI 拖放和静置/拖动中拔屏。缺证据保持预览，R5 复核。

## R1 · V1 与 C2 DataGrid（预览）

- [x] 独立 V1：定高算术、稀疏 Fenwick 累计偏移、可见范围和尺寸变化前后的锚点。与线性扫描对照。
- [x] [C2 A](../../docs/data-grid.md)：生成式百万行千列、冻结、行高列宽、列重排、矩形选区、首尾导航、业务键排序和过滤。可切换单轴重叠复用与整块读取。
- [x] 第 873、875 轮 [DataGrid 键盘操作](../../docs/data-grid.md#运行与操作)和稳定焦点语义：S 排序、W/H 调宽高、M 移列，保留筛选、选区业务键和原有鼠标操作。Windows 隔离 Release 表格与结构 15/15，含失焦、捕获、预编辑、末端、冻结边界、200% 模拟缩放和临时账本。
- [x] T1 版本、取消与重复键；T2 程序输入、语义及选点读回，分别记录硬件与软件 Vulkan。未验证 macOS 与触控实机。
- [x] **C2 B 会话编辑预览**：真实文件异步分页、迟到结果、局部刷新和模板，按业务键锁定活动格的编辑与 IME 事件、异步提交和冲突、撤销重做、只读与 TSV。文件本身只读。
- [x] C2 B Linux 补测：WSL2 隔离副本，11 个表格测试通过，X11 和 Wayland 均验证账本与生成式复用，软件 Vulkan 不作硬件结论。
- [x] [C2 / C4 / C5 剪贴板回调](../../docs/data-grid.md#剪贴板回调与编辑会话)：表格草稿、日期双栏、查找框与账本 TSV 在重入换目标后不再应用旧操作。
- [x] [B4 重入与图表分页复查](../../docs/studio.md#剪贴板重入与图表分页的链接成本)：去除跨组件保留的线程局部指针，11 项 Windows PE 重链及 map 核对通过。

## R1 · C4 日期选择器与工作台

- [x] [C4 独立预览](../../docs/dates.md)：CivilDate、公历 400 年对照、跨时区值不漂移、单选与区间，中英文原文纠错、禁用策略、快捷范围、键盘和焦点恢复。
- [x] 日期输入和月历自动化，Windows DX12 / Vulkan、WSL2 X11 / Wayland 软件 Vulkan 桌面探针。主窗与动态子窗共享 Tab 顺序并验证焦点隔离。
- [x] [R1 组合工作台预览](../../docs/ledger-workbench.md)：独立宿主组合 Dock、DataGrid 与日期筛选。只提交已确认区间，拒绝迟到页。跨栏、异步提交时回停、还原布局后保留查询、选区和会话历史。单项消费者互不引入，空窗不带三项。
- [x] 第 876 轮 [R1 按键路由](../../tests/ledger_workbench/routing_test.cpp)回归：日期主窗与浮动账本隔离，S / M 不占用 Dock 的 Ctrl+Enter、Ctrl+M。筛选后排序、列移动和回停保留业务键。Windows 隔离 Release 43/43，含上一轮 15 项；不重复累计。
- [x] 第 889 轮 [账本日期与 IME 路由](../../docs/ledger-workbench.md)：起止输入框保留 Ctrl+Enter 给 Dock；安装新树后以当前窗口焦点同步。结束日期连续输入与组合提交均保留原草稿。日期框和单元格双向切换，迟到删除和组合文本不侵入新字段，后续提交照常。使用 TestApp 事件。
- [x] 宿主切换和缩放回归：按窗口排空迟到预编辑，修正跨栏后错用相邻标签焦点。Linux 逻辑键、布局重载和扫描码已补测；macOS 功能键已有修改和测试代码，未在 Mac 编译。
- [x] [独立 SDK 消费与 B1](../../docs/sdk-packaging.md#workspace-component-measurements)：Viewport、DataGrid、Dock、日期与组合；Windows /MD 和 WSL2 host-coupled 四种安装子集逐份解包、CTest、链接输入、直接依赖及体积对照，日历布局移除编辑器引用。
- [x] [B4 本地 SDK 比较](../../docs/sdk-packaging.md#comparing-sdk-matrices)：同功能消费者比较程序、节与导入，SDK 归档、解包另算。新增导入或超初期预算触发评审，不能替代同口径发行基线。
- [ ] 原生 Mac 手动运行 Phase J 的 `verify_optional_sdk` 及各平台正式归档验证。只在干净提交上验收，不把工作区的 SDK 子集视为正式发布包。
- [ ] 缺设备项仍单列，C1 B / C2 B / C4 不按模拟输入签收系统级验收。

## R2 · 内容与交互

- [x] [C3 图表预览](../../docs/charts.md)：百万点全量对照、尖峰与断线、原始拾取、折线/柱状/面积/散点、可交互多序列。行情 OHLC / K 线、定时追加、概览选区联动、五行明细与静帧不重传。
- [x] 第 892 轮 [键盘查阅原值](../../docs/charts.md#键盘查阅原始样本)：原版 Windows 隔离 Release 61/61，含图表 16 项、Studio 17 项、长缺口与视口裁剪、行情和 Studio 焦点交接。两种链接映射格式拒绝键盘对象的合成用例已跑，实链和读屏另验。
- [x] 第 893 轮 [按需链接行情](../../docs/sdk-packaging.md#optional-market-linkage)：Windows 隔离 Release 63/63，另验旧、新两组图表库及三份相同调用源码，6/6。普通曲线及笔记 EXE 各减少 5,120 B，混合行情测试程序增 512 B，静态库增 19,400 B，三个程序直接依赖分别相同。不推及全量 SDK 或其他系统。
- [x] 第 897 轮 [行情概览键盘选区](../../docs/charts.md#键盘调整行情选区)：Tab 聚焦概览，方向键平移、缩放，Home 恢复全景。Windows 隔离 Release 8/8，含 200% 下双向联动、追加、焦点、组合输入与缓存；合成链接夹具通过。完整图表套件、普通消费者实链、真人读屏及其他桌面另验。
- [x] [C5 与 P2 预览](../../docs/markdown.md)：单份源码、增量块与物理行、可见投影、编辑与撤销、文件字节往返、万块对照和四条桌面路径的中文插入 / 撤销计时。
- [x] [B2 模型预检](../../docs/size-experiments.md)：在 Windows 隔离副本核实 Release、MAP 基线、O1、Gw 和 LTO 五组编译 / 链接参数、EXE 体积和运行正确性。
- [x] [C5 表格行列与补测](../../docs/markdown.md#表格编辑的范围)：单元格导航、整列或行事务、双栏内容和五步撤销；Windows / WSL2 各两条窗口路径。
- [x] [内容 SDK](../../docs/sdk-packaging.md#content-component-measurements)：Windows 和 WSL2 各八个本地安装子集、56 项 CTest，图表布局示例移除事件和浮点格式化对象。仅对照给定消费者，不代表归档缩小。
- [x] [C3 重绘成本](../../docs/charts.md#追加与重绘成本)：六种负载、双端 12 对独立进程、四样本边缘混色对照和四条呈现路径；静态与历史区间不增加上传，视口变化仍请求全图。
- [x] [C3 边缘覆盖与分页](../../docs/charts.md#边缘覆盖与分页存储)：逐像素参考、同几何四组分配计数、六种无窗负载复测；全景追加两端各 12/12 对 CPU 重绘 P50 降低。
- [x] [无窗成本配对工具](../../docs/charts.md#无窗成本配对工具)：核对负载、逐对统计与零基线，同步复核已有 72 对记录。
- [x] [C3 / P5 原生传输首测](../../docs/charts.md#原生窗口的图像上传核对)：静帧、强制重传、历史追加及其重传、全景追加，四条路径共 600 个计时帧。另验证 [DX12 紧密像素存储转交](../../docs/dx12-backend.md#implemented-capabilities)，未减少 GPU 上传量。另有[三轮 11 项 PE 体积对照](../../docs/studio.md#图像快照与长表编辑的链接成本)。
- [x] [R2 联合工作台](../../docs/studio.md#笔记与信号同帧压力)：Ctrl+8 并排使用真实百万点图表和万块笔记。无追加 / 历史 / 全景下同帧编辑、撤销、语义与增量上传请求检查，单列 UI 构建时间。
- [x] [C5 围栏首批](../../docs/markdown.md#代码围栏高亮)：C++、JSON 双投影和跨行注释恢复。沿用字形覆盖缓存，[前景按簇取色](../../docs/renderer-planning.md#rich-text-foregrounds)，独立校验改标签前后两栏关键字、邻近对照区和撤销像素。
- [x] [B2 桌面实测](../../docs/size-experiments.md)：Windows 归档、Linux 段回收、独立符号与五组参数对照；首帧或交互退化的候选不改默认 Release。
- [x] [C5 表格布局和对齐](../../docs/markdown.md#表格列宽与对齐)：显示字宽、滚动复用、跨格选区、格内输入及列标记编辑；四条路径对照右对齐、左对齐和撤销的真实读回像素。
- [x] [C5 查找替换](../../docs/markdown.md#查找替换)：双向回绕、字段 IME 与文档历史隔离、万块整批替换、Studio 路由与四条窗口路径的 8 帧语义和字节往返。
- [x] [C5 矩形多格](../../docs/markdown.md#矩形多格选择与粘贴)：双栏有向选区、TSV 写入与整批撤销；像素探针找到并修复 [Vulkan 选区和光标漏绘](../../docs/renderer-planning.md#vulkan-text-selections-and-carets)及完全裁剪误计。
- [x] [C5 / P2 万行表格](../../docs/markdown.md#表格列宽与对齐)：保留全量模式，文件示例按需测列宽，冷布局 29,998 → 15 格、静态 0 格；访问最宽列后与全量对照。
- [x] [C5 / P2 表格正文单行修改](../../docs/markdown.md#长表正文的单行增量解析)：万行、十万行与重扫对照；两端各 8 对进程记录替换与撤销。
- [x] [C5 列表与引用续写](../../docs/markdown.md#列表与引用续写)：预览 Enter、空项退出、退格退层、序号和任务状态，万项对拍与双栏六帧回放；不声称完成多行嵌套结构。
- [x] [C5 多行列表与引用](../../docs/markdown.md#多行列表与引用)：有向跨行缩进、引用、任务反转、三步撤销；Studio 浮窗与日期保留单测，四条桌面路径八帧回放。
- [x] [C5 / P2 超宽行首批](../../docs/markdown.md#超宽行窗口)：3,840 B 字素窗口、普通表格降级边界、IME 上下文和命中重定位；六帧回放、每端 120 个独立进程的中文首用对照，不采用全局预画。
- [x] [B2 模型复测](../../docs/size-experiments.md#万块增量模型复测)核验九个编译单元，五组均跑正确性及进程计时；[B4](../../docs/studio.md#markdown-多行编辑与超宽行)同图对照 11 项，只有 Markdown 和 Studio 增长。
- [x] [C5 / B1 无窗实链](../../docs/sdk-packaging.md#content-component-measurements)：两个无窗程序均只取 6 个 Markdown 模型对象；Windows /MT 与 Arch WSL2 默认 Release，不算正式分发。
- [x] [C5 / Wayland](../../docs/markdown.md#超宽行窗口)：字素遮挡、跨格配对保护，text-input-v3 上下文 4,000 B 出口、NUL 和反向选区。独立合成器 9 组验证，非物理 IME。
- [x] [C5 剪贴板重入](../../docs/markdown.md#剪贴板回调与编辑目标)：正文与表格复核版本、实时焦点、预编辑和有向选区，不剪切或粘贴到回调更换后的目标。 另测查找框在相同内容重设、Markdown / PDF 面板同步关闭且尚未重绘时取消传输。
- [x] [C5 / P2 长字素导航](../../docs/markdown.md#长字素的跳转与回访)：借用原文的共享正向步进、稀疏跨界簇、按版本失效、两端五组跳转各 8 对，另复核 [B1 无窗归档](../../docs/sdk-packaging.md#content-component-measurements)及 [B4 11 个 PE](../../docs/studio.md#字素导航的链接成本)。
- [x] [C3 原生配对工具](../../docs/charts.md#原生传输的前后版配对)：校验 30 帧原始记录，Win32 每次进程前后检查会话与供电。锁屏拒绝已实测，未生成性能结论。
- [x] [C5 / P2 失效后定位计时](../../docs/markdown.md#修改后的首次跳转)：行首插入、撤销后分别跳至远端，核验新旧字节和前后落点。WSL2 稀疏跳转 P95 未稳定改善。
- [x] [C5 / P2 长表正文结构](../../docs/markdown.md#长表插行删行与撤销)：插删行及跨行修改局部复核，17,963 组双向差分。两端各 8 对进程，分开记录单行替换与结构编辑；四模式配对工具核对原始分位。
- [x] [C5 / P2 自适应页重排](../../docs/markdown.md#编辑后的可见行重排)：万行单页对拍，纯源码页保留列宽、取消预编辑恢复宽度。四条 T2 路径各 10 帧，累计同一呈现之前的全部布局，十万行中部编辑各重投影 1 行。另验 [B4](../../docs/studio.md#长表结构编辑的链接成本)。
- [x] [C5 / P2 整列与大范围事务](../../docs/markdown.md#整列与大范围事务)：整列和批量替换原文/结果各限 16 MiB，矩形 1 MiB / 4,096 格，按序检查字素、保留对齐后的有向选区。7,200 组列编辑对拍，两端各 8 对进程，四条路径 18 帧回放，另核对 [11 个 PE](../../docs/studio.md#长表结构编辑的链接成本)。
- [x] [C5 / P2 短前缀与共享步进](../../docs/markdown.md#短前缀编辑与冷启动)：分别测冷跳、回访、插入及撤销后选择，按两版合法接缝平移稀疏记录。两端各 8 对，另核对无窗归档和 11 个 Release PE。
- [x] [C3 / P5 可选分条](../../docs/charts.md#全景曲线的分条上传)：重传、透明边缘、分数缩放、驱逐后恢复，四条路径逐像素对照；另做每端 12 对成功帧传输比较，默认关闭。
- [x] [C3 / C5 Studio 组合](../../docs/studio.md#分条上传与同帧校验)：笔记编辑与追加四模式，64 个独立进程逐帧对账；仅布局的中断帧不刷新图表缓存年龄。另复核 [B4 默认链接成本](../../docs/studio.md#分条上传的链接成本)。
- [x] [P5 DX12 快照](../../docs/charts.md#dx12-快照所有权配对)：解锁桌面图像组 11/11，包含孤立帧弹窗。旧程序工作量漂移被拒；同版仅改变快照复制方式，三个负载各 12 对，分开报告准备阶段与整帧。
- [x] [B2 SVG 解锁复测](../../docs/size-experiments.md#windows-解锁后完整样本)：位图 / SVG × DX12 / Vulkan，240 次启动、48,000 帧稳态、24 张读回。Vulkan SVG 两项触发评审，不改默认构建。
- [x] [C5 / P2 含编辑的长行跳转](../../docs/markdown.md#含编辑的长行跳转)：块解析复用行索引、合法停点直接选择。两端各 8 对，另复核[无窗归档](../../docs/sdk-packaging.md#content-component-measurements)与 [B4 分条隔离和 11 个程序](../../docs/studio.md#长行编辑的链接成本)。
- [x] [C5 / P2 首次移动与退格](../../docs/markdown.md#跳转后首次移动与退格)：已测区域指示符冷选及独立退格，保留严格早于接缝的索引；另列未改善的样本。
- [x] [C5 跨段代码围栏](../../docs/markdown.md#跨段代码围栏)：万块双栏逐帧包裹、解包、跨栏历史与全文恢复；Studio 用 Ctrl+Shift+G，Dock 仍以 Ctrl+Shift+M 移页。
- [x] [C5 / P2 首次中文绘制对照](../../docs/markdown.md#首次中文绘制与编辑总耗时)：两端 4 组各 30 对，WSL2 首次中文显著改善，预画及后测六项中位数反升，未作为性能门槛。
- [x] [C5 万块文件往返](../../docs/markdown.md#万块文档文件往返)：11 帧多语反选、跨段围栏、切栏、撤销、另存、拒绝覆盖及重开，每帧比对完整解析。TestApp 与四条 T2 路径通过。
- [x] [C5 标签与地址编辑](../../docs/markdown.md#链接与图片编辑)：两种快捷键、相邻标记和跨行拖选、浮窗回停，窗口回放分别 10、12 帧。已复核 [11 项 PE](../../docs/studio.md#链接与图片编辑的成本)和[两端无窗消费者](../../docs/sdk-packaging.md#content-component-measurements)。
- [x] [C5 多行标题和段落](../../docs/markdown.md#多行标题和段落)：六级标题、选区、边缘换行与退格、Studio 跨窗撤销。29,400 组全量对照、六条 T2 路径各 8 帧及[分包对照](../../docs/studio.md#多行标题的链接成本)。两个无窗 ELF 曾额外拉入换行辅助函数，拆分后恢复第 248 轮原哈希。
- [x] 第 733 轮 [C5 行内组合格式](../../docs/markdown.md#行内组合格式)：10,800 组双向回放、空光标保护、Studio 浮动笔记与回停撤销。修复[装饰线漏绘](../../docs/renderer-planning.md#rich-text-strokes)。Windows 双后端各 18 帧、7 次像素对照；[11 项 PE 及两项无窗实链](../../docs/studio.md#行内组合格式的链接成本)复核。
- [x] 第 734 轮 [C5 跨行组合格式](../../docs/markdown.md#跨行组合格式)：17,420 组回放，双栏选区、Studio 浮窗换组、保护区拒绝及单次历史。Windows 两后端各核对跨行 8 帧和独立文件往返 11 帧；[11 项 PE 和无窗链接](../../docs/studio.md#跨行组合格式的链接成本)复核。
- [x] 第 735 轮 [C5 粗体与斜体字形](../../docs/markdown.md#粗体与斜体字形)：正文、标题和表格共用字形度量，Win32 两后端分别核对四种字形，另复测第 734 轮保留程序，解锁后 DX12 在原上限内完成 30 轮采样和 18 帧重排。
- [x] 第 735 轮 [B4 共享测量的链接成本](../../docs/studio.md#粗体与斜体字形的链接成本)：原位填列版相对本轮初版 11 项均减少 1,024–1,536 B；相对上轮净增 512–12,800 B。
- [x] 第 736 轮 [C5 矩形多格格式化](../../docs/markdown.md#矩形多格格式化)：跨表头反向选择、空格保留、按样式补齐或移除、原子撤销重做、2,880 组回放及 Studio 窗口转移。Windows 两后端分别两次 15 帧呈现、7 帧删除线读回。[11 项 PE 和两项无窗实链](../../docs/studio.md#矩形格式化的链接成本)复核。
- [x] 第 737 轮 [C5 预览按可见字素编辑](../../docs/markdown.md#预览按可见字素编辑)：水平移动、删除、输入和剪贴板、列表安全换行、表格对齐行保护。Windows 四套 534 项、两后端各两次 27 帧回放和 [B4 实链](../../docs/studio.md#可见字素编辑的链接成本)通过。
- [x] 第 738 轮 [C5 富文本换行](../../docs/markdown.md#富文本换行)：单行格式和链接拆分、反向选区、列表续写及一次撤销。10,584 组完整解析对照、Windows 四套 538 项、两后端各两次 23 帧回放及 [B4 实链](../../docs/studio.md#富文本换行的链接成本)通过。
- [x] 第 739 轮 [C5 跨行富文本换行](../../docs/markdown.md#跨行富文本换行)：保留首末行各自的标记和地址，跨行换行一次撤销，反向选区、输入法、浮窗与回停。23,328 组完整解析对照，Windows 四套 542 项、两后端各两次 13 帧呈现和 [B4 实链](../../docs/studio.md#跨行富文本换行的链接成本)通过。
- [x] 第 739 轮补验 Arch WSL2 当前版 Markdown / Studio 86 项、WSLg X11 / Wayland 软件 Vulkan 第 733–739 轮场景与文件往返。[第 738 轮](linux-738.md)和[第 739 轮两项无窗 ELF](../../docs/sdk-packaging.md#content-component-measurements)已验。
- [x] 第 740 轮 [C5 自动化成对回放](../../docs/markdown.md#成对运行桌面回放)：Win32 DX12 / Vulkan、WSLg 软件 Vulkan X11 / Wayland 各运行一对，核对设备、事件、局部像素、二进制和文件结果。Windows 与 WSL2 各 21 项 Python 测试。
- [x] 第 741 轮 [C5 跨行富文本输入与删除](../../docs/markdown.md#跨行富文本输入与删除)：保留首行结构和首末格式、链接地址，相同标记可合并，整次操作一次撤销。44,064 组完整解析对照，Windows 四套 546 项，DX12 / Vulkan 各两次 14 帧任务回放、文件往返及 [B4 实链](../../docs/studio.md#跨行富文本输入与删除的链接成本)通过。
- [ ] 第 741 轮 Windows / WSL2 各 21 项 Python 测试通过。宿主可提交内存稳定后，补验最终版 Arch WSL2 Markdown / Studio、WSLg 两种协议软件 Vulkan 和两项无窗 ELF，不抵扣独立 Linux 实机。
- [x] 第 742 轮 [C5 阿拉伯文跨样式连写](../../docs/markdown.md#阿拉伯文跨样式连写)：原生上下文、不可分簇、附标、前导 ZWJ、预览选区与候选框。Windows 四套 548 项，UI / 渲染器文字筛选 40 项，Python 28 项，DX12 / Vulkan 回放与 [B4 实链](../../docs/studio.md#阿拉伯文连写的链接成本)复核。
- [x] 第 742 轮 [C5 交替样式成本](../../docs/markdown.md#交替样式绘制成本)：缓存命中不复制整段。两种文字的先测项静态重画分别 29/30 对下降。另测 Windows 第 221 → 742 轮四组[超宽行](../../docs/markdown.md#首次中文绘制与编辑总耗时)，预画后有升有降，不改默认值。
- [ ] 第 742 轮 WSL2 未通过冷启动预检。待宿主提交额度稳定后同步最终源文件，补验 Markdown / Studio、文字测量与字素、Python 夹具、WSLg 成对回放、无窗 ELF 及 Linux 本地盘预画对照。保留第 741 轮验证缺口。
- [x] 第 743 轮 [B2 Windows 六组链接实验](../../docs/size-experiments.md#windows-桌面链接与外置符号)：14 个目标显式开 REF / ICF 均与默认 Release 归一化后同字节，外置 PDB 验 18 个公共名称。DX12 / Vulkan 逐组验首帧、图像读回和 Studio 注入；未改默认构建。
- [x] 第 744 轮 [B2 Windows 全图参数预检](../../docs/size-experiments.md#windows-全图编译参数)：完成独立源码、命令与有序链接输入核查，区分配置和实建。四组配置各验 C++ 1,579、C 11 条；显式 C 依赖使 PlutoVG 链接位置与第 743 轮不同。
- [x] 第 744 轮 [B2 Windows 桌面实建](../../docs/size-experiments.md#windows-桌面实建)：同序 Release 对照 `/O1`。两组各验 1,577 个 COFF、14 个原始 EXE 和 14 次诊断重链。Studio 减少 469,504 B，单文件 ZIP 减少 203,787 B。另用三对象模型核对 LTCG 进度与 MAP 合成归属。
- [x] 第 744 轮 B2 Windows `/O2 /Gw`：同序 Release 与候选各核对 14 项实物，Studio EXE 少 42,496 B、单文件 ZIP 少 16,526 B。与 `/O1` 收益分开计算。
- [x] 第 745 轮 [C5 四种连写文字](../../docs/markdown.md#四种连写文字与硬换行)：叙利亚文、N’Ko、曼达文和阿德拉姆文跨字重与斜体保留上下文。双栏编辑 32 组、预览选区 64 次。加上阿拉伯文，Windows 原生字形图集 15 组、DX12 和 Vulkan 帧读回各 15 组。
- [x] 第 745 轮 [C5 硬换行与逻辑列](../../docs/renderer-planning.md#cursive-scripts-and-hard-breaks)：38,416 组字素对拍，CR、LF、CRLF 与连接符隔离，TextModel 按字素纵移、完整替换后校正光标。[输入法删除与提交](../../docs/ime-composition.md)之间保留原字节插入点。
- [x] 第 745 轮 [B1 无窗链接和 PE 对齐](../../docs/sdk-packaging.md#grapheme-walk-and-pe-alignment)：合并首字符和后续步进。Markdown、Notebook 分别保留 9、21 个成员，相比第 742 轮 EXE 为 +0、−512 B；两者代码节虚拟大小实际均增加 176 B。
- [x] 第 746 轮 [B4 桌面重链](../../docs/studio.md#双向视觉布局的链接成本)：与第 742 轮 `b4-final` 对照 11 份 PE、导入与 22 份 MAP。第 745 轮未冻结独立桌面实物，只报告合计增量。
- [x] 第 746 轮 Windows Markdown 文件回放：DX12 / Vulkan 各两次成对通过。另留 DX12 首次焦点或组合态不符的失败记录，不据此认定偶发问题已修好。
- [x] 第 747 轮 B2 补测 `/Gw` 的 14 次诊断重链，核对原件、日志、MAP 和单次链接器峰值。前三组共 42 项。
- [x] 第 788 轮 B2 [Windows 代码节按区间分账](../../docs/size-experiments.md#windows-代码节按区间分账)。同一批三组各 14 件 PE 与 MAP 离线复核，分开直接对象与无入口、合并、歧义等区间，不估算相邻符号间字节。
- [x] 第 861–862 轮 Windows B2 [显式外部构建盘](../../docs/size-experiments.md#windows-全图编译参数)：保留默认目录和空目录限制；外部盘重新冻结四组输入，实际生成并核对 6,512 条编译命令。每张配置图仅 10 个目标，不能当作完整实建。
- [x] 第 862–863 轮 B2 [Windows 四组同版实建](../../docs/size-experiments.md#windows-四组同版实建)，含 `/GL` + `/LTCG`。56 个 EXE、56 次独立诊断重链、峰值和代码节区间核对通过。保留初次解析 LTO 数据行失败的记录。未改默认 Release。
- [x] 第 864 轮 [B2 分时复验](../../scripts/ci/studio_msvc_recheck.py)：要求预先保存的实建报告摘要，重查原图和原件，独立暂存 4 × 14 个 EXE；窗口前后复查会话、电源和 EXE 摘要。Windows 离线与实际原件复验通过，未运行 GUI。
- [ ] B2 在上述四组原件上验 DX12 / Vulkan 的图像、Studio 场景与同轮配对性能。
- [x] 第 866–867 轮 B2 [Windows 优化版的外置符号与源码行](../../docs/size-experiments.md#windows-优化版的外置符号与源码行)：独立 `/Z7` 编译，1,614 个 COFF、28 次重链。EXE 与 PDB 分开归档、解包，14 个缺 PDB 对照均失败，恢复 18/18 个入口的函数名和源码行。未改变普通 Release。
- [x] 第 869 轮 B2 [无窗 Dock 受控异常](../../docs/size-experiments.md#无窗-dock-受控异常)：实际展开 6 个本模块返回地址，私有 PDB 还原 4 个指定调用点，含优化器拆分回调和第二次绘制。未对生产应用触发异常。
- [ ] B2 选定最终发行产物后，按产物身份复核符号、完整资源与独立干净环境分发，不复用其他 EXE 的 PDB。
- [x] 第 746 轮 [C3 / C5 隐式双向重排](../../docs/renderer-planning.md#implicit-bidirectional-layout)：段落先定级、软换行后重排，数字保持次序；共用字形、链接、插入点、分段选区和装饰线坐标。[Markdown 双栏和表格](../../docs/markdown.md#双向文字的绘制与选择)按原 UTF-8 偏移回放。
- [x] 第 746 轮 [B1 附标与无窗成本](../../docs/sdk-packaging.md#bidi-and-headless-links)：希伯来附标新增后两项初版 EXE 各 +512 B，区间表版恢复第 745 轮体积。三桌面 SDK 归档夹具均含 Unicode 许可，不代表已正式分发。
- [x] 第 748 轮 [C3 / C5 配对括号与原生镜像](../../docs/renderer-planning.md#paired-brackets-and-mirroring)：区分配对与仅镜像符号，按段落计算字形方向。Windows Intel DX12 / Vulkan 各 6 组读回与正确参考无差异，保留左右括号各自的错误对照。
- [x] 第 748 轮 [方向嵌入、覆盖与隔离](../../docs/renderer-planning.md#directional-controls-and-isolates)：Unicode 15.1 逐标量 861,948 项和固定基向字素投影 91,592 项分别通过。验证控制符单列、零宽、编辑与恢复。不改默认 LTR，不用 L2 语料代替原生字形和物理输入。
- [x] 第 748 轮 [DirectWrite 回退分配](../../docs/native-text.md#directwrite-fallback-allocation-cost)：消除逐片段分配整段缓冲区，5,120 字形样本普通 C++ 累计请求从 193,925,551 B 降至 4,862,383 B，并对照字形和偏移。连续制表符重置不再反复回扫。
- [x] 第 748 轮 [编辑边界](../../tests/ui/text_bidi_controls_test.cpp)与链接复核：19⁴ = 130,321 组字素对照、零宽控制符不独占软折行、Markdown 控制符与肤色符可分开编辑。[11 个 PE](../../docs/studio.md#双向视觉布局的链接成本)较第 746 轮 +15,360–16,896 B，[无窗两项](../../docs/sdk-packaging.md#bidi-and-headless-links)各 +512 B。
- [x] 第 752 轮 [C3 / C5 共享视觉停点](../../docs/renderer-planning.md#caret-affinity-and-visual-movement)：方向交界与软折行的双亲和定位、按视觉顺序跨行步进、空行和 CRLF、选区外缘。Windows 两项渲染器与两项 UI 回归通过。
- [x] 第 752 轮 [Markdown 双栏与表格](../../docs/markdown.md#双亲和光标与视觉左右键)和 [Studio 图表焦点](../../tests/studio/stream_rtl_focus_test.cpp)：Windows Release 326 项结构、136 项独立头、85 项 Markdown 和 13 项 Studio 全过。与共享文字四项合计 564 个不同测试程序。
- [x] 第 752 轮冻结版 [Windows 11 个桌面程序](../../docs/studio.md#双向视觉布局的链接成本)与[两项无窗链接](../../docs/sdk-packaging.md#bidi-and-headless-links)对照第 748 轮：八项不变，日期 +512 B，Markdown 和 Studio 各 +15 KiB；两项无窗同大小、同归一化哈希。
- [ ] 第 752 轮 Arch WSL2 定向输入已另存，待资源允许时复核、同步及实测；后续版本须另立清单，不用新版替代旧版实测。
- [x] 第 753 轮 [通用输入框视觉导航](../../docs/native-text.md#visual-arrows-in-text-inputs)：主窗和动态副窗验证左右键、Shift、软折行、硬换行、选区、拖选、候选框与按窗绑定，含[失效绑定](../../tests/ui/text_window_binding_lifetime_test.cpp)和[剪贴板重入](../../tests/ui/text_clipboard_reentrant_test.cpp)。Windows Release 定向 31 项 UI、10 项文字结构通过。
- [x] 第 754 轮补测第 753 轮：隔离副本逐字节核对 8,137 项，Release 重编 9 项定向结构测试通过，包括此前旧二进制返回 136 的 [UI 源码守卫](../../tests/architecture/ui_source_structure_test.cpp)。不累计为 50 个不同程序。
- [ ] 第 753 轮接入后另测 B4 11 个桌面程序、两项无窗与 Arch WSL2 定向版本；仍需完整结构及独立头矩阵。物理 IME 与真实双屏不是 TestApp 的验收范围。
- [x] 第 754 轮 C3 / C5 [超宽行上下文](../../docs/markdown.md#超宽行的方向上下文)：64 KiB 以内物理行借用整段定级，3,840 B 窗口内整形。[渲染器](../../tests/renderer/text_bidi_window_test.cpp)与结构、独立头定向 Release 13 项通过，包含确定性后端和 DirectWrite 镜像。
- [x] 第 754 轮的[双栏拖选与撤销](../../tests/markdown/wide_bidi_workspace_test.cpp)已在 759c Windows 主工程回归；不是第 754 轮的原始程序。
- [x] 第 755 轮 C3 / C5 [超宽行预编辑](../../docs/markdown.md#超宽行预编辑)实现和登记：借用未被替换的片外字节，字形、选区、分句和两种框共用[草稿布局](../../docs/ime-composition.md#composition-layout-snapshot)。核对两份源码清单、466 个 SDK 头及包含闭包、53 项 Python 夹具。未计入 C++ 验收。
- [x] 第 759 轮在新源码上补测第 755 轮[分段定级](../../tests/renderer/text_bidi_display_test.cpp)、[共享布局](../../tests/ui/text_composition_layout_test.cpp)、文字与绘制回归。Windows 定向 Release，另用 Unicode 15.1 原始语料通过 861,948 项标量 L2 和 91,592 项字素投影。不是第 755 轮旧副本或系统 ICU 对照。
- [x] 第 759 轮 C3 / C5 [跨片视觉左右键](../../docs/markdown.md#跨片视觉左右键)实现与登记：≤64 KiB 的方向索引、同一字节的双亲和、Shift 往返、选区折叠、相邻行和巨型字素接缝。[索引](../../tests/renderer/text_bidi_navigation_test.cpp)、[窗口](../../tests/markdown/wide_navigation_test.cpp)、结构和独立头定向通过。
- [x] Windows 主工程 Release 的 759c 版 `tests/markdown wide_` 10/10，含[双栏预编辑](../../tests/markdown/wide_bidi_composition_test.cpp)、[跨片反选](../../tests/markdown/wide_preedit_context_test.cpp)、[跨片键盘](../../tests/markdown/wide_bidi_navigation_workspace_test.cpp)、[指针与切栏](../../tests/markdown/wide_bidi_seam_workspace_test.cpp)；不含后续跨行预编辑与新增的非法停点回归。
- [x] 第 760 轮 C3 / C5 [Core Text 方向分段](../../docs/native-text.md#core-text-directional-items)实现与登记。整段按共享奇偶分片，固定方向片不重算，控制符与制表位在同一逻辑行组装；[投影用例](../../tests/renderer/text_coretext_items_test.cpp)和[架构守卫](../../tests/architecture/ownership/text_coretext_direction_structure_test.cpp)独立于 macOS SDK。
- [ ] 第 760 轮在原生 macOS 构建并运行[方向和字形](../../tests/renderer/text_coretext_direction_test.cpp)、窗口与镜像、普通排版与栅格回归；核对真实字体回退与非单调簇，不以可移植投影或旧 Apple 栅格数据替代。
- [x] 第 760 轮 [跨行预编辑](../../docs/markdown.md#超宽行预编辑)实现与登记：原文窗口按合并后保留的两端重新定级，不扫描中间删除行、不扩展 surrounding_text。
- [x] 第 772 轮主工程 762 Windows Release [双栏跨行预编辑](../../tests/markdown/wide_preedit_join_workspace_test.cpp)通过，覆盖首尾行与拼接后各自 64 KiB 限制、跨 CRLF 的双向替换、候选框、提交与撤销。旧 759c 不包含此测试。
- [x] 第 762 轮 [字素内停点及超限投影](../../tests/markdown/wide_bidi_stop_workspace_test.cpp)、[短行、空行预编辑](../../tests/markdown/preedit_break_workspace_test.cpp)在定向诊断中复现并修复；后者另查预览标签与表格内的草稿仍独立。诊断重链不作为新副本整体验收。
- [x] 第 772 轮主工程 762 版 Markdown 92/93，包括新增字素停点和短行预编辑。复现并修正[富文本草稿起点与候选框断言](../../tests/markdown/rich_font_workspace_test.cpp)，定向重链 1/1；未更改生产 IME 行为。
- [x] 第 777 轮修正后 Windows 第 773 版主工程 Markdown 全部 93 项通过。双栏、富文本光标、预编辑、表格及撤销无失败。
- [x] 第 858 版 C3 / C5 对应的 Windows 全量结构与独立头共 510 项通过。
- [x] 第 864 轮 [Windows B4](../../docs/studio.md#补充区连写与图表标签的链接成本)：对照第 850 和 862 版原图，核验 11 项桌面程序及三项探针；按同版对象重放归档，另建并实跑[两种无窗消费者](../../docs/sdk-packaging.md#bidi-and-headless-links)，两版 4/4，均只直接导入 kernel32.dll。
- [x] 第 865 轮 [Notebook 归档边界](../../scripts/ci/sdk_consumer_content.py)：拒绝单独引入的图表标签绘制成员，保留绘图消费者正例。复核四份实链 MAP、两个受控反例、Windows 定向结构 6/6；21 组 Python 917 通过、6 跳过。
- [ ] 上述版本的 Arch WSL2 与独立平台、干净 SDK 另验；不外推到第 753 版单项接入成本。
- [x] 第 856–858 轮 C3 / C5 [图表标签](../../docs/charts.md#图例和悬停标题)、[前置符与连写选区](../../docs/markdown.md#四种连写文字与硬换行)：第 858 版 Windows 隔离 Release 144/144，含图表 15、Markdown 94、成本探针 1 与 UI、渲染及结构定向 34。原文名称与显示片段分离，编号保持从左到右。
- [x] 第 858 版 [DirectWrite 实际字体](../../docs/native-text.md#syriac-supplement-on-windows) U+0860：三档 CPU 图集及三项拒绝、原五种文字 15 组通过。常规与合成粗体对照同文件 HarfBuzz，目标字形各 588/588；含段首 ZWJ。不是整词等价。
- [x] 第 862 版 Windows 定向 Release 25/25，U+0860 的 ZWJ 与双 ZWNJ [真实字体对照](../../tests/renderer/text_syriac_controls.cpp)各三档均复用正确的图集项。新[五格像素判定](../../tests/renderer/renderer_text_cursive_pixels.cpp)的合成正反例通过；窗口程序已编译，并拒绝两种错误参数。
- [ ] 本地解锁桌面上按[真实字体窗口入口](../../docs/native-text.md#directwrite-collection-selection)分别跑 DX12 和 Vulkan 默认组与 U+0860 五格对照。核对适配器、非软件、无回退和每档的掩码与 RGBA 差异，不抵扣物理设备签收。
- [x] 第 872 轮 C3 / C5 [普通叙利亚字母与补充区混排](../../docs/native-text.md#syriac-supplement-on-windows)：修正相邻双向连写字母的词中形和 RTL 含 ZWJ 字素内的独立簇放置。两字重 × 三档缩放 × 12 对实词（含连字和叠标）通过。原两字重各 588/588 个目标字形，整串字形多重集各 477 → 555/619，常规字重严格位置 327 → 408/619。
- [x] 第 874 轮 C3 / C5 [Alaph 的五种字形](../../docs/native-text.md#syriac-supplement-on-windows)。Windows 真实字体 90 组通过。原 619 项整串多重集 555 → 571，常规字重严格位置 408 → 424，原通过项无回退。独立扩展语料 794 词内两字重 Alaph 位置各 1,143/1,143。Markdown、图表、文本与结构合计 149/149。
- [ ] 第 900–902 轮 [独立连接控制符的原点](../../docs/native-text.md#joining-control-origins)：限定 DirectWrite 当前字体空格占位符的横向偏移，新增簇范围、实际笔位、默认及显式 LTR / RTL 边界测试。旧记录离线推演可解释 60/92；余 32 均在首尾含 ZWNJ。待在新机复测 C++、本地字体双字重三档、原 619 例与双向边界分组，保留上版实测值。
- [ ] C3 / C5 继续核对 48 个簇或字形差异、55 个总进距差异和 92 个控制符横向偏移差异。[第 901 轮离线对照](../../docs/native-text.md#dotted-circles-and-abbreviation-stretching)：孤立附标 18 例须分开验证段首标志和方向；U+070F 伸展 30 例按 19 / 7 / 4 三组核实分段、字形归属和坐标。不替换字形或丢掉真实控制符。其他复杂文字、真实 IME、独立 Linux 和原生 Metal 另验。第 748 轮的 HarfBuzz、Core Text 及 ELF / Mach-O 链接成本单独补验。R0、R1 的平台、独立安装消费及正式测量缺口分别验收。

## R3 · 文档与地图

- [x] [Q1 / P3 首批](../../docs/resources.md)：共用可见优先的队列、抢占与取消、读入/解码/常驻/上传预算、失效重传；真实文件和瓦片消费。关停先通知阻塞加载器再回收线程。
- [x] [Q1 / P3 续画](../../docs/resources.md#上传进度与重绘回调)：布局重试不触发上传续画，实际上传有进度才延后通知当前窗口。受控 32 次重试从 33 降到 1 次，零授权交给宿主调度。
- [x] [C6 PDF 单页预览](../../docs/pdf.md)：可选动态 PDFium、本地合成 300 页、首屏、首末跳页、缩放、旋转、切文件、过期结果与缓存回归。许可和文件盘点不表示可再分发。
- [x] [C7 地图离线预览](../../docs/maps.md)：程序 XYZ 和可信 PNG 目录、Web Mercator、跨反经线拾取、画面复用、模拟超时/断网和迟到结果。
- [x] [B3 首批](../../docs/resource-manifest.md)：区分清点和获准打包，核对文件长度、哈希、目标、许可与回退，PE 直接导入和 mcpp 链接输入检查。
- [x] 第 806 轮 B3 [跨包阶段复用试验](../../docs/shader-targets.md#跨包阶段复用试验)：七份真实 v1 和两套对应 v2，九种组合对照，逐个解压还原，另以独立实现重建试验 ZIP 核对摘要。只有 S5 两个顶点阶段满足条件，S3 两包不受益。不改变发行格式，不计作 EXE 或安装体积缩小。
- [x] 第 811 轮 B3 [Metal v2 试验](../../docs/shader-targets.md#从源直编的四组对照)：按真实逐阶段选项和回执、程序标签及精确字节判定。七包基线 ZIP 7,017 B、带索引全量 7,066 B、复用 6,704 B，仅 S5 顶点满足。八个合成 Mach-O 拒绝 104 个实际外置阶段泄漏反例，不代替真实链接。
- [x] [C6 连续阅读首批](../../docs/pdf.md#连续阅读)：锚页与相对偏移、滚轮和拖动跨页、首末页及旋转缩放、可见页优先与每帧一张上传。300 页样本对照两页与三页同帧读回。
- [x] [C6 跨页搜索](../../docs/pdf.md#跨页搜索与高亮)：单行查找框、正反向回绕、八页一批、换源取消、错误与无文字分列，真实 PDFium 查到第 300 页再回绕首页。
- [x] [C6 命中高亮](../../docs/pdf.md#跨页搜索与高亮)：可选文字范围几何、用户旋转、放大后自动移至命中处、无几何仍定位到页；读回首页的原图、标记和清除结果。
- [x] [C6 文字选择与复制](../../docs/pdf.md#文字选择与复制)：真实文字框反向拖选和清除，跨页复制、无权限、裁剪、旋转、迟交与隐藏用 TestApp 验证，不写操作系统剪贴板。
- [x] [C6 书签目录](../../docs/pdf.md#书签目录)：有界先序、按需加载、4,096 行虚拟树、键鼠跳本地目标、外部项不执行。独立三页 PDF 探针读回绿、红页。
- [x] [C6 外部链接确认](../../docs/pdf.md#外部链接确认)：异步注解命中、保守 HTTPS 过滤、完整地址显示和二次确认。TestApp 验证调用次数；真实窗口只验证提示和取消，不启动浏览器。
- [x] [C6 / P3 缩略图](../../docs/pdf.md#缩略图侧栏)：主次画面共享预算、键鼠跳页、独立低分辨率栅格、重试、换源与迟交；四条路径均验同帧三色读回、独立槽和静帧零上传。
- [x] [C7 本地离线包](../../docs/maps.md#本地-xyz-归档)：受限 ZIP32 XYZ、读时 CRC、取消与并发，反经线两侧多级窗口读回；归档另作 B3 清点，缺图不联网。
- [x] [C7 归档工具](../../scripts/dev/pack_map.py)：已授权目录按数字顺序打包，失败不发布部分文件，不覆盖旧文件。独立验证双层校验和、署名及与窗口样本逐字节一致。
- [x] [C7 / B1 可选归档包](../../docs/maps.md#归档按需链接)：基础地图与 Studio 不再传递 ZIP 对象。已复核同功能 PE / ELF、对象隔离、Linux 定义符号及四条窗口路径。 [B4 本地 Windows 重链接](../../docs/studio.md#2026-12-22--可选地图归档复核)另验 11 项程序，仅地图示例保留 ZIP 读取器。
- [x] [C7 离线 MVT v2 子集](../../docs/maps.md#本地矢量瓦片)：可选 maps-vector，属性、缩放和顺序样式，合成日夜样本、带孔和覆盖读回，独立的解析与绘制预算。
- [x] [Q1 / C7 固定快照到期](../../docs/resources.md#快照到期)：计时重入、移窗、失败项、暂停、迟到像素、父子占位和刷新授权均有定向测试。
- [x] [Q1 / B1 Windows 到期成本](../../docs/resources.md#到期功能的链接成本)：三个 PE 各做原对象重建、单独归档、拒绝非零期限对照。仅归档收益为零；不发布缺失到期语义的变体。
- [x] [C7 授权 HTTP 入口](../../docs/maps.md#授权-http-瓦片)：独立 maps-http；明文仅回环测试、公开网络仅显式 HTTPS 前缀和缓存许可，默认不预取。未向公共服务请求数据。
- [x] [C6 / C5 文本剪贴板](../../docs/pdf.md#独立剪贴板验证)：七个编辑入口显式挂接，私有 X11 上第二个客户端核对选区复制、未选中和清除。另核对 [Windows 11 项体积](../../docs/studio.md#按需接入文本剪贴板)。
- [x] [Q1 私有任务组退役](../../docs/resources.md#任务记录回收)：64 次提交后立即销毁的取消历史从 64 条降至 0，覆盖图像池、PDF、账本读写和 glTF 旧窗关闭时切源。普通组仍保留查询历史。
- [x] [C7 高频漫游](../../docs/maps.md#离线漫游压力)：同池 65,536 步，Win32 和 Arch WSL2 各 4,096 批，逐批核对 8 MiB 预算和进程水位，销毁后任务与组记录均为 0。
- [x] [C6 / C7 久置回访](../../docs/maps.md#长时间回访)：修复渲染器已淘汰而 CPU 池误报就绪导致的空白地图。重传走原预算，不重复加载，另核对 [11 项 PE](../../docs/studio.md#任务退役与纹理回访的链接成本)。
- [x] 第 878、880 轮 [PDF 逐框选字及跨页复制](../../docs/pdf.md#键盘选字)、[地图可见要素循环](../../docs/maps.md#键盘浏览与选择)及 [Studio 跨窗回停](../../tests/studio/field_selection_test.cpp)。Windows 隔离 Release 64/64，含前一轮 49 项；真实 PDFium 样本首八页 3,803 字节与独立读取一致。窗口、200% 缩放、输入及剪贴板为 TestApp。
- [x] 第 889 轮 [PDF 空白点击后的连续扩选](../../tests/pdf/selection_keyboard_tasks_test.cpp)、纹理待传和换页中的键盘选字、[地图拖动取消及选框裁剪](../../tests/maps/map_keyboard_test.cpp)通过组合回归。真实 PDFium 再验 300 页样本，不含系统剪贴板。
- [ ] 第 731 轮 WSL2 在宿主提交额度充足时补跑 Release 十套（async、resources、maps、pdf、scene3d、data_grid、ledger_workbench、studio、architecture、header_cleanliness），对照 Windows 552 项。先前中间版 65 项不替代最终回归。
- [ ] C6 Windows / macOS 系统剪贴板、Wayland 原生选区与外部打开服务实测，C7 获准 HTTPS 服务与证书实测、长时间 GPU / 系统压力及与其他面板并发、外部提供器正式分发仍待完成。

## R4 · 音视频与 3D

- [x] [C8 样本和解码预览](../../docs/media.md)：离线 WAV、AVI 及独立解析校验，Windows MF 双流、跳转、取消与端点，增量 PCM16 波形。原点 AVI 实测少 2 ms，按时间戳报告。
- [x] [C8-A](../../docs/media.md)：MediaSession、受限队列、PTS 空洞补静音、XAudio2 真端点、视频纹理、波形、拖动与键盘、无障碍操作。Windows 静音输出逐次等待 100 次定位、完整 6 秒顺播、100 次开关，DX12 / Vulkan 最小化、恢复和原生关闭。修正[零尺寸导致窗口退出](../../docs/frame-readiness.md)。
- [x] [C8-B 时间码](../../docs/media.md#30-分钟连续时间码)：Windows 无窗口 30 分钟连续播放，45,000 个不同视频帧，MF / XAudio2 默认端点静音。不是物理声画同步。
- [x] [C8-B 本地倍速、字幕和全屏](../../docs/media.md#倍速字幕和全屏)：XAudio2 变调倍速、限量 UTF-8 SRT、按源绑定、全屏控件。Win32 双后端真实解码和 WSLg 两路径合成静帧，字幕像素与全屏往返通过；另验 [Wayland 配置](../../docs/frame-readiness.md#wayland-configure-and-idle-views)和 [B4 解析器隔离](../../docs/media.md#可选解析器的链接成本)。
- [x] [C8-B Linux 本地适配](../../docs/media.md#linux-本地播放)：独立 AVI 1.0 DIB/PCM、libsndfile、PulseAudio，Arch WSL2 验证 WAV / FLAC / AVI、100 次定位、倍速、字幕、全屏、Studio 隐藏恢复和客户端/输出欠载分账。私有 Xvfb 带声窗口通过；WSLg 桌面时有停顿，不能算独立 Linux 验收。
- [x] [C8-B 手动重开默认输出](../../docs/media.md#重新打开输出)：Win32 和 WSL2 真实输出各验证播放和暂停中替换，失败重试保留原解码器；另有拒绝连接、设备失效与暂停中增益失败用例。未自动迁移、不代替热拔。
- [x] [C8 / P4 按变化刷新](../../docs/media.md#按变化刷新)：独立示例和 Studio 共用一次性计时器；在私有 X11 三次同流程由 132 帧减至 64 帧。单列上传和 UI 呈现计数，不推断 GPU 吞吐量。
- [x] [C8-B 定向输出](../../docs/media.md#指定音频输出)：两端设备快照、按 ID 选择、失败不回退、D 键与底栏操作。默认端点与具名端点各实测，宿主各只有一个可见设备。
- [x] [C8-B Linux 离线和虚拟设备](../../docs/media.md#linux-离线与虚拟输出回归)：独立服务 A → B → 移除 B → 拒绝重试 → A 恢复，另查服务端去向、关闭释放。仅本地执行，已接入 CI。
- [x] [B4 可选枚举](../../docs/media.md#设备选择的链接成本)：Windows 十个非播放器不保留选择入口；Linux 拆出 media-pulse-devices，默认 Studio ELF −8,808 B。
- [x] [C8-B 设备通知与列表刷新](../../docs/media.md#设备变化通知)：先订阅后枚举，暂停也可刷新；Windows / Linux 实测订阅与注销，私有 PulseAudio 实测移除、同 ID 恢复与断服。Windows 没有观察到实体插拔。
- [x] 第 818–819 轮 [C8-B Motion JPEG AVI 代码与参考样本](../../docs/media.md#motion-jpeg-avi)：可选读取器、按需解码、DIB 兼容、播放器与 Studio 的 Linux 接入。独立解码核对 150 张 JPEG；原始 DIB 常规和长样本字节不变。新增离线、PulseAudio 与窗口探针，不按源码或独立解码签收项目播放器。
- [x] 第 818 版 Windows Release 隔离构建 15/15，通过 DIB、MJPG 变长帧与 PCM、100 次定位、无声视频会话播放、结构和独立头。额外保留 EOI 的截断样本漏报，不将第 818 版用作最终证据。
- [x] 第 820 版 C8-B MJPG：Windows MSVC Release 定向 16/16（含四个 MJPG 测试、原 DIB、会话、合成像素判据与结构）。额外运行原文件、缺 EOI、保留 EOI 但删扫描数据三例，退出 0 / 1 / 1；修复第 818 版漏报。非完整成员或设备验证。
- [x] 第 820 版完整 `tests/media_mjpeg` 成员 Windows Release 4/4，核对 223 个对象和四个程序各 220 个链接输入。
- [ ] Linux PulseAudio 实测暂停、100 次定位、顺播及 X11 / Wayland 窗口和 Studio 隐藏恢复。B4 按同工具链核对 ELF 链接输入和体积，默认 DIB 读取器不引入渲染器。未覆盖的压缩格式仍单列。
- [x] 第 821–822 版 [C8-B macOS 代码与探针](../../docs/media.md#macos-本地播放)：音频文件解码、输出回调与源时钟、按 UID 路由与监听、播放器和 Studio、只读离线 CI、授权会话、Metal 双视频和字幕全屏、长播入口。只记录实现，不视为原机通过。
- [x] 第 823 版 B4 [macOS 直接导入检查](../../docs/media.md#macos-直接导入核对)与 7 项合成测试；未用合成文件签收真实程序。
- [x] 第 824 版 Windows Release 完整 `tests/media_render` 3/3、隔离回归 22/22。分块时钟和真实欠载分开处理，3 秒超时只计运行中的积压。全屏字幕探针单独扩大读回上限，不代签 6K / 8K 实际窗口。
- [x] 第 825 版 B4 [Darwin 显式输入](../../docs/media.md#macos-release-显式链接输入)入口、响应文件和对象归属规则、Phase H 手动作业与夹具。媒体、Studio、Metal 夹具 335/336，Linux 专属项跳过 1。尚无原生 Darwin 报告。
- [ ] Apple SDK 原生构建和离线 12 项、真实 Core Audio 三轨各 100 次定位、倍率、重开及设备切换、两种视频与字幕的原生窗口、Studio 隐藏恢复、长播、四个实际 Mach-O 直接导入、链接输入和体积。Linux / Windows 改动的公共探针须各自复验。
- [x] 第 826 版 C8-B [授权分段 WAV](../../docs/media.md#授权分段音频)：宿主授权回调、定长分段拉取、按需定位、取消和撤销。Windows Release 完整 `tests/media_range` 3/3；内存来源、假输出，不是实际网络或音频设备。
- [x] 第 826 版 Windows Release 隔离 26/26，含授权分段、Darwin 入口和 Metal 载荷的结构及独立头回归；不替代完整架构和跨平台验收。
- [x] 第 828 版 [授权 HTTP 音频](../../docs/media.md#授权-http-音频)代码、可选 WinHTTP / libcurl 后端、无网规则和私有回环验收入口。媒体、Studio、Metal 共 350/351 项 Python 夹具通过，跳过 Linux 专属 1，不含实际 HTTP。
- [x] 第 829 版 [授权分段 AVI](../../docs/media.md#授权分段-avi)实现：AVI 读取器内部区分本地扫描与远程尾表，开流只读头部与索引，交付前复核真实包头，视频和 WAV 共用授权、取消和单窗口上限。三个 C++ 行为测试已登记，不能按 Python 夹具签收。
- [x] 第 830 版 [授权 HTTP 视频](../../docs/media.md#授权-http-视频)实现与独立测试服务：音视频 MIME 分离，共享两平台传输。Python 通过本机回环核对 WAV / AVI 共 17 个 GET，只验证服务端与样本，不能代替 C++。
- [x] 第 831 版 [四成员复验入口](../../docs/media.md#一次验证四个分段读取成员)与手动工作流登记。10 项驱动正反例、826 真实日志解析和 832 媒体 Python 69/69。未触发托管构建。
- [x] 第 833 版 [分段读取依赖隔离](../../docs/media.md#分段读取的直接依赖)实现与夹具：默认消费的对象归属、PE / ELF / Mach-O 直接依赖；新增四成员 `--audit-imports`。9 组 Python 427/428，跳过 Linux 专属 1。补长 PCM 包连续读取与定位、失败复核和撤销的 C++ 回归代码。
- [x] 第 832 / 833 版长 PCM 包同测量源实测，Windows Release：逐一核对 251 片、80,320 个采样，媒体窗口从 296 降到 3，传输 16,141,608 → 160,668 B。仅此固定样本的内存回调，不含头和索引，不外推网络吞吐或设备时延。
- [ ] B4 其余平台与默认消费程序需分别核对实际构建、依赖和符号。第 835 / 838 版九个 Windows PE 仅覆盖分段测试程序。
- [x] 第 834 版 [显式挂起和恢复](../../docs/media.md#显式挂起和恢复)代码和测试入口：可取消的工作线程挂起、释放输出和待播画面、同源同位恢复、独立播放器 B 键、两种播放意图、分段读取阻塞与撤销、显式授权静音端点探针。九组 Python 427/428，跳过 Linux 专属 1。历史 773 / 775 的两组五个 PE 和链接图已用新规则重验，不当作新版编译结果。
- [x] 第 835 版 [首次打开快速反转](../../src/media/session_worker.cpp)：不能定位的解码器在第 834 版原生复现，修后同一测试源通过。Windows Release 定向 54/54，含会话挂起、输出、倍率、播放意图与竞态、媒体结构和头、预览与 Dock 结构；不等于播放器 TestApp 或设备实测。
- [x] 第 835 版 Windows MSVC Release，原 `tests/media_range_avi` 3/3，实测分段索引跨窗口、长 PCM 251 片只读 3 个窗口、定位与失败重试、撤销和本地 150 对 DIB / PCM。三个程序的直接依赖均仅 KERNEL32。不是网络或设备实测。
- [x] 第 835 版四成员 Windows Release 9/9，WinHTTP 实际 AVI 8 次、WAV 9 次私有回环；六个非 HTTP 程序仅直接依赖 KERNEL32，三个 HTTP 程序另引入 WinHTTP，各有与实现对应的 10 个导入符号。分段会话阻塞、撤销、挂起使用内存传输与假输出。
- [x] 第 838 版修复[四成员检查器](../../scripts/ci/media_range_smoke.py)漏判单程序流式输出：旧版拒绝真实 AVI 日志；修复后按启动行、标记、成功行的连续顺序通过，保留多程序相反顺序检查。原 835 四份日志逐一核对。16 组 Python 701/707，跳过 6 项。
- [x] 第 838 版 Windows Release 从空 target 实跑四成员入口，9/9，WinHTTP 私有回环 9 + 8 次 GET。九个程序与 835 的直接依赖、字节数和 .text 相同，完整文件摘要均不同；不签收可复现构建、SDK 体积或外部 HTTPS。
- [x] 第 839–840 版 [授权分段 Motion JPEG](../../docs/media.md#授权分段-motion-jpeg)：可选回调和 HTTP 两个独立包、跨窗重试、损坏和撤销测试，检查器 `--mjpeg` 扩展至 6 成员 12 程序。Python 媒体 86/86，16 组共 707/713，跳过 6。Python 独立客户端对私有服务验 11 次 GET，不是项目原生传输或解码。
- [x] 第 841 版 [保存位置打开](../../docs/media.md#重新授权后从保存位置打开)代码及回归入口。空别名和负目标同步拒绝，时长与可定位性异步确认，不自动授权或播放。受控失败时的操作竞争与旧授权的撤销单列验证。
- [x] 第 842 版 [MJPG 回环会话](../../tests/media_http_mjpeg/session.hpp)接入：保留前 11 次解码器请求，新增 8 次验证同位打开、挂起、撤销和重批。Python 媒体 87/87，16 组共 708/714，另六项跳过。假输出按声道折算采样帧。
- [x] 第 843 版 [先定位再重连](../../src/media/stream.cpp)。Windows 原成员，旧撤销用例在线和离线三次均失败；仅替换 reposition 后同一程序源码三次均通过。核对 18 个链接对象和编译命令。模拟端点，不是物理拔插。
- [x] 第 843 版 [禁止同名路径替换已接受源](../../src/media/session_worker.cpp)。841 原成员中定位拒绝和旧解码器退出竞争两个程序均三次复现。844 Windows Release 定向 63/63，含同测试源、11 项会话、两类本地 AVI、媒体结构及独立头；不是完整架构矩阵。
- [x] 第 844 版原成员 [分段 WAVE](../../tests/media_range/range_session_test.cpp) 3/3，撤销后换新授权并直接打开 6 秒位置。固定内存样本先开再定位为 3 读 / 131,116 B，直接打开为 2 读 / 65,580 B，含 44 B 头。计的是回调字节，不是网络或真实设备延迟。
- [x] B4 [AVI 文件流隔离](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#高级能力的依赖隔离)：838 版与只换 4 个 AVI 生产文件的版本同跑 Windows Release 9/9、两回环 17 次 GET。三个纯分段 AVI 程序各减 3,584–4,608 B，含本地入口的减 512 B，五个 WAV 的大小和代码段摘要不变。直接导入未变；不是安装包降幅。
- [x] 第 844 版 Windows Release 六成员 12/12，三个私有回环 9 + 8 + 19 次 WinHTTP GET；含 150 对 MJPG 与 PCM、100 次定位、11 + 8 请求和重新授权，8 个非 HTTP / 4 个 HTTP 直接导入核对。11 项会话测试源与 841 同源，3 个重点程序另各跑 5 次。
- [x] 第 844 轮 B4 本地 AVI 计量：838 → 文件流隔离版打开普通 new +1 次 / +16 B，顺播、定位请求量不变。交错 40 轮 / 侧，耗时分布有重叠，不认定为间接调用的净成本。
- [x] 第 844 轮 B4 静图叶包隔离试验：只调整四份清单，原 MJPG 三程序通过，19 次 GET，PE 各减 40,448–42,496 B、少 196 个链接输入；未改默认依赖。
- [x] 第 845 版 [AVI 文件缓冲](../../src/media/avi/local_file.cpp)内嵌于不可移动的本地解码器，保留分段隔离。Windows Release 定向 63/63。三版各 60 轮，本地打开从隔离版的 34 次 / 16,848 B 降到 32 次 / 16,712 B，播读和定位分配量、样本摘要一致。
- [x] 第 846 版 [静图解码](../../src/renderer/image_decode_stb.cpp)关闭私有错误字符串，保留公开状态。相同测试输入的两侧各 9/9，六个定向程序各减 7,168–7,680 B；不修改第三方源码。
- [x] 第 847 版 Windows Release 原六成员 12/12、36 次回环 GET，编译命令归一化根目录后与 844 相同。5 个 WAV 的 .text 摘要不变，4 个 DIB 程序 0 至 −1,024 B，3 个 MJPG 程序 −7,168 至 −7,680 B。剩余 PNG 诊断字串在实际输入中仅见于 PlutoVG 对象。不是 SDK 安装包收益。
- [x] 第 847 版[图片与视频联合解码](../../docs/media.md#图片与视频联合解码)原成员 1/1，另跑 3 次，核对 223 个链接输入。第 848 版 Python 媒体 88/88，16 组 709/715，另 6 项跳过；Windows 定向 65/69，Phase G 增至 159 行导致 4 个打包结构守卫拒绝，不能签收该版工作流。
- [x] 第 849 版 [检查器](../../scripts/ci/media_range_smoke.py)独立开关 `--images`，Phase G 回到 150 行，四项原守卫不变。Windows Release 定向 69/69；16 组 Python 710/716，另 6 项跳过，媒体 89/89。7 份旧真实日志逐一复验，42 个错配全部拒绝。Phase G / H 云端工作流执行另验。
- [x] 第 849 版 Windows Release 从空 target 实跑 `--mjpeg --images --loopback --audit-imports`，分段 12/12、联合 1/1，WinHTTP 回环 36 次 GET。导入报告仍为分段 12 个；7 组编译数据库归一化根目录后与 847 一致，13 个 .text 摘要一致。不是外部服务或物理设备证据。
- [x] 第 847 版 Windows Release 复测静图叶包：仅四份清单不同。3 个纯 MJPG 程序 3/3、私有回环 19 次 GET，各少 196 个链接对象，分别减 40,448 / 40,960 / 41,984 B。联合消费 1/1、另独立 3 次，两侧同为 223 个对象、439,296 B，仅 2 个对象改变归属。三端 SDK 脚本计算的依赖顺序分别多 1 个库，其余相对次序一致。默认图不变。
- [x] 第 850 版补齐 Phase G 两张固定归档表、Studio / SVG / Lab / 预览和 B2 两种对象归属，[独立发布消费者](../../docs/sdk-packaging.md#installed-image-consumers)接入 Windows、Linux 和 macOS。原图及隔离候选用 mcpp 实际配置 Windows 十个程序，源清单和系统库一致，只有两源换归属；Studio 各 1,578 个输入。仅配置，不是体积实测。
- [x] 第 849 版原图与四清单候选的 Windows Release `/MD` 渲染库子集，经 ZIP 迁移后分别 3/3，再独立重跑 18 次。第 850 版复核六个外部定义、链接顺序和 map，实物混库的重复实现被拒绝。三个 EXE 逐项等大，库合计 +15,122 B；不同路径，不能全归因于拆包。Windows 定向 81/81，Python 877/883（6 跳过）。
- [x] 第 850 版原图及隔离候选实建 Windows Release `/MT` 静库，第 851 版用 Phase G 原始库入口单独消费迁移后的渲染库子集。两侧各 3/3，静图、混合 GIF、仅 GIF 各为 175,616 / 182,784 / 140,800 B，仅直接导入 kernel32.dll。库合计 +15,794 B，不作为完整发行包增量。
- [x] 第 851 版修复 Linux SDK 在无 pacman 时的版本采集，Debian/Ubuntu 用 dpkg-query 查 amd64 开发包，保留 Arch 表结构。macOS 临时目录夹具先解析真实路径。21 组 Python 882/888（6 跳过），SDK 126/126；Windows 再编译并运行发布、SDK 与体积相关结构测试 18/18。包管理器为模拟输出，需独立原机复核。
- [x] 第 852–853 轮 [Windows Release 桌面实建与顺序对照](../../docs/size-experiments.md)：两图各 14 个程序、1,611 个不同对象，28 个原件均通过同序重链。Studio、SVG 分别为 3,450,880 / 2,545,152 B，两边等大。DataGrid −512 B、Studio 探针 +512 B；用候选对象恢复原顺序后两项差值同时消失，不是代码缩小。Windows 定向结构 18/18，Python 899/905（6 跳过）。
- [x] 第 852–853 轮 [Windows 本地全组件 SDK 同前缀消费](../../docs/sdk-packaging.md#windows-full-install-measurements)：两图分别从空目录构建 /MD 33 / 34 个静库、双示例；21 个可选组件同时启用。两图各验原存储和 DEFLATE-9 解包，各链接 32 个消费者、通过 31 项 CTest。候选未减少任何消费程序大小，压缩包增加 2,322 B。压缩本身只减少约 82.44% 下载字节，不改变发行默认。
- [ ] 正式切换静图叶包前，核对干净提交的完整三端 SDK、原始发布包、单份外部符号与静态链接顺序、独立 Linux 和 macOS 的链接回收、Studio 与 SVG 的实际链接及体积。正式切换同时更新 media_mjpeg 依赖守卫；不将纯 MJPEG 的收益外推，不提前切换清单。
- [ ] 压缩分段复测：独立 Linux、macOS 同版运行六成员与三个私有回环，核对 150 对画面与 PCM、100 次定位、11 + 8 次 MJPG 请求、8 个非 HTTP / 4 个 HTTP 直接依赖。另验发布消费者和真实 HTTPS。
- [x] 第 838 版 Windows Release 原成员 [scene_suspend_test](../../tests/media_player/scene_suspend_test.cpp) 1/1，核对唯一测试入口及 1,365 个链接对象。TestApp 验 B 键、捕获和修饰键、画面释放、控件禁用、暂停与播放两种意图恢复；使用假输出。
- [ ] 第 834 版保留首次打开失败记录；新版本另验播放器 TestApp，分别验授权的默认端点；另验系统睡眠和唤醒、后台设备切换、断线与重新授权。显式挂起和最小化、隐藏面板分开记录。
- [ ] 独立 Linux 与 macOS libcurl 四成员、九个程序与两项显式回环；另跑各平台本地 AVI / MJPEG、结构及独立头回归。明文回环与模拟传输不代签设备、外部 HTTPS 或后台恢复。
- [ ] C8-B：WSLg 音频与窗口并发稳定性及 Linux 30 分钟长播（第 350、383 轮未通过）、实体设备间切换和热拔、实物声画偏差、独立 Linux / macOS 原生端、压缩视频与更多格式、授权 HTTPS 实际传输、视频流及后台恢复矩阵。设备消费进度不等于扬声器时间。
- [x] [C8 水位分组与高点复现](../../docs/media.md#高点复现与驻留帧对照)：本进程私有区域、高点干预、等驻留帧对照及 100 次析构后帧弱引用。只确认大部分可回收。
- [x] [C8 普通 C++ 大分配](../../docs/media.md#本程序的大额分配)：Windows 独立进程暂停/播放、无替换/只计数/本程序栈三组对照。每次 join 后阈值内统计的存活数为零，本批未复现 32 MB 高点。
- [ ] C8 水位归因：高点分配栈和长期趋势，不能将关闭成功写成零泄漏。
- [x] [C9-A / G1](../../docs/scene3d.md)：离屏颜色与深度附件、采样同步、恢复、网格与相机、拾取、裁剪和覆盖层。Windows DX12 / Vulkan 各 1,200 帧压力检查，受控设备重建。静态视口不做每帧 CPU 回读。
- [x] 第 889 轮 [C9 键盘浏览](../../docs/scene3d.md#键盘浏览模型)：按顺序循环网格、等比缩放，Esc 取消旋转后仍接收方向键。Studio 切到 3D、放大再还原，N 不误投地图。18 项视图和模型测试在当轮组合回归内，不计作新增 GPU 验收。
- [x] [G1 分包](../../docs/scene3d.md#按需打包)：脚本在未分包空窗中查出 4 份 G1 程序。改动后空窗、按钮、账本均为零份，场景消费者每种一份。接入代码成本和整包对照另计。
- [x] [C9-B 离线模型首批](../../docs/scene3d.md#本地静态模型)：独立静态 GLB 和 glTF + BIN 加载器、基础色、取景、拾取和帆船示例。Windows DX12 / Vulkan、WSL2 X11 / Wayland 软件 Vulkan 验证双格式一致；普通视口不链接导入包。
- [x] [C9-B 贴图和异步切源](../../docs/scene3d.md#连续切源)：受限不透明 PNG 贴图，取消 / 错误 / 替换和弱引用，四条路径各切源 256 次。
- [x] [C9-B 静态节点](../../docs/scene3d.md#静态节点变换)：嵌套 TRS 与矩阵、法线与镜像、节点和精度边界；四条窗口路径验证帆船取景、纹理和拾取。
- [x] [G1 资源压力与复建](../../docs/scene3d.md#离屏资源压力)：四条路径各 128 批加预热，单窗内另建销 100 套查看器与渲染器。DX12 同尺寸复用减少图集创建；Linux 堆干预单列，不改变默认分配器。
- [x] [子窗口连续重绘](../../docs/scene3d.md#子窗口连续重绘)：根窗与子窗交错呈现、实际关闭和三类资源退役，修复连续重绘递归和 Win32 绘制饥饿。
- [x] C9-B Linux UI：459 复现构建中断后的空目标和隔离副本缺件，474 WSL2 Release 全套 395 项通过。
- [ ] C9-B 后续：Wayland 偶发准入超时、长期内存趋势、真实跨屏、独立 Linux 硬件、macOS 原生 Metal 及恢复。
- [ ] P4 / P5 按测量确定优先级。R5 汇总前序缺口，不能把单项预览视为正式签收。
- [x] 第 783、784 轮 [P5 追加成本](../../tests/performance/static_theme/paint_storage_test.cpp)：1,001 个实色命令 Windows 新列表 18 次普通请求、3,690,441 B，清空后再追加 0 次。三帧逐项核对通过。
- [x] 第 789 轮第 787 版 [P5 矩形流](../../tests/performance/paint_stream/rect_stream.cpp)混排、额外打包、分配失败及结构定向通过。1,001 条纯实色仍需额外 212,251 B 普通请求，副本不接入生产。
- [x] 第 789 轮加入默认关闭的[有界容量提示](../../src/ui/paint_reservation.cpp)和[同程序对照](../../docs/component-lab-baseline.md#同程序对照绘制列表预留)，普通路径与开启路径分开验。静态主题 Python 28 项、桌面占用夹具 7 项通过。
- [x] 第 793 轮 [P5 矩形直写、按需快照和容量峰值](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#p5-矩形直写与按需读取)实验实现及登记。四路像素对照独立测试包，不改变公共连续读取语义。
- [x] 第 796 轮 [P5 混合图文行](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#p5-混合图文行)实验实现及登记。共用栈与写入失败处理，实色、已测量文本和普通图像按逐项标记回放，CPU 字段、分配请求、原生预热与逐帧像素分别检查。未启用生产路径。
- [x] P5 Windows Release：第 793 版原工作区 4 项，第 796 版定向 17 项及[双后端实验](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#p5-混合图文行)各 2 项通过。含主附窗容量、失败回退、峰值、混排直写及快照分配，DX12 / Vulkan 各自比较完整 RGBA 和批次。突降至 7 条、回升或突破上限存在反例，预留仍关闭。
- [x] 第 796 版 Windows [静态主题预留](../../docs/component-lab-baseline.md#同程序对照绘制列表预留)隔离定向 3/3，实建探针占用拒绝 16/16；不等于运行了计时负载。
- [ ] P5 另测原生帧时、后端复制量和混合图文适用性，不凭浅层字节或精确数量提示启用实验。

## R5 联合验收与独立实验

- [x] 第 889 轮 [同窗稳定字段](../../tests/studio/maximize_focus_test.cpp)与[控件消失后的焦点回退](../../tests/studio/hidden_focus_test.cpp)：日期、Markdown 查找、替换、源码与预览、图表。Windows 隔离 Release 100/100，含本轮 R1、R3、R4 项和结构、独立头。验证组合交互，不签收整个工作区、真实键鼠、读屏、IME 或跨屏。
- [x] 第 890–891 轮补验在第 892 版完成：分隔条跨过面板最小宽度后继续调宽，日期游标不动；两次绘制之间从日期转到 Markdown，旧输入法提交丢弃，下一次新提交和撤销正常。两宿主定向回归在 Windows 隔离 Release 61/61 内通过。未另跑第 891 冻结版或第 890 旧版对照，不当作真实 IME 结论。
- [ ] [C0–C9 组合验收](../../docs/superpowers/plans/2026-12-18-makepad-components.md#合入检查)：逐组件核对 A/B 能力和平台、键盘及焦点、200% 与深浅色、读屏和替代交互、依赖与许可、性能和体积。Studio 六组按同版核对切换、隐藏暂停、跨窗恢复和预算竞争，真实跨屏和正式分发另列。
- [ ] [P6 局部重绘实验](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md)：与 P4 分开。Vulkan 先按交换链图像保留历史，对照全量绘制逐帧核验像素、更新面积、GPU 时间、额外拷贝和显存。移动、删除、阴影及失效恢复都需覆盖；出现残影或无净收益则保持关闭。DX12、Metal 不继承 Vulkan 结论。
- [x] 第 757 轮 P6 [Vulkan WSI 局部重绘代码和回放登记](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#p6按交换链图像局部重绘)：逐图索引、变更前后包络、局部清除、逐次剪裁，默认关闭。仅代码与测试入口，不计实际运行通过。
- [x] 第 759 轮 Windows Release 定向实跑[历史](../../tests/renderer/vulkan_damage_history_test.cpp)、[几何](../../tests/renderer/vulkan_damage_geometry_test.cpp)及 P6 两个结构守卫、采样程序结构守卫。只验证无窗逻辑和结构。
- [x] 第 768 轮原 762 副本 Windows 主工程 Release [历史、几何、120 帧逐像素对照](../../tests/renderer/vulkan_damage_pixel_test.cpp) 3/3，Intel 硬件 Vulkan。重建后另验六次无读回提交与再次捕获。小窗口面积比 38.49%，不是速度提升。
- [x] 第 771 轮主工程 Windows Intel Vulkan 16 项受控恢复、2 项捕获全部通过；同版实验和功能共 21 项。
- [ ] 第 757 轮后续：Linux 历史与几何、原生 Linux、独立设备、遮挡与混合场景、B4 对照。
- [x] 第 758 轮增加 [P6 独立 Windows 采样程序和交错驱动](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-758-轮windows-vulkan-性能探针)，分开逐像素前置和无读回计时，严格核对同一二进制、LUID、驱动和时间戳；已验证合成协议与配对，不是渲染测试通过。
- [x] 第 761 轮增加 [P6 无转发对照](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-761-轮vulkan-无转发对照)与[两组日志离线复算](../../scripts/dev/compare_vulkan_damage.py)，插桩组逐图核对区域、命令复用、绘制数和 CPU 阶段。28 项合成回归通过，未计入 C++、像素、实机计时或收益验收。
- [x] 761b Windows Release 定向实跑更新后的结构守卫、Vulkan 历史及[几何](../../tests/renderer/vulkan_damage_geometry_test.cpp)中的 3,600 对徽标位置。无窗口，不测 Vulkan 提交和 GPU 时间。
- [x] 第 764、769 轮 Windows [排他、嵌套与争用](../../tests/renderer/win32_desktop_lease_test.cpp)和[真实子进程占用拒绝](../../scripts/dev/verify_benchmark_lease.py)：定向构建的 R0 计时程序八种参数均只报告忙并退出 6，没有产生计时报告。
- [x] 第 771 轮 P6 新版定向构建 4 项租约、结构与逻辑回归，实际程序五种参数占用时均拒绝。
- [x] 第 778、779 轮 R0 / P6 新版第 773 版无占用启动和同版正式测量，均从原始日志复算。[P6 主工程 23 项及交错复测](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-778-轮空剪裁改动后的交错复测)：无转发 P95 / P99 下降 1.74% / 11.66%，但插桩 CPU 录制 P50 多 53.45 µs，仍默认关闭。
- [x] 第 771 轮 [P6 Intel Vulkan 交错实测](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-771-轮intel-vulkan-交错实测)：每组均全量/局部各验 1,320 帧像素。插桩和无转发各 6 对，额外拷贝、显存、CPU 和 GPU 分账。无转发 P95 / P99 均降低，P50 无稳定改善，默认关闭。
- [x] 第 773 轮 [P6 空剪裁不改变绑定](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-773-轮空剪裁不改变绑定)，定向实跑命令序列、裁剪、顺序和结构等 14 项。完整工程逐帧像素与交错复测另验，不将少发的绑定数折算成加速。
- [x] 第 775 轮 [P6 混合图层回放](../../tests/renderer/vulkan_damage_mixed_test.cpp)与结构守卫实现并登记。按交换链图像分别核对文字、图像和两者混排的回退与恢复，不猜测轮转顺序。
- [x] 第 776 轮 Windows Intel Vulkan [混排回放](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-775-轮混合图层退回全量与恢复)，两种尺寸共 140 对帧、18 次回退再恢复。773 原生程序的 [R0 / P6 占用检查](../../scripts/dev/verify_benchmark_lease.py) 8+5 种模式均拒绝启动。无占用时的交错测量另列。
- [x] 第 797 轮 [P6 多通道和 S1](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-797-轮多通道背景模糊和-s1)实现与登记。背景模糊场景、两个临时目标分别注入绑定失败，原版三处均错误尝试创建视图，现检查绑定返回并沿用资源回滚。
- [x] 第 798–799 轮按实际读回编码检查 S1 分界及左右颜色。独立核对两组模糊范围，避免错误尺寸相互印证；[逐字节变化](../../tests/renderer/vulkan_damage_changes_test_support.cpp)从同一交换链图像的上次成功帧开始核对，不用相邻时刻代替。脚本检查通过，原生结果另列。
- [x] 第 799 版 Windows Release 无窗定向 13/13，含[显存绑定失败](../../tests/renderer/vulkan_backdrop_bind_failure_test.cpp)三处注入与资源清理、通道判定、区域变化、历史、几何、Dock 状态和结构。旧实现同一测试退出 3，修复后退出 0。
- [x] 第 799 版 Windows Intel 硬件 Vulkan [原生回放](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-797-轮多通道背景模糊和-s1) 5/5 与独立 S1 探针通过。基础 120、文字图像 140、单 / 双模糊 100、S1 单独和夹在两个模糊之间 100，共 460 对完整帧。两种尺寸下 7 种混合场景各三张交换链图像走过局部、全幅、重建、恢复局部。
- [x] 第 800 轮 [P6 混合图文无读回测量入口](../../docs/superpowers/plans/2026-12-18-makepad-performance-size.md#第-800-轮混合图文的无读回测量)：像素前置和两条计时路径共用负载，逐图校验三类回退和恢复，区分首传与驻留。新增分阶段配对与复算、十种参数的租约检查，原几何协议不变。Python 夹具与历史报告复算通过。
- [x] 第 894 轮 P6 第 800 版 Windows 隔离 Release 无窗 10/10，实建探针的[租约拒绝](../../scripts/dev/verify_benchmark_lease.py) 10/10（含混排），均在建窗前退出，不计设备运行。
- [ ] P6：第 800 版逐像素验证；同一 Release 主工程的混排插桩及无转发各 6 对，滤镜 / S1 等多通道的无捕获开销与收益、真实恢复、遮挡和其他平台另验，保持默认关闭。

## 长期范围（独立验收）

- [x] 在[主计划](../../docs/superpowers/plans/2026-12-18-makepad-devtools-alignment.md#长期目标与边界)区分正式交付、实验、预研和非目标，并与组件、性能及体积计划对齐。
- [x] [S2 两遍图像滤镜首批](../../docs/image-filters.md)：Win32 Intel DX12 / Vulkan 与 WSLg 软件 Vulkan X11 / Wayland 对照输入、边缘、透明度、UI 缩放、无读回复用及三类资源回收；Windows 受控设备恢复、三条 Vulkan 同步检查、PE / ELF 固定阶段分包。
- [x] 第 803–804 轮 [S2 换序复用](../../docs/image-filters.md#跨帧换序和换源)及 [Metal 候选路径](../../docs/image-filters.md#metal-候选路径)：三后端先保留精确命中再按尺寸复用，加入上传暂存检查、换色与相邻图对照、Cocoa 退出和 Win32 桌面互斥。Slang 实际生成并复核两段 MSL；完整探针日志反例、合成文件分包检查通过。
- [ ] S2 后续：按 28,005 点和五个暂存检查点在各端重跑，Metal 另验 Apple 编译、Cocoa 退役和三个真实 Mach-O。独立 Linux、正式 SDK 和 P0 性能对照仍待验，S1 跨端前不冻结 ABI。固定核不代签用户自定义采样程序。普通图像 `dx12_image_batch_orphan_test` 的解锁复测见第 731 轮。
- [x] [S3 自定义网格首批](../../docs/mesh-passes.md)：两套用户程序、布局及区间拒绝、深度交换、混合、UI 叠层、复用退役与 Windows 受控恢复。Win32 Intel DX12 / Vulkan、WSLg llvmpipe X11 / Wayland 对照；PE / ELF 链接与外部程序隔离。
- [x] 第 805–806 轮 [S3 单目标和 Metal 候选代码](../../docs/mesh-passes.md#metal-候选路径)：CGMP v2 直编、四个常驻槽、设备管线、离屏与 UI 合成、弱引用和独立完成标记。三后端统一探针核验入口、错误目标拒绝和换序恢复，B3 外置程序隔离与合成日志反例。
- [x] 第 807–808 轮 S3/S4：真实 Slang 生成 tint 和 count 的五段 MSL，按资源名和槽号校验，允许参数换序、拒绝同槽错绑。另登记 [macOS 独立 MSL 像素用例](../../docs/macos-validation.md#s3-and-s4-independent-shader-abi-tests-native-results-pending)及编译错误恢复；尚非原生通过。
- [x] 第 809 轮 S3：真实 Slang 另编不读用户参数的 tint；本版仍反射为 used=1 并保留绑定，不视为已覆盖编译器剥离。
- [x] 第 810–811 轮 S3：Windows 定向 C++ 通过，tint、swap 均以 Slang 实编四组，核验目标、阶段与回执。
- [ ] S3 后续：DX12 / Vulkan 重跑。macOS 原生编译、Cocoa 硬件 123,760 点、4/4 与 8/8 退役和四个真实 Mach-O，独立 Linux、P0 与发行 SDK。S1 跨端前不冻结 ABI。单流 float3 + float4 不是任意顶点格式。
- [x] [S4 计算管线首批](../../docs/compute-passes.md)：32/64/128 线程组、非整组数据、存储缓冲区、计算到片段同步、逐桶对照、三类帧预算、输入复用及退役。Windows 硬件 DX12 / Vulkan、WSLg 软件 Vulkan X11 / Wayland 对照，Windows 另验受控重建。
- [x] 第 807–808 轮 [S4 单目标和 Metal 候选代码](../../docs/compute-passes.md#metal-候选路径)：CGCP v2 三个目标，内核组宽与包头交叉核对；私有输入、清零、调度、显示和 UI 采样；整槽换序、错目标恢复、显式退役、按命令缓冲核对异步完成与 B3 外置阶段检查。
- [x] 第 810–811 轮 S4：Windows 定向 C++ 通过，count、weighted、bars 四组实编通过，Metal 核对组宽 64/32/128 与入口一致。
- [ ] S4 后续：工作区回归、原生 Mac 两项 ABI 冒烟与 S4 137,088 点 / 89 次调度完成、五个真实 Mach-O、Windows 双后端及恢复、独立 Linux、P0 完整路径、正式 SDK 与 ABI；当前仅一维分桶，不对外开放任意存储绑定。
- [x] [S5 受控命令首批](../../docs/render-graph.md)：计算结果 → 离屏网格 → UI，拒绝依赖环、未声明访问和过期引用，四条 T2 路径和 Windows 受控恢复。
- [x] 第 809 轮 [S5 Metal 候选](../../docs/render-graph.md#metal-候选路径)：CGGM v2 直编，真实 Slang 生成 copy 阶段，显式和隐式依赖合并、裁剪诊断修复、换序和反例、独立 MSL 与外置探针、B3 合成负例。
- [x] 第 810–811 轮 S5：定向 C++ 与完整 CLI。实编复现 `used=1` 仍忽略第二参数，补[采样形参检查](../../scripts/dev/graph_mesh_metal.py)与失败保留旧包、回执回归。32 个有效包重编后逐字节不变。
- [ ] S5 后续：工作区回归、Mac 独立 MSL 与正常 107,712 点、20 次计算完成及 S3/S4/S5 分别错目标、六个真实 Mach-O。Windows 双后端与恢复、独立 Linux、P0 和正式 SDK 分开验证。
- [x] [S6 原生录制首批](../../docs/native-passes.md)和[提供器图像交接首批](../../docs/external-images.md)：DX12、Vulkan 的设备代际、Dock 合成、延迟发布、批次拒绝、在途引用和资源退役。8 个 PE / ELF 消费者分别核对。
- [x] 第 810 轮 [S6 Metal 帧内录制候选](../../docs/native-passes.md#metal-候选路径)：独立适配器、按渲染器绑定和过期、透明离屏目标、命令缓冲保留回调、Cocoa 探针、设备 ID 核对和七消费者完整着色器检查。非外部纹理接入。
- [x] 第 810 轮 Windows 定向 C++：修正隔离工程多入口链接后 51 项全部通过，含 S6 槽位、设备绑定、回调完成和独立头。不是原生 GPU 执行。
- [ ] S6 帧内后续：工作区回归、Apple 编译、原生 Cocoa 两窗同 GPU、61,440 点、18 批 66 回调、9/9 退役、七个真实 Mach-O 与 Darwin 链接输入、设备丢失恢复。独立 Linux、正式 SDK 和 P0 待验。
- [x] [S6 独立生产队列](../../docs/external-images.md#独立生产队列)：Windows Intel / NVIDIA DX12 fence、NVIDIA Vulkan 时间线、门闩关闭时 UI 继续提交、在途租约、重建和单队列拒绝。重建后再验八消费者隔离。
- [x] Vulkan 受控失败：[提交和取图连错](../../tests/renderer/vulkan_device_recovery_acquire_sync_test.cpp)、[九处创建输出](../../tests/renderer/vulkan_device_recovery_create_outputs_test.cpp)、设备终态与同代际恢复。未模拟成真实掉卡。
- [x] [S6 第 728 轮](../../docs/external-image-pressure.md)：Windows 独立队列与帧内录制配对、DX12 无窗对照与按代复用、原生文字查询历史修正、同窗口 7,968 帧资源复测。PE / ELF 各 9 个消费者，SDK 工厂与后端对象分开校验。
- [x] 第 811 轮 [S6 外部 Metal 候选](../../docs/external-images.md#metal-候选路径)：同设备外部纹理、一次性发布、独立队列共享事件、在途租约与冷/热缓存回滚，接入 Dock、双窗口和队列探针、日志核对与第八个消费者。
- [x] 第 811 版 Windows 隔离 C++ 64/64 通过。第 812 版工作区只跑了帧内 3 项和中立 20 项，外部套件零发现不能算通过。第 813 版修正 [mcpp 入口选择](../../tests/external_metal/mcpp.toml)和 SDK 默认图、安装归档对两个 Metal 工厂的排除检查。
- [x] 第 827 版 [G1 / S2–S6 同次 Darwin 链接与载荷核对](../../docs/external-images.md#同一次-release-的显式对象核对)代码与合成测试：实际编译输出的七个 Metal 外置包配合 8 个模拟程序、70 个模拟对象，拒绝工厂来源错配。非 Apple 原机证明。
- [x] 第 897 轮补齐第 896 版 Windows 工作区 S6：external_metal 4/4、native_metal 3/3、renderer-neutral 20/20，逐程序核对实际链接对象和工厂隔离。仅无窗合同，不是 Apple 编译或原生 GPU。
- [ ] 第 898–903 轮 [S6 回调与句柄保活](../../docs/native-passes.md#生命周期和限制)：无控制块非空别名在旧实现 4 项均复现。已改工厂、绘制、验证、规划及整批绑定，保留空句柄原错误码。第 903 轮 Windows 三成员 4 + 3 + 20 通过，覆盖 15 项定向中的 7 项；余下 native_pass 的 3 项与结构 5 项仍待同版复验，不移用旧版回执。
- [ ] S6 外部图像与独立生产队列：原生 Metal 21,984 / 10,080 点、20/2 批采样完成、同步与退役、八个真实 Mach-O 与链接输入、独立 Linux、正式 SDK 与 P0；scene3d.external 还需真实多屏、可见桌面长时复测和慢帧归因。[WSLg 独立客户端](../../docs/external-images.md#wayland-独立客户端对照)也有长停顿，保留超时；Windows 弹窗解锁复测见第 731 轮。
- [x] [H4/H6 Progress 联合验收](../../docs/rebuild-progress.md)：四组 T2 同版、升级和八类失败；DX12 / X11 另验临时源码重编与真实编译失败。分段和 11 项 Windows 常规程序链接已核对。
- [x] [I5 进程内只读授权](../../docs/local-inspection.md)：可选叶接口与独立示例；双范围确认、过期、撤销、断连、同 ID 重建及分包对照。未开放截图、命令或外部附加。
- [ ] H4/H6 与 I5 的 macOS、独立 Linux 和发行矩阵另验；自动授权非真人确认，重启非 H5 函数替换。
- [x] 第 817 轮 [T5 离线复核](../../docs/physical-progress.md)和独立交互程序代码：共时钟按键与面板边沿、同场次首尾凭据、文件绑定、动作分类、采样和校准误差、50 个有效动作才出分位。18 个合成夹具和文档示例通过，不签收实体设备。
- [x] 第 817 版 Windows Release 另验非交互 C++ 18/18：光学会话、着色器参数和拒绝 3 项、结构 15 项；未开窗、未物理采样。
- [x] 第 895 轮 [光学凭据边界](../../scripts/dev/physical_progress/native.py)：离线拒绝原生程序不可能写出的缩放和有符号帧计数，即使取整后条形尺寸吻合也不采信。19 项合成复核通过，不含实物。
- [x] 第 895 版 Windows 隔离实建 lab_progress_optical，光学会话与结构 3/3。持有租约时两个合法标识退出 6，六种非法参数退出 2；无窗且无采集。
- [x] 第 896 轮 [建窗前命令检查](../../scripts/dev/probe_refusals.py)：静态主题、局部重绘、光学程序均可用 `--invalid-args` 检查无效命令。错误参数必须先于租约退出 2，收到占用提示也记失败；原来的占用检查不混入参数失败。15 个租约与参数夹具通过。
- [x] 第 896 版 Windows 无窗定向 6/6。用新版入口在第 796 / 800 / 895 版三个 EXE 上各自实跑，占用拒绝 16 / 10 / 1 项与之前记录相同，错误参数拒绝 6 / 4 / 6 项。均在建窗前结束，不签收 GPU 或光学测量。
- [ ] 正式构建实跑 lab_progress_optical 交互、超时和失败路径，复核实际适配器、帧与真实会话。T4/T5：真实硬件矩阵和物理端到端测量；缺实物或校准时保持待测。
- [x] [B1/B4 G1、S2–S6 本地 SDK](../../docs/sdk-packaging.md#optional-offscreen-components)：Windows、Arch WSL2 实际归档解包，附加 15 / 12 个 CTest 与对象、链接、输入审计。未请求可选组件时两平台两默认消费者均同哈希。
- [x] [Windows 本地归档压缩对照](../../docs/sdk-packaging.md#windows-zip-download-trial)：两次同输入压缩及独立解包再构建，离屏 ZIP 减少 83.08%。未改正式归档和安装内容。
- [x] 第 756 轮 B1/B4 [Windows SDK 可选 DEFLATE-9](../../docs/sdk-packaging.md#optional-windows-sdk-compression)：默认不变，压缩版独立目录。两组安装树各四对，三种解压工具核对内容；109 项 SDK 测试通过。离屏包省 83.08% 下载字节，打包多约 17 秒，不计作 EXE 减少。
- [x] 第 759 轮 Windows Release 定向实跑第 756 轮新增 [ZIP C++ 结构守卫](../../tests/architecture/ownership/sdk_zip_structure_test.cpp)。
- [ ] B1/B4：其余高级能力、独立干净构建、正式归档、符号与运行目录。两种 ZIP 在干净工作树和独立环境中实建及消费；未改变正式发布默认。
- [x] [I4 参数编辑](../../docs/frame-inspector.md#i4-临时参数编辑)仅限本地显式开启的检查窗，四条 T2 路径各验 10 阶段；[H5 受限替换](../../docs/preview-experiments.md)在 Windows / WSL2 同进程接续，保留为独立实验。实验通过不扩大 CG1、SDK 或 I5 的权限。
- [x] [H7 独立工具 JIT 评估](../../docs/preview-jit.md)：第 671、678 轮 Windows 双后端比较 H4、H3、H7 和逆序对照；不采用。仅两种登记操作，未证明全链路收益，不扩展 CG1 或发行依赖。
- [x] [P0 分段重现](../../docs/preview-reload-latency.md)：第 707、708、717、718 轮不运行 JIT。Windows 锁屏 32 个慢请求均在原生提交调用内达到阈值。保留两次严格门槛失败，不反推第 678 轮单帧成因。
- [x] 第 731 轮[解锁桌面采样](../../docs/external-images.md)：第 701、716 轮渲染器创建前读到 CLR_INVALID 的两项，在解锁后原有和重建版本均跑通，未放宽颜色判断。
- [x] [P0 解锁会话复测](../../docs/preview-reload-latency.md#解锁会话复测)：原双窗工作量，Windows DX12 / Vulkan 共 1,252 次请求，均通过 400 ms 严格门槛。保留锁屏失败。
- [x] 第 732 轮 [P0 单窗与遮挡对照](../../docs/preview-reload-latency.md#单窗与遮挡对照)：Win32 DX12 / Vulkan 分别验单窗、并排及 B 覆盖 A，3,756 请求及 7,512 次边界检查。保留遮挡失败并拒绝跨位置拼组。另复验 Vulkan 16 项受控恢复和双后端图像缓存。
- [x] 第 765 轮 [P0 全遮挡控制与复算](../../docs/preview-reload-latency.md#第-765-轮两窗同时被挡)实现及 Python 回归。复算第 732 轮六份原报告一致；四组同版原生实测另验。
- [ ] P0：采集真实慢提交的线程调度、等待与负载对照；计费粒度不足以解释亚毫秒调用。补全部窗口被挡、独立多轮与其他 OS；真实异 DPI 双屏和拔屏仍按环境就绪即测。Linux 第 731 轮最终十套待宿主提交额度充足时补验。
