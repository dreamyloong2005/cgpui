# Component Lab：R0 首批桌面基线

这是[对齐计划](superpowers/plans/2026-12-18-makepad-devtools-alignment.md)的第一批实现。目的：新增可选组件、开发工具和优化之前，先知道最小应用多大、一次交互会产生多少工作。不是 Makepad 与 CGPUI 的跑分，也不是已经完成瘦身的声明。

## 复测

在仓库根目录使用 PowerShell 7、mcpp（本机 2026.12.13.2）、MSVC 和 Python 3.12。Windows 需要 `pwsh`、可用的 MSVC `dumpbin.exe` 和正常的图形桌面；只测体积无需桌面。

```powershell
$env:MCPP_JOBS = '8'
./scripts/dev/build.ps1 --release -p examples/component_lab
mcpp run --release -p examples/component_lab component_lab
```

[进度场景](../examples/component_lab/progress.cpp)以 25% 启动。拖动滑块可越界松开，聚焦后左右键改变 50 个百分点，Home/End 到两端；无障碍接口可写入数值。[绘制](../examples/component_lab/progress_paint.cpp)使用 100×20 逻辑像素的蓝底和绿色填充：从 25% 到 75% 后，条内 (60,10) 应由蓝变绿。当前验证的是绘制命令和交互，不是 GPU 读回，也未加载自定义 Shader。

```powershell
./scripts/dev/test.ps1 --profile release -p examples/component_lab
./scripts/dev/test.ps1 --profile release -p tests/architecture
foreach ($filter in 'vulkan_frame','vulkan_glyph_atlas','renderer_upload_byte','vulkan_device_recovery_accounting') {
  ./scripts/dev/test.ps1 --profile release -p tests/renderer $filter
  if ($LASTEXITCODE) { throw $filter }
}
python tests/ci/component_lab_baseline_test.py

# 两种用法选一。默认只构建 Release、计量和归档，不打开窗口。
python scripts/ci/size_report.py
# 同一次构建，逐后端、逐进程打开窗口并自动退出。请勿最小化、改尺寸或操作窗口。
python scripts/ci/size_report.py --measure --backend dx12 vulkan --warmup 120 --samples 1200 --runs 1
```

[报告入口](../scripts/ci/size_report.py)调用仓库构建脚本，使用本次 mcpp 返回的 Release 目标而非扫描历史 EXE。输出在 `build/size/<UTC 时间>/`：`report.json`、构建日志、编译数据库、每个消费者的独立目录和 ZIP、探针、各后端的 `run-01/progress.txt` 等。失败退出非零并保留日志，不发布成功报告。编译数据库和日志含本机路径，仅作本地证据。

- [消费者](../examples/component_lab/mcpp.toml)：空窗和按钮使用与进度场景相同的窗口桥和默认渲染器；仅采集程序替换普通 `new/delete`，它不参与体积表。交互用户不启用采集回调。
- [计量](../scripts/ci/size_tools/consumers.py)：五个样例各仅复制一个主程序，故本轮解压目录字节等于 EXE 字节。ZIP 用固定条目时间、权限与 DEFLATE 9，程序与 ZIP 分别记录 SHA-256。重新链接可能改变哈希和压缩量。差值是最终样例与空窗之差，不是可相加的控件成本。
- [PE](../scripts/ci/size_tools/windows.py)：按节区文件长度分账，另报虚拟长度和节外字节。直接导入不含递归依赖或运行时加载项（如 Vulkan 加载器）。五个程序在各自暂存目录用指定后端环境和首帧退出开关启动；只对探针断言实际后端。此验证仍使用本机系统库、驱动和字体，不能代替干净机器上的安装验证。
- [采样](../examples/component_lab/probe.cpp)：真实根窗口成功呈现后记录并切换 25% / 75%，无随机输入。首帧从进入窗口启动流程前计到首个成功帧回调，不含进程创建。其后跳过预热帧，再按[最近秩](../scripts/ci/size_tools/progress.py)求分位数。帧间隔包含回调、事件调度与同步，后端耗时来自自身诊断；都不是 GPU 时间或屏幕可见延迟。计数仅覆盖 UI 线程的普通 C++ 分配请求，不含对齐分配、直接 malloc、其他线程、GPU 或探针读取诊断的分配，不表示常驻内存。
- 原始记录首行是协议、后端、软件标志、厂商、LUID、逻辑宽高、缩放和适配器名。逐帧是累计纳秒、分配次数、请求字节、提交命令、百分比，若有后端诊断再附后端总纳秒、提交纳秒、字形与图片上传字节、draw 数。丢帧记录、异常命令、设备变化、窗口或缩放变化、请求与实际后端不符时不接受该次采样。

## Windows 实测 · 2026-12-18

本机运行 `20261218T113754.483154Z`；CGPUI `f98762ff` 加未提交工作区，Windows 11 x64，MSVC 19.44.35230，Lab 入口 `/MT /O2 /DNDEBUG`。CPU Core Ultra 9 275HX；两个探针均报告 Intel(R) Graphics 硬件、相同 LUID，系统同名控制器驱动 32.0.101.8826、60 Hz。窗口 400×240，缩放 1.5。每后端一轮，首帧 + 120 预热 + 1,200 稳态。双后端使用相同的探针文件（SHA-256 前缀 `e4a092af78e9`）。

| 消费者 | EXE / 暂存目录 B | 比空窗增加 B | .text 文件 B | ZIP B |
|---|---:|---:|---:|---:|
| lab_empty | 1,648,128 | 0 | 1,202,688 | 753,185 |
| lab_button | 1,707,008 | 58,880 | 1,253,888 | 779,798 |
| component_lab | 1,688,576 | 40,448 | 1,236,992 | 772,726 |
| hello_window | 1,915,392 | 267,264 | 1,431,040 | 883,959 |
| example_workbench | 1,853,440 | 205,312 | 1,369,600 | 848,987 |

| 后端 | 首帧 ms | 帧间隔 P50 / P95 / P99 ms | 每帧普通分配次数 P50 / P95 | 请求字节 P50 / P95 | 稳态字形和图片上传合计 B |
|---|---:|---|---|---|---:|
| DX12 | 153.55 | 15.67 / 30.97 / 31.72 | 615 / 677 | 202,511 / 228,182 | 0 |
| Vulkan | 235.77 | 16.66 / 16.92 / 17.16 | 558 / 558 | 248,201 / 248,201 | 0 |

五个消费者在两个后端请求下均正常退出。两组共 2,400 个稳态帧，每帧提交 10 条命令。DX12 的长帧与两个后端的分配量值得继续分段采样；单轮数据不能证明成因或后端优劣。

**统计修正**：原 Vulkan 统计遍历缓存的全量字形批次，进度场景即使未新增字形也会报 4,630 B/帧。现在[只统计成功暂存的增量命令](../src/renderer/vulkan/vulkan_glyph_atlas_frame.cpp)的有效载荷，不算缓存与对齐填充。[真实窗口回归](../tests/renderer/vulkan_frame_lifetime_test.cpp)覆盖 `ab → ab → abc`，分别应为正、零、正；修复前第二帧断言失败（42）。修正后进度场景 Vulkan 前三帧依次为 4,364、266、0 B。**没有改变上传策略，不能把统计归零算作节省带宽。**

## 比较两次发布体积

[size_compare.py](../scripts/ci/size_compare.py)只读两份已有的 `report.json`，不构建、不启动应用、不更新基线。下面是本机 [M2a](frame-inspector.md) 与 [M2b](live-reload.md) 的例子；在其他机器上替换为实际运行目录。

```powershell
python tests/ci/size_compare_test.py
python scripts/ci/size_compare.py build/size/20261218T175606.185012Z/report.json build/size/20261219T013604.669351Z/report.json
```

[比较规则](../scripts/ci/size_tools/compare.py)要求同版报告（历史 schema 1 或 Windows x64 MSVC schema 2）、固定的五个消费者，以及相同的 Release 构建与打包元数据，包括目标、工具链、编译器路径和版本、Lab 入口参数、构建指纹与压缩方式。分别对 EXE 和暂存目录计算增量，严格超过 `max(64 KiB, 基准大小 × 2%)` 时列入 `review`；ZIP 增量仅供参考。Windows 另校验 PE 段与文件大小合计，列出各段文件字节、其他字节和直接 DLL 导入差异。schema 2 新增直接导入也需评审；禁用的直接依赖或不兼容的策略则拒绝比较。

退出码 **0** 表示未触发评审条件，**1** 表示需要评审（本例为 `hello_window`），**2** 表示缺报告、配置不可比或数据无效。前两种在标准输出写入 JSON。旧报告缺少功能、后端和签名约束，不能与新报告混用。比较器只核对两份记录，不回读磁盘实物、不批准基线。

## 五个程序的链接检查

在 VS x64 开发者 PowerShell 中加 `--maps`；不加时仍检查链接输入，但不重链。`--backend` 只选运行测量路径，不能当成构建时启用的后端。

```powershell
$env:MCPP_JOBS = '1'
python -B scripts/ci/size_report.py --maps
python -B scripts/ci/size_compare.py build/size/20261224T051234.607934Z/report.json build/size/20261224T051436.836636Z/report.json
```

- [输入核对](../scripts/ci/size_tools/lab_links.py)：五个入口的编译器和关键开关一致，核对当前构建图中的入口、包、显式系统库和 x64 COFF 对象，验证原件与暂存件一致。当前[策略](../scripts/ci/size_tools/lab_policy.py)限 Windows x64 MSVC `/MT /O2 /DNDEBUG`、同时链接 DX12 和 Vulkan、PE 无嵌入证书表。不判断目录签名或证书信任。探针不参加体积表。
- 诊断重链只使用经检查的对象及库，原始 EXE 不替换。除已核验的链接时间戳外，重链 EXE 必须逐字节一致。[报告核对](../scripts/ci/size_tools/lab_evidence.py)要求双方都有完整五份 MAP 记录或都未重链。空窗、按钮、进度条分别检查是否保留按钮、进度条和效果文件加载函数。`object_delta` 是各包链接输入数变化，`function_row_delta` 是可唯一归属的函数行数变化；同名对象、无法归属的函数和共享地址另记，不能作为函数字节数。
- [Phase G Windows Release](../.github/actions/component-lab-size/action.yml)接入夹具、实建与 MAP 核对，只上传本次 `report.json`，不上传命令数据库、日志、MAP 或程序。未选择已批准基线时只记测量结果，不判预算通过。

第 749 轮 Windows MSVC 19.44.35230，mcpp 2026.12.13.2。上述两个本地运行的 EXE 大小、归一化哈希、直接导入、对象数和可归属函数行数均无差异：

| 消费者 | EXE (B) | 显式对象 | MAP 函数行 | 不同函数地址 |
| --- | ---: | ---: | ---: | ---: |
| lab_empty | 2,048,512 | 1,320 | 7,689 | 5,829 |
| lab_button | 2,117,120 | 1,320 | 7,998 | 6,058 |
| component_lab | 2,117,632 | 1,320 | 7,937 | 6,026 |
| hello_window | 2,690,048 | 1,307 | 9,942 | 7,545 |
| example_workbench | 2,255,360 | 1,312 | 8,600 | 6,486 |

这是同工作区增量构建的重复检查，未启动消费者，不是两次干净构建或[历史超限](live-reload.md#关闭开发工具的消费者)的归因。见 `build/devtools/r5/b4-749/{verified,compare,historic}.json`。

### I2 Grid 关闭时的五项对照

第 751 轮 [Grid 检查窗](frame-inspector.md#i2-grid-轨道检查)与其余示例一起构建。用[字面量检查](../scripts/ci/check_preview_experiments.py)在 Windows 核对 8 个 EXE 和一个独立模块，Grid 面板和像素检查标记只出现在 `lab_inspector`，未进入 `lab_preview` 或 I5 查看器。此检查不表明未链接任何 Grid 代码。

用 `--maps` 比较 `20261224T051436.836636Z` → `20261224T062725.722176Z`，上表五项按顺序 EXE 变化 0、0、0、−512、+512 B，ZIP 分别 +6、−37、+68、−177、−115 B。仅后两项的 `.text` 段大小有变化。直接导入和可归属的函数行数不变，五个 EXE 去掉链接时间戳后哈希均不同，**相同大小不意味着二进制相同或没有运行成本**。

每次链接多一个 UI 输入对象。两轮 MAP 都没有 `GridTrace` 或轨道样本的专用符号。新 MAP 各有一条既有 `GridElement` 类型描述符归到 `grid_trace.obj`；`hello_window` 另有 36 条标准库容器相关记录，核对修饰名及其异常展开所属函数后，原版已有对应函数。不能按对象名把这些行算成新增采集代码。见 `build/devtools/r5/i2-751/{compared-751,20261224T062725.722176Z-maps}.json`。不据此归因历史超限，也不替代实际窗口性能对照。

### I2 Flex 关闭时的五项对照

第 792 轮按第 773 → 775 版的完整冻结源码做增量构建。各用原有 mcpp Windows x64 MSVC Release 输出目录，验证共用输入顺序不变、各对象为 COFF、五个原件和单文件 ZIP，再用 `/MAP` 诊断重链并校验除链接时间戳外的 PE 字节。两组均无 Git 元数据，报告标为冻结清单身份，不充作干净发布构建。

| 消费者 | 第 773 版 EXE B | 第 775 版 EXE B | EXE 变化 B | ZIP 变化 B |
|---|---:|---:|---:|---:|
| lab_empty | 2,072,576 | 2,072,576 | 0 | −37 |
| lab_button | 2,140,160 | 2,140,160 | 0 | +163 |
| component_lab | 2,141,696 | 2,142,208 | +512 | −50 |
| hello_window | 2,735,616 | 2,737,664 | +2,048 | +1,496 |
| example_workbench | 2,278,400 | 2,278,400 | 0 | −130 |

五项直接导入不变，均未触发本次增量复核门槛，但剔除时间戳后的哈希全部变化。每项多三个 UI 输入：`element_placement_observer.obj`、`flex_trace.obj`、`placement_trace.obj`。MAP 中没有后两个对象的归属行；`hello_window` 的 UI 函数行净增 5 行，其中 3 行来自 `PlacementScope`，2 行是 `element_flex_css.obj` 的净增量。该程序 `.text` 增 2,560 B、`.pdata` 减 512 B；`component_lab` 的 `.text` 增 512 B。不能按行数分摊字节，也不能据此抵扣旧版超限或得出没有运行成本的结论。

### 关闭观察时的 Progress 配对

第 792 轮补充[交错驱动](../scripts/dev/measure_progress_versions.py)，用于核对关闭观察时两份 Release 构建的 Progress 负载。不在五个发行程序中加入采集器。先在每套冻结源码上完成上面的五项构建与链接核对，分别保存同次构建的 `lab_progress_probe.exe` 和 `commands.json`。以两个不同的受信任程序为 `$a` 和 `$b`，数据库分别为 `$dbA`、`$dbB`：

```powershell
$capture = "build/progress-versions-dx12"
python -B scripts/dev/measure_progress_versions.py $a $dbA $b $dbB $capture dx12
python -B scripts/dev/measure_progress_versions.py $a $dbA $b $dbB $capture dx12 --verify
```

每后端单独采集，换 `vulkan` 要换新目录。父进程持有可见桌面互斥，按 AB、BA 交错，默认 6 对。每次启动前后核对本机桌面、交流供电、两份程序与数据库。清除子进程的 `CGPUI_*` 覆盖后只指定后端。首帧单列，预热 120 帧、稳态 1,200 帧，25% 与 75% 交替切换。当前场景要求每帧 10 条提交、10 次绘制、前两帧各有上传且跨进程一致、之后无上传；设备必须非软件、非零 LUID。缺诊断、额外错误输出、工作量漂移或环境变化时拒收。

[逐对统计](../scripts/ci/size_tools/progress_pairs.py)先计算相邻回调间隔，再按全部、奇数（75%）、偶数（25%）帧分别计算分位数。报告每一对的候选减基线及其中位数、MAD、正负计数；不能用两组中位数之差代替配对。`--verify` 不开窗口，从指定原件、记录的环境和原始日志[重新计算](../scripts/dev/progress_version_evidence.py)。编译命令核对不能替代原始对象和链接审计；该场景不代表其他四个消费者的帧时，更不证明未启用时零成本。

## 静态树与主题切换

[独立程序](../tests/performance/static_theme/native.cpp)不进入五个发布消费者，也不改 Phase J 的基线格式。视口是 400×240 逻辑像素。[静态树](../tests/performance/static_theme/scene.cpp)包含根和 40×25 个叶子；根画背景，叶子画棋盘格，每帧 1,001 个实色矩形。两套工作台色板在计时前生成。两组都持续请求下一帧：

- `stable` 始终使用亮色。即使颜色相同，也走完整静态树安装、绘制和提交，**不是空闲测量**。
- `alternate` 第 0 帧亮色，此后奇数帧暗色、偶数帧亮色。只换颜色，不换节点、ID、位置、尺寸或绘制顺序。不修改系统主题，不测主题文件解析、字体重建或系统外观通知。

Windows 先跑行为和结构测试，再用同一 MSVC Release 探针及它的编译数据库，按不同路径新建输出目录。把 `$exe` 指向本次链接的 `lab_static_theme.exe`；所有阶段都要检查命令退出状态。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/performance/static_theme
./scripts/dev/test.ps1 --profile release -p tests/architecture static_theme_structure
$env:MCPP_COMPILE_COMMANDS = "$PWD/build/static-theme-commands.json"
./scripts/dev/build.ps1 --release -p tests/performance/static_theme
python -B scripts/dev/measure_static_theme.py $exe $env:MCPP_COMPILE_COMMANDS build/theme-vk-plain vulkan
python -B scripts/dev/measure_static_theme.py $exe $env:MCPP_COMPILE_COMMANDS build/theme-vk-observed vulkan --observed
python -B scripts/dev/compare_static_theme.py $exe $env:MCPP_COMPILE_COMMANDS build/theme-vk-plain build/theme-vk-observed
```

DX12 用 `dx12` 和另外两个新目录。[驱动](../scripts/dev/measure_static_theme.py)只对本地解锁、接交流电的 Windows 做自动准入，保留启动顺序、进程退出状态、原始日志、程序与编译数据库哈希。每一组为 6 对独立进程，顺序为 AB、BA 交错，A 恒亮，B 切换。跨进程拒绝混入不同设备标识、后端、缩放、供电或观察设置。软件标记来自后端，设备名称按原始字节比较；两者都不是物理设备认证。另需记录驱动与实际显示条件，复核链接输入。其他系统可单跑 `lab_static_theme vulkan stable plain` 或 `lab_static_theme metal alternate observed` 诊断，不能据此推断成对结果。

[帧记录](../tests/performance/static_theme/trace.cpp)把进入应用创建前到第一次成功帧回调的时间单列，不含进程装载；另丢弃 120 帧预热。[统计](../scripts/dev/static_theme_samples.py)先计算相邻回调间隔，再分全部 1,200 帧和奇偶各 600 帧。用每进程 P50/P95/P99、超过 16.67 ms 的比例、配对差（切换减恒亮）和中位绝对偏差比较，不合并各进程的帧。相邻回调间隔包括前次回调内的诊断开销，不能解释为 GPU 时间或屏幕可见延迟。

两种路径均记录后端 CPU 阶段总时间、队列提交、绘制数、字形与图像上传、UI 线程普通 C++ 分配。分配统计在回调读取诊断时暂停，不覆盖对齐分配、直接 malloc、其他线程、显存或峰值驻留。`plain` 不安装观察器；`observed` 另检查同一帧的静态节点快照，并记录树构建、布局与平台发布、绘制及向渲染帧转发的四段 UI 时间。两条路径均不读回像素。没有观察器时四段字段缺席，不以零填充；界面转发也不是后端队列提交。

运行时先安装树再请求后端帧，未准入时可能重复前一步。探针记录每次成功回调对应的建树尝试数 `attempts`，重试不切换色板。回调间隔和分配包含这些尝试，观察器的四段时间只属于最后一次成功绘制；`retried_frames` 是发生过重试的帧数，不能作为失败提交数。

Windows 探针在计时前尝试取得[可见桌面测试租约](../tests/support/win32_desktop_test_support.hpp)。被其他测试占用或申请失败时返回 6，保留日志但不发布报告。等占用结束后换新目录重跑。此租约只协调遵守该约定的测试，不能排除其它应用遮挡或抢占。

单独验证占用处理时，对本地可信的新构建运行 `python -B scripts/dev/verify_benchmark_lease.py $exe`。传入 `lab_static_theme.exe`（两后端、两种负载、两种观察方式）或 `lab_vulkan_damage.exe`（逐像素验证和四种计时方式）。[父进程](../scripts/dev/verify_benchmark_lease.py)先独占同一租约，逐个要求子进程在 5 秒内仅打印忙提示并退出 6，输出程序哈希和各模式结果。如果其他测试已持有租约，父进程拒绝启动。不要和性能采集并行；占用测试本身不测绘制、GPU 性能或空闲时能否启动。

还可单独运行 `python -B scripts/dev/verify_benchmark_lease.py $exe --invalid-args`。按[固定参数表](../scripts/dev/probe_refusals.py)对静态主题、局部重绘或光学程序分别送入 6、4 或 6 种错误参数，每次只测传入的程序。仍由父进程持有租约，但此时必须在尝试申请租约**之前**退出 2，不得输出采样数据；收到忙提示说明错误参数被放过。静态主题参数数量正确但枚举值无效时应静默退出，其余情形检查完整用法提示。不能与 `--reserve`、`--mixed` 合用。

第 896 轮 Windows 实跑：第 796 版静态主题、第 800 版局部重绘和第 895 版光学程序的占用拒绝分别为 16、10、1 项，与各自原记录一致。错误参数另验 6、4、6 项，全部通过。这是三个既有程序的启动检查，不是同版性能对照。

[离线复算](../scripts/dev/compare_static_theme.py)不启动窗口，也不查询复算机桌面。按固定次序读取两组原始日志，核验退出码、输入、哈希和设备，再从日志重算每份报告。拒绝混用后端、设备、缩放、环境及不同对数。输出中的 `plain` 和 `observed` 各自按全部、奇数和偶数帧列出“切换减恒亮”的配对结果；两批没有交错，不能将它们相减当作观察器开销。自洽检查不能证明日志的外部来源，亦不能从编译命令反推完整链接图。

### 第 779 轮：Windows 静态主题实测

2026-12-26，同一份第 773 轮 MSVC x64 Release 程序。本机解锁、接交流电，Intel(R) Graphics、驱动 32.0.101.8826、LUID 77103、`software=0`，单屏 2560×1600、150%、系统报告 240 Hz。四组各 6 对独立进程，共 48 次启动、57,600 个计时帧，全部由原始日志离线复算。每个进程一次准入即收到首帧。以下均按恒亮 / 切换排列，时间单位 ms。

| 后端、观察设置 | 启动至首回调 | 回调间隔 P95 | P95 成对差（MAD） | 切换更低 | 有重试的帧 / 1,200 |
|---|---:|---:|---:|---:|---:|
| DX12，普通 | 128.130 / 119.718 | 24.64370 / 23.22015 | −0.08875（0.40670） | 3/6 | 919.5 / 926.5 |
| DX12，观察 | 126.327 / 128.037 | 26.33125 / 27.45065 | +1.33950（2.12390） | 2/6 | 911 / 970 |
| Vulkan，普通 | 279.663 / 268.712 | 12.91990 / 10.90170 | −0.31205（0.46985） | 4/6 | 0 / 0 |
| Vulkan，观察 | 273.090 / 264.066 | 13.00590 / 12.96100 | +0.30805（0.51535） | 2/6 | 0 / 0 |

两侧是各进程统计的中位数；成对差是逐对切换减恒亮再取中位数。首回调从应用创建前起算，不含装载。**没有一致的切换收益。** 不跨组推断后端快慢或观察器成本。没有测量静态空闲、物理出光或桌面合成器遮挡。

Vulkan 普通路径每进程计时期间两模式分配中位数均为 3,745,200 次、7,277,912,400 B。DX12 普通路径则分别尝试建树 2,136 / 2,151 次，累计请求 8,809,176,844 / 8,826,297,438 B。请求总量不是内存峰值。观察组恒亮时，成功尝试的 UI 构建、布局和平台发布、绘制、转发四段 P95 中位数分别为 DX12 的 21.30 / 887.95 / 1,229.25 / 602.75 µs 和 Vulkan 的 14.05 / 688.10 / 1,134.70 / 293.75 µs。分段分位数不能相加。应分开检查准入等待、重复发布和绘制命令分配，不能直接跳过用户回调或无障碍更新。

### 按准入次数拆分回调

给上述离线复算命令附加 `--admission`，会在核验日志、回执、设备与原报告后另输出 `admission`，不改变原采集格式。先算相邻回调间隔，再按每个进程内尝试 1 次、2 次、3 次及以上分组。每组列出帧数、暗色帧数及分配次数、请求字节和间隔的中位数。仅当一、二次两组都存在且提交命令数、绘制数、上传字节一致时，才报告该进程的二次减一次。结果按负载取进程差值的中位数，缺组返回 `null`，不拿第三次尝试补数。

第 780 轮复算第 779 轮原日志，DX12 每格有 6/6 个进程可比。Vulkan 的 24 个进程只有一次尝试的帧，没有差值。

| DX12 路径 | 普通分配次数差 | 累计请求字节差 | 回调间隔差（恒亮 / 切换） |
|---|---:|---:|---:|
| 普通 | +3,047 | +1,141,893 B | +9.4114 / +10.0809 ms |
| 观察 | +3,056 | +1,351,820 B | +11.826325 / +11.747450 ms |

两种色板负载的分配差值相同。这是按准入结果分层的关联，**不是随机分配的 A/B 实验**。间隔还含等待和唤醒，无法据此估算重复安装、平台发布各自耗时或优化上限。计时程序没有读回像素，计数不保证画面一致。

### 同负载跨版本对照

要验证 UIA 或绘制优化，用[双版驱动](../scripts/dev/measure_static_theme_versions.py)，不要拿两个不同时间的单版报告相减。先冻结两个构建，核对源差异、完整链接图与运行依赖。下例中 `$a`、`$b` 是两份不同的本机 Release 探针，`$dbA`、`$dbB` 是各自的编译数据库。输出目录必须不存在。

```powershell
$capture = "build/theme-versions-dx12-plain"
python -B scripts/dev/measure_static_theme_versions.py $a $dbA $b $dbB $capture dx12
python -B scripts/dev/measure_static_theme_versions.py $a $dbA $b $dbB $capture dx12 --verify
```

每块 8 个进程：恒亮 AB、切换 AB、切换 BA、恒亮 BA。默认重复 3 块（每种负载 6 对，可用 `--pairs` 指定 6–30 之间的偶数）。换 Vulkan 或加 `--observed` 必须另开目录，复算时参数一致。两版分别保持原来的恒亮、切换、切换、恒亮次序。每次启动前后复查两份程序、两份数据库和桌面环境。要求同一非软件设备、非零 LUID 和相同缩放，首帧、预热、计时期间逐帧均为 1,001 条提交、1,001 次绘制、0 B 上传。允许准入次数不同。

[统计](../scripts/dev/static_theme_version_samples.py)在每种负载内始终计算**候选 B 减基线 A**，保留首帧及稳态全部、奇、偶分组。报告 `summary.modes` 的 `attempts.one` 和 `attempts.two` 只比较两进程都有该组的配对，保留从 0 起的配对序号，不补零或挪用其他进程。尝试次数与亮暗分布可能相关，须同时看各进程每组帧数及暗色帧数。`--verify` [离线复算](../scripts/dev/static_theme_version_evidence.py)不启动程序或查询本机桌面，只使用显式指定的构建和固定次序的原始证据。三条编译命令、摘要和相同计数不证明链接来源、像素等价、物理出光或改动的因果收益。

### 同程序对照绘制列表预留

第 789 轮增加 `--reserve`，专门测试[有界容量提示](../src/ui/paint_reservation.cpp)。此时两个位置必须指向**同一份** EXE 和同一编译数据库，且需额外核对 `reservation.cpp` 的 Release 编译命令。未传此开关时仍要求两份不同的程序。先在不计时的独立进程中核对桌面占用拒绝，再启动配对：

```powershell
python -B scripts/dev/verify_benchmark_lease.py $exe --reserve
$capture = "build/theme-reserve-dx12-plain"
python -B scripts/dev/measure_static_theme_versions.py $exe $db $exe $db $capture dx12 --reserve
python -B scripts/dev/measure_static_theme_versions.py $exe $db $exe $db $capture dx12 --reserve --verify
```

保持上述交错顺序、工作量和分组；只给 B 进程增加末参数 `reserve`。A 的每帧和 B 的首帧在绘制入口都必须是空列表、零容量；B 其余帧必须是空列表、容量至少 1,001。预留失败可在运行时回退，但**拒收这一组测量**。B 的第一条主题记录必须是 `theme.reserve bytes=2097152`，A 不得出现。限额针对预留请求，不是容器容量、峰值或常驻内存的上限。

首帧包含可选历史表的建立；稳态只参考同窗最近一次成功帧的数量。分别报告每个后端、观察设置和场景的首帧、普通分配、回调间隔及准入分层；观察组的 `paint_ns` 包含预留。该对照不能测出增加实验代码对关闭路径的影响，也不能替代两版原生对照。

第 796 版 Windows x64 隔离 Release 复测：场景、轨迹、绘制存储 3/3 通过。每帧 1,001 条命令，新列表每次 18 笔普通分配共 3,690,441 B，已清空列表再追加为 0。实建探针的基线 8 种及预留 8 种启动在父进程占用租约时均仅输出忙提示并退出 6。没有运行有效计时帧，仍不默认启用预留。

## 仍待验证

- M0/C0：静态树与主题切换的其他操作系统原生采集、更多窗口情境及外部独立包消费。后续已实现 [M1 共享观测与定位首批](frame-observation.md)；真实像素、Shader、热更新、检查器、九类高级组件不在 R0 完成范围。
- P0：按[专项计划](superpowers/plans/2026-12-18-makepad-performance-size.md)做 5 对交错 A/B、30 次独立启动、60 秒空闲及分段 CPU/GPU 和内存采样。没有用本次单轮数据启用性能优化。
- B0：仍需历史链接归因、外置符号、可分发资源及许可清单、SDK /MD 外部消费、干净机器验证、ELF / Mach-O、Linux Vulkan 与 macOS Metal。本报告不代表安装包或 SDK 体积，也不是 CI 已批准预算。
