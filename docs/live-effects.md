# M3：Slang 源码热更新与绘制检查

[对齐计划](superpowers/plans/2026-12-18-makepad-devtools-alignment.md) · [S1 离线包](custom-effects.md) · [H1 参数](live-reload.md) · [检查窗](frame-inspector.md)

## 在 Windows 上试一次

从仓库根目录用 PowerShell 7 执行。需要 mcpp、MSVC、Python 3.12 和[编译工具](shaders.md)（Slang、DXC、spirv-val）。直接运行 `./scripts/dev/preview_effect.ps1` 会监视仓库里的示例。想自由改坏再修复，可先拷贝一份：

```powershell
$demo = Join-Path $env:TEMP ("cgpui-progress-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $demo | Out-Null
Copy-Item ./examples/component_lab/effects/progress.slang $demo
Copy-Item ./examples/inspector/progress.live.json $demo
Write-Host "Edit files in $demo"
./scripts/dev/preview_effect.ps1 -Source "$demo/progress.slang" -Live "$demo/progress.live.json"
```

1. 等待首个有效程序。洋红色是暂时没有可用效果，并不是 Shader 执行成功。在 A 窗口聚焦滑块，按右方向键至 75%。B 有独立滑块状态。
2. 在 `progress.slang` 中把 `? params.v[1] :` 改成 `? float4(1,0,0,1) :`，保存。两窗进度条变红，滑块不重置。`demo.gap` 及 `track` 等仍可在 JSON 中改；写死的红色不会再使用 `fill`。
3. 在返回表达式中制造语法错误，观察检查窗的错误位置、控制台输出和保持不变的画面。修复并恢复原表达式。若第一次编译就错，修复后也不必重启。
4. 在检查窗按 **F5** 获取当前成功帧，在右侧选择 Progress 或 Completion，按 **F6** 切换绘制命令。底栏展示的是截图对应的 UI 命令、裁剪、变换、透明度和来源，不是 GPU 指令。**Tab** 切换目标。关闭 A 退出程序和监听器。

[入口脚本](../scripts/dev/preview_effect.ps1)通过仓库构建脚本获取本次 Release 产物。也可以直接执行 `python scripts/dev/watch_effect.py <源文件> --inspector <lab_inspector.exe> [--live <配置>]`。只使用预打包程序时仍用 `--effect`，不需要安装或者启动编译工具。

Windows 预览、`-Probe`、`-Probe -Measure` 都可加 `-EffectTarget dx12` 或 `-EffectTarget vulkan`，选择 v2 并只运行该后端。默认仍生成双目标，探针串行检查两个后端。

## macOS 预览与双窗回归

Apple Silicon 原机待验。使用 mcpp、原生 SDK 和支持 Metal 目标的 Slang，脚本自动指定 [CGEF v2 Metal](custom-effects.md#固定后端与-metal)。不需要 DXC、spirv-val 或指定 `CGPUI_RENDERER`。

```sh
export MACOSX_DEPLOYMENT_TARGET=26.0
python3 -B scripts/dev/preview_effect.py --system cocoa --probe
python3 -B scripts/dev/preview_effect.py --system cocoa --probe --measure
```

交互预览去掉 `--probe` 和 `--measure`，可用 `--source` 和 `--live` 指向自己的副本。报告的 `requested_target` 是本次请求的打包模式，不是设备证明；检查实际窗口系统、后端与像素。只改 JSON 时复用已编译包。不要把双目标与单目标的 50 次保存耗时混为一组。

## Linux 预览与双窗回归

在 Linux x86_64 的 Vulkan 桌面会话使用 [preview_effect.py](../scripts/dev/preview_effect.py)。先按[构建文档](getting-started.md)准备 mcpp 与 GCC。默认双目标包需要 Slang、spirv-val 和 DXC。加 `--target vulkan` 则只编译 SPIR-V，无需 DXC。用临时副本重复上面的保存、改坏和恢复操作：

```bash
demo=$(mktemp -d)
cp examples/component_lab/effects/progress.slang examples/inspector/progress.live.json "$demo/"
python3 -B scripts/dev/preview_effect.py --system wayland --jobs 2 \
  --source "$demo/progress.slang" --live "$demo/progress.live.json"

# 在已有 Wayland 会话中用独立的 Xvfb 提供 X11；单系统可直接指定 x11 或 wayland。
xvfb-run -a -s "-screen 0 1920x1080x24" python3 -B scripts/dev/preview_effect.py \
  --probe --system both --measure --jobs 2
```

交互预览一次只选一个窗口系统。脚本通过仓库构建入口定位此次 Release 产物，不复用猜测路径下的程序。探针模式只写自己的临时源，去掉 `--measure` 检查六个步骤与换窗，同时核验[时间线](frame-inspector.md#i3-时间线预览)对应的两窗帧、按键消费和重载决策。测量模式锁定关闭时间线，避免把检查窗额外绘制混入保存计时；两种模式的报告不得互换。两个系统依次运行，失败即停止。输出在 `build/devtools/runs/<时间戳>-vulkan-<系统>/`。

[原生检查](../tests/devtools/shader_capture.hpp)从窗口句柄识别实际系统，核对 A、B、检查窗和替换窗，不以启动参数作证。A/B/C 还核对渲染后端、适配器信息和回退状态。[报告解析](../tests/ci/live_effect_report.py)检查两个窗口的成功帧号、错误批次保留和修复版本、替换窗的实际蓝色样本。只读回应用渲染结果，不取桌面像素；软件 GPU 和注入输入均不计作物理验收。

## 同版双窗对照

第 814 轮新增[同版检查器](../tests/ci/live_effect_matrix.py)。它会打开可见窗口并多次调用本地编译工具。使用空闲桌面，先只构建一次，再把本次 Release 的 `lab_shader_probe` 绝对路径传给检查器。不要把不同版本或不同机器上的单组报告合并。以下是复验方法，不是本版已通过的记录。

```powershell
./scripts/dev/build.ps1 --release -j 1 -p tests/devtools
if ($LASTEXITCODE) { throw "build failed" }
# $probe 对应本次构建 bin/tests-devtools/lab_shader_probe.exe
python -B scripts/dev/verify_benchmark_lease.py $probe
if ($LASTEXITCODE) { throw "H2 probe did not honor the Windows desktop lease" }
python -B tests/ci/live_effect_matrix.py $probe --system win32 --output build/devtools/h2-run-01
if ($LASTEXITCODE) { throw "H2 comparison failed" }
```

Linux / macOS 用 `bash scripts/dev/build.sh --release -j 1 -p tests/devtools`，再用 `python3 -B tests/ci/live_effect_matrix.py "$probe" --system x11 --output build/devtools/h2-x11-01`。Wayland 和 Cocoa 分别传 `wayland`、`cocoa`，每次给出一个不存在的目录。完整 Linux 对照需要 DXC；Cocoa 的正常组仅编 Metal，错目标组另需 Slang 的 SPIR-V 支持和 spirv-val。

第 815 版起，Windows 端在创建会话和窗口前尝试独占同一桌面测试锁，已有测试持有时立即退出 6，不排队计时。[占用检查](../scripts/dev/verify_benchmark_lease.py)由另一个进程持锁，依次检查两个后端的 6 种启动组合。只使用未写入的临时监视路径，不把占用退出当作窗口测试。

单次生产轮询内，查询版本、编译和验证工具[共用 30 秒期限](../tests/ci/live_effect_process.py)，并受普通组 180 秒、计时组 600 秒的剩余时间限制。第 816 版起，预算从准备输入前开始，覆盖事件队列、等待退出和生成用例报告；超时只清理本次子进程，不生成成功矩阵。工具超时、版本查询退出非零或版本为空都不能算计划内的语法错误。该期限不影响正常离线构建。无可用窗口时，在工具链齐全的机器设置 `CGPUI_TEST_EFFECT_TOOLS=1`，运行 `python -B -m unittest discover -s tests/ci -p live_effect_tools_fixture_test.py -v` 可单验真实生产者；不能据此认定渲染器已拒绝错误目标。

| 原生窗口 | 每个后端的正常打包方式 | 独立预建反例 | 进程 / 计时保存 |
|---|---|---|---:|
| Win32 DX12、Vulkan | 各自 v1 双目标、v2 单目标 | 两后端互换 | 10 / 200 |
| X11 或 Wayland Vulkan | v1 双目标、v2 Vulkan | v2 DX12 | 各 5 / 100 |
| Cocoa Metal | v2 Metal | v2 Vulkan | 3 / 50 |

- **编译失败**：正常组一次开时间线、一次关闭后计时。两个进程各自跑完六步 `1,1,2,3,3,5`。第 816 版起，[固定编辑](../tests/ci/live_effect_edits.py)在 `color.slang:1:36` 留下多余分号，要求对应语法诊断，不接受包装层、工具链或其他文件错误。[回滚核对](../tests/ci/live_effect_syntax.py)要求 r4 只发布诊断，r3 包和回执原样保留，r5 同一编译器和目标恢复，再写入 `syntax.json`。记录阶段编译器原始退出码；信号终止或 Windows 高位异常码单列为 `abnormal_exit=true`。即使先报对语法位置并成功恢复，也只说明预览隔离有效，不说明编译器稳定。计时组再核对 r6–r55 双窗帧号，逐组重算 P50、P95，不汇总跨后端百分位。
- **逐次发布核对**：第 836 版起，每次收到两窗确认后先停表，再在下一次写入前重读 CGL1、程序包、回执和源码。r6–r55 的偶数版本必须复现 r3 红色，奇数版本必须复现 r5 修复结果，间距均为 20。除版本号外，各项证据都要与对应基准一致，且两组程序必须不同。`timings.json` 每个样本记录 `package_sha256`，矩阵再按顺序复核；旧版缺摘要的报告不能补算为本版通过。该核对验证发布内容，不是 50 次逐帧像素读回。
- **设备预建拒绝**：单开进程，不改渲染器、不伪造字节码。r4 用另一个目标[正常打包并发布](../tests/ci/live_effect_rejection.py)，同时把间距改为 8。要求[当前活动窗口的后端错误](../tests/devtools/shader_rejection.cpp)、零行列、时间线的拒绝记录、原程序和两个 r3 红色画面、间距 20、焦点和进度都保持，随后以正确目标恢复到 r5 并换窗。这是目标不兼容，不是实际掉卡或驱动内存不足。
- **核对失败批次**：第 837 版起，两条拒绝路径都核对监督器实际尝试的快照、磁盘输入和固定编辑。r3 / r4 / r5 的间距必须为 20 / 8 / 20，入口不能变化。语法错误仅发布诊断，不能从错误消息推断同时改过间距。错目标候选必须沿用 r3 的红色源码，拒绝确认和第四步检查之间也不能被替换；矩阵再与同目标时间线组的 r3 依赖摘要比对。
- **输出**：临时目录回收前[核对实际发布](../tests/ci/live_effect_package.py)的 CGL1 正文、配置、包版本和阶段、回执及源码摘要，另存反例包的摘要。以[同一比较组](../tests/ci/live_effect_comparison.py)内的程序、编译器版本、源、公共阶段、适配器名称、缩放和视口为准。任一异常停止；只有退出 0 且有完整 `matrix.json` 才接受。软件适配器不参与本组，应用内输入和读回始终是 T2、`physical=unverified`。

## 一次保存如何生效

- [监督脚本](../scripts/dev/watch_effect.py)只跟踪一个可信的 Progress 源入口及可选 JSON。每次轮询读取[依赖快照](../scripts/dev/effect_sources.py)，比较内容，稳定 100 ms 后才处理。只改 JSON 复用已编译字节。源文件或任一依赖变化时，用同一份快照重新打包所选目标的全部阶段；完成后再次核对全部输入，落后的结果不发布。无网络服务，不扫描目录。
- 每个监督器只保留上一份完整快照的 include 解析结果。仍逐个解析路径、打开文件、读取到末尾并核对预算，内容完全相同时才复用依赖列表，不依赖时间戳或文件长度。从 4 KiB 开始按需读取，每次最多 64 KiB；短读继续，超过预算一个字节即拒绝。单次打包不跨构建保留快照。
- 可写 `#include "palette.slang"` 或 `#include "colors/track.slang"`。路径从当前源文件的父目录解析，仅接受英文数字、下划线和连字符组成的相对路径段；禁止父级、越界、循环和其他指令。最多 32 个文件、16 层、合计 512 KiB。配置最大 16 KiB；删除配置恢复默认，删除 Shader 或 include 则保留旧版。
- 每次启动使用独立临时目录。一条 `CGL1` 记录包含小端 u64 revision，随后是五个小端 u32：行、列、JSON 长度、包长度、错误长度。成功负载为 JSON 与完整 `CGEF` 包，失败仅为诊断文本。临时文件写完后原子替换。[EffectFeed](../src/devtools/reload/effect_feed.cpp)在工作线程只解析更新的版本，校验尺寸、配置和包，同包复用句柄。无效的魔数或不完整头不入队。只读自己监督脚本生成的本地记录，不加载外部不可信字节码。
- [预览绑定](../examples/inspector/live_progress.cpp)在 UI 线程的帧间定时回调中，先对[所有活动 Progress 窗口](../examples/inspector/prepare_progress.cpp)分别调用 `Renderer::prepare_effect` 并核对设备代际。任一失败不改变视图、应用主题、参数或成功 revision。全部就绪后同一回调先更新句柄、参数和版本，再统一请求重绘。每窗单独确认成功帧，不保证两个显示器同时呈现。候选预建不提前销毁在途帧的管线，失效缓存按后端围栏和设备生命周期回收。
- [绘制采集](../src/ui/observation/paint_trace.cpp)默认关闭。检查窗显式开启，限制每帧 4,096 条，Progress 只标记进度条和滑块。`demo.gap` 标出场景默认、应用主题或窗口主题；未标记的命令不猜来源。历史样本没有 GPU 句柄，不会阻止程序退役。
- 本批只针对上述单场景。源文件路径由启动参数显式给出，不从 JSON 执行路径。没有任意 C++ 代码替换、通用多效果注册表或自动推导所有元素的来源。[Grid 轨道检查](frame-inspector.md#i2-grid-轨道检查)为独立入口，不与 Progress 热更新混用。通过预建之后出现的真实设备丢失和呈现错误仍走原渲染器处理路径，不作为成功热更新。

## 复测

```powershell
$env:CGPUI_TEST_EFFECT_TOOLS = '1'
python tests/ci/pack_effect_test.py
python tests/ci/watch_effect_test.py
./scripts/dev/test.ps1 --profile release -p tests/devtools -p tests/ui-testing -p examples/component_lab
./scripts/dev/test.ps1 --profile release -p tests/ui frame_observation frame_capture effect_submission
./scripts/dev/test.ps1 --profile release -p tests/architecture live_effect_structure frame_observation_structure custom_effect_structure
./scripts/dev/preview_effect.ps1 -Probe
# 额外 50 次保存 / 后端：
./scripts/dev/preview_effect.ps1 -Probe -Measure
```

[联合驱动](../tests/ci/live_effect_probe.py)在临时副本中修改 include 和 JSON；[原生程序](../tests/devtools/native_shader.cpp)按两窗成功帧及截图确认每一步。脚本会故意制造一次 Slang 语法错误和一次像素不匹配；必须确认错误被拒绝、修复成功且差异报告内容符合预期，才算通过。另用 [TestApp](../tests/devtools/live_progress_test.cpp) 验证不支持预建时整批拒绝，不向 GPU 提交伪造字节码。

2026-12-19，Windows x64 Release，Intel(R) Graphics，`software=0`，600×360 设备像素，缩放 1.5。两个后端均验证：

| 操作 | 成功版本 | 断言 |
|---|---|---|
| 初始和注入右方向键 | r1 → r1 | A 从 25% 到 75%，局部 (60,10) 蓝 → 绿 |
| 仅改间距 | r2 | 10 → 20，保持焦点、程序实例和 100×20 进度条 |
| 修改 include | r3 | 两窗变红，绘制归属仍为 demo/bar |
| 同批错误 include 与间距 8 | 保持 r3 | 拒绝 r4，仍为红色、间距 20，错误定位到 color.slang 第 1 行第 36 列 |
| 修复 include | r5 | 两窗恢复绿色，不重启 |
| 打开 C 后关闭 B | 保留试验最后版本 | B 旧票据仍为 75%，新请求不可用；C 新票据为 25% |

最后一步保留应用主窗 A，轮换附加窗口 B、C；不验证关闭主窗后继续运行。报告写入 `build/devtools/runs/<时间戳>-<后端>/`，含 `report.json` 和 `expected.png`、`actual.png`、`diff.png`。故意在蓝色轨道内按逻辑坐标取 8×8 样本与红色比较，容差 2/255，恰好 64 点不同。它是局部失败示例，不是整窗金图。输入为 TestContext，输出是硬件窗口读回，属于 **T2**，非物理端到端。

### 保存到观察到两窗成功帧

联合步骤预热后交替编辑 include 50 次。计时从写入前到外部驱动收到同一新 revision 的双窗成功帧确认，包含写盘、防抖、四阶段编译、管线预建、UI 调度及轮询开销；计时段不用逐帧截图。各后端都检查 50 个版本和两个窗口成功帧号严格递增，取升序第 25 和第 48 个值。

| 后端 | P50 | P95 | 本机运行目录 |
|---|---:|---:|---|
| DX12 | 968 ms | 1,453 ms | `20261219T030339.759014Z-dx12` |
| Vulkan | 1,141 ms | 1,204 ms | `20261219T030440.581228Z-vulkan` |

本机两组 P95 均低于 2 秒初始目标。计时不是 GPU 时间或显示延迟；未锁定系统负载、温度、编译器缓存或窗口前后台。Slang `2026.1-52-gc8ddf20bb` 处理故意写坏的语法时输出错误后退出码为 3221225477；该异常在独立工具进程内，未提交候选，预览保持有效。此表只含当时的 Windows 测量；Metal、真实设备丢失及完整 T4/T5 另验。

### 2026-12-21 Linux 窗口和保存复测

WSL2 Arch x86_64，mcpp 2026.11.21.1，GCC 16.2.1 Release，Vulkan llvmpipe（LLVM 22.1.8，`software=1`），100%，实际 400×240。通过 [Linux 入口](../scripts/dev/preview_effect.py)运行一次 `--probe --system both`，再单独运行一次 `--probe --system both --measure`。本机筛选后的证据在 `build/devtools/r5/m4-linux-01/`。以下是两个不同系统各自的结果，不与 Windows 合并。

| 系统 | 时间线开，六步和换窗 | 时间线关，另测 50 次 | 保存到两窗确认 P50 / P95 |
|---|---|---|---:|
| X11 / Xvfb | `20261221T023051.471764Z-vulkan-x11` | `20261221T023110.470454Z-vulkan-x11` | 624.559 / 649.571 ms |
| Wayland / WSLg | `20261221T023053.935126Z-vulkan-wayland` | `20261221T023144.113212Z-vulkan-wayland` | 623.935 / 648.530 ms |

- 两套流程均核对 `1, 1, 2, 3, 3, 5` 和两窗递增帧号。故意破坏 include 时，外部 Slang 编译进程报告 1:36 后异常退出（−11），预览保留 r3；修复后提交 r5。计时另核对 r6 到 r55 无断档，第一对确认帧也必须晚于恢复帧。换窗后保留 B 的 75% 旧票据，C 的 25% 与 64 个蓝色样本均正确。Wayland 不依赖系统自动暴露新窗口，显式请求 C 首绘后再申请读回。
- [时间线核对](../tests/devtools/shader_timeline.hpp)发现子窗错误派发广播唤醒，会挤掉全部 128 条有效记录。已由[运行时](../src/ui/runtime_event_windows.cpp)在子窗口输入派发前排除唤醒，保留根窗口调度，见[回归测试](../tests/ui/window_runtime_wakeup_broadcast_test.cpp)。检查窗和 Shader 探针仍使用应用内事件，不代替真实键鼠、物理 GPU、桌面截图或显示器端到端测量。

### 2026-12-21 Windows 回归

Windows x64 Release（Intel(R) Graphics，`software=0`，150%，600×360）。`./scripts/dev/preview_effect.ps1 -Probe` 在 DX12、Vulkan 均通过带时间线的六个双窗检查点、故意坏的 r4、恢复 r5 和换窗读回。对应本机目录为 `20261221T023606.062892Z-dx12`、`20261221T023610.126519Z-vulkan`。两后端的 `lab_inspector --smoke` 也验证了时间线单独的呈现帧。正常启动测试窗口，不要向窗口程序传启动隐藏标志（隐藏启动 DX12 曾未收到预期帧，超时未计通过）。本次只复测功能，不沿用前次的计时当新结果。锁屏下的渲染器读回不是桌面可见性回归。

### 未开启预览的体积与分配

用[相同构建和打包口径](component-lab-baseline.md#比较两次发布体积)对比 `20261219T024314.193513Z`（M2c）和 `20261219T030925.896725Z`（M3），复核两批 EXE、ZIP 和哈希。五个消费者在 DX12、Vulkan 都启动成功，直接 DLL 导入均未变化，未触发本次 65,536 B 初始评审线。保留 M2b 相对 M2a 的历史超限调查。

| 消费者 | M3 EXE / 暂存目录 B | 相对 M2c 增量 B | M3 ZIP B |
|---|---:|---:|---:|
| lab_empty | 1,663,488 | +1,024 | 761,909 |
| lab_button | 1,723,392 | +2,048 | 788,546 |
| component_lab | 1,711,104 | +3,072 | 783,780 |
| hello_window | 2,059,264 | +4,096 | 960,400 |
| example_workbench | 1,869,824 | +2,048 | 857,578 |

普通 Progress 每后端预热 120 帧再采 1,200 帧。每帧普通分配次数 / 字节 P50 与 M2c 相同：DX12 615 / 203,119 B，Vulkan 550 / 246,177 B；稳态字形与图像上传合计均为零。并行变更未隔离，不能据此归因于单项功能。未包含外部编译工具、预览进程和开启 I2 后的开销。
