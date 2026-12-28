# CGPUI Studio · 多组件工作台

[lab_studio](../examples/studio/main.cpp) 把八个面板放进同一个 [Dock](dock.md)，用于复现[组件计划](superpowers/plans/2026-12-18-makepad-components.md)中的切组、浮动、恢复和资源竞争。每个面板只有一份模型，换组不会新建文档。它是独立示例，不是 SDK 默认入口，也不是[日期联动账本](ledger-workbench.md)。

## 启动

从仓库根目录运行，工具链见[平台依赖](platform-dependencies.md)。Windows PowerShell：

```powershell
./scripts/dev/build.ps1 --release -j 2 -p examples/studio -p tests/studio
mcpp run --release -p examples/studio lab_studio
```

主窗初始大小为 1200 × 690 逻辑像素。**无需准备文件即可打开**；未配置时 PDF 和视频显示提示，不会用假内容代替。交互试用前确保没有设置 `CGPUI_EXIT_AFTER_FIRST_FRAME`，否则只显示首帧就退出。

| 快捷键 | 可见面板 | 可以试什么 |
|---|---|---|
| Ctrl+3 | [Data grid](data-grid.md) 和 [Signal](charts.md) | 百万行 × 千列生成表，点表头排序，F 过滤偶数 ID。Ctrl+Tab 切到图表，空格追加 4,096 点，上下键缩放。 |
| Ctrl+4 | [Markdown](markdown.md) 和 [PDF](pdf.md) | 编辑内置笔记，F6 在源码与预览间切换。点击 PDF 后按 C 切换连续阅读，End 到末页，Home 回首页。 |
| Ctrl+5 | [地图](maps.md)、[视频](media.md) 和 [3D](scene3d.md) | Ctrl+Tab 切换窗格。地图与 3D 中按 N / Shift+N 分别浏览可见要素与模型网格，PgUp / PgDn 缩放当前视图，Esc 清除选择。视频用空格播放或暂停。 |
| Ctrl+6 | 地图和 PDF | N / Shift+N 循环选择可见地图要素。Ctrl+Tab 切到 PDF，按 T 选字，再用 Ctrl+A 选当前页、Shift+PgDn 扩选下一页、Ctrl+C 复制。若从播放中的视频切来，再按 Ctrl+5 应继续播放；若原来暂停，则仍暂停。 |
| Ctrl+7 | [日期区间](dates.md) 和 Markdown | 今天固定为 2024-02-28。先点 28 日、再点 29 日，切组再回来检查区间和笔记。选日期不会过滤表格或改写笔记。 |
| Ctrl+8 | [Markdown 与 Signal](#笔记与信号同帧压力) | 左侧 Shift+方向键选文字，Ctrl+Tab 切到右侧后同一组按键[查看图表原始点](charts.md#键盘查阅原始样本)。空格追加 4,096 点，↑ 放大到历史区间。再切回笔记按 Ctrl+Z，图表数据不会撤销。 |

点击内容或标签后按 Ctrl+F 浮出当前页，Ctrl+M 回停，Ctrl+Shift+Home 收回全部浮窗。双击标签或按 Ctrl+Enter 放大、还原当前组。窗格太小时先放大；视频至少需要 430 × 240 逻辑像素。拖动时先松手或取消，再切组。Ctrl+3 至 Ctrl+8 会重新应用单窗布局，改变已有的分栏和浮窗。

放大或还原时，仍挂在原窗口的控件按[原字段](../tests/studio/maximize_focus_test.cpp)恢复焦点。比如在「结束日期」输入一半时放大，接下来仍输入结束日期；在 Markdown 查找框里还原窗格，下一次输入不会写进正文。切换到另一窗格、隐藏或浮出不沿用这个规则。

在 Ctrl+7 的日记组里缩小窗口，左侧日期可能先于右侧笔记变得不可用。原来正在查找时，仍可在右侧查找框接着输入。原来正在编辑日期时，焦点退到[左组标签条](../tests/studio/hidden_focus_test.cpp)，不会因为旧控件编号被复用而跳进笔记预览。日期草稿保留，已取消的输入法预编辑不写入笔记。

分隔条获得焦点后，按 Home 将左栏缩至最小，再连续按 Shift+→ 扩宽。即使中途日期恢复显示，下一次按键仍调整栏宽，不会改动日期。键盘焦点在两次绘制之间转移时，宿主先同步编辑器，再分派输入法返回的结果。

八个标签不可关闭。Ctrl+Shift+1 / 2 存入会话内布局槽，Ctrl+1 / 2 还原，Ctrl+0 重置布局。**本示例没有文件保存入口**，不接收 `--layout`，Ctrl+S / Ctrl+O 不能保存或载入工作台。退出后笔记、选区和布局不会持久化。Wayland 的窗口放置由合成器管理，跨窗操作用命令，不依赖全局坐标。

笔记中按 F3 打开[查找替换](markdown.md#查找替换)，Ctrl+H 切到替换框，只有字段获得焦点时 Ctrl+Shift+Enter 才执行全部替换。Ctrl+F 仍将当前页浮出，Ctrl+Enter 仍放大或还原当前组。查找词、替换词与文档分别撤销，Esc 关闭面板再按 Ctrl+Z 可撤销整批替换。

在 Ctrl+7 的笔记预览里反向选中两条任务，按 Ctrl+J、Ctrl+K、Ctrl+Shift+T 试用[多行编辑](markdown.md#多行列表与引用)。Ctrl+F 浮出笔记，F6 回到源码，按三次 Ctrl+Z。Windows 和 Arch WSL2 的 [TestApp 回归](../tests/studio/journal_test.cpp)核对浮窗归属、全文、选区方向和闰日区间，确认批量修改没有触发 Dock 放大。这不是物理跨屏拖动测试。

笔记预览中的 **Ctrl+Shift+G** 切换[代码围栏](markdown.md#跨段代码围栏)。同一回归也在浮窗里把两行任务包成代码块，切源码栏撤销，核对反向选区；随后按 Ctrl+Shift+M 仍然移动标签到另一窗口，原文、重做历史和日期选择不变。

浮窗里的笔记同样支持[链接与图片编辑](markdown.md#链接与图片编辑)。在第 7 行的链接上按 Ctrl+Shift+N 选文字，Ctrl+Shift+P 选地址。再按 F6 和 Ctrl+Shift+M 回主窗，原地址选区随笔记移动，不打开链接。

## 笔记与信号同帧压力

在 1200 × 690 逻辑窗口中按 Ctrl+8，左侧 52% 是万块 Markdown 源码与预览，右侧为百万点图表。无需配置 PDF、媒体或网络。[TestApp 回归](../tests/studio/stream_test.cpp)验证焦点和空格归属、切换编辑器时丢弃旧 IME 提交、切组、缩小和恢复到 200% DPI 后保留撤销历史与图表视口。它不代替系统输入法或实机 DPI 变化。

[原生探针](../tests/studio/stream_main.cpp)从默认数据组进入 Ctrl+8。保持笔记焦点，交替在首行标题插入“海湾 · ”与撤销，各模式预热 5 对、计时 30 对。[每帧](../tests/studio/stream_probe.cpp)核对相同窗口、设备及其代际、连续成功呈现序号、两栏文本、光标、末块 ID、图表摘要与实际上传请求，最后逐字节核对文档。各模式独立启动：

- `control`：图表保持 100 万点全景，不追加。
- `history`：固定显示原始索引 125000–374999，每次输入前在 UI 线程追加 4,096 点，不让图表抢焦点。
- `full`：同样追加，始终显示全域，每帧上传整张位图。
- `compact`：和 `full` 相同的数据与视口，打开[分条上传](charts.md#全景曲线的分条上传)。普通示例未开启，也不自动追加。三种追加模式均在 70 帧后达到 1,286,720 点。

这个布局只有一处图像来源，因而能逐帧[核对渲染器提交](../tests/support/native_plot_transfer.hpp)：计划与实际工作量一致，无丢弃，图像字节等于本帧请求，字形另计。不能把这个归因套到带 PDF 或地图的多图布局。

```powershell
$old = $env:CGPUI_RENDERER
$run = New-Item -ItemType Directory -Path "build/stream-$(Get-Date -Format yyyyMMdd-HHmmss)"
$modes = 'control','history','full','compact'
try {
  foreach ($backend in 'dx12','vulkan') {
    $env:CGPUI_RENDERER = $backend
    foreach ($round in 0..3) {
      foreach ($j in 0..3) {
        $case = $modes[($round + $j) % $modes.Count]
        mcpp run --release -p tests/studio lab_studio_stream -- $backend win32 $case *> "$run/$backend-$case-$round.log"
        if ($LASTEXITCODE) { throw "$backend $case failed" }
      }
    }
    $logs = (Get-ChildItem "$run/$backend-*.log").FullName
    python -B scripts/dev/studio_stream_report.py --compact --backend $backend --system win32 @logs
    if ($LASTEXITCODE) { throw "$backend log check failed" }
  }
} finally { $env:CGPUI_RENDERER = $old }
```

Linux 示例：`CGPUI_RENDERER=vulkan CGPUI_LINUX_BACKEND=x11 mcpp run --release -p tests/studio lab_studio_stream -- vulkan x11 full`，Wayland 两处都改为 `wayland`。macOS 参数为 `metal cocoa full`。除了退出码，还要核对唯一成功行中的 `source=restored`，尤其是 Cocoa 可能在退出应用时直接结束进程。[离线汇总](../scripts/dev/studio_stream_report.py)拒绝失败或超时记录、重复结果、模式数量不等、混用设备或尺寸、字节数不符等情况；它不能追溯进程退出码。

计时从**本次模型追加之前**（对照组从输入前）到对应成功帧的 after-frame 回调入口，含信号计算、注入输入和渲染等待。另报 UI 构建阶段 `*_build`，其中包括图表查询和栅格化，但不包括模型追加。与[无窗 CPU 成本](charts.md#追加与重绘成本)不是同一口径，不是 GPU 计时或物理出光延迟。

### 2026-12-21 · 同帧复测

每条窗口路径按轮换顺序跑三轮，每轮三个独立进程，共 36 次。以下为每个进程 30 对计时样本的 P50 / P95，再分别取三轮中位数（毫秒）。不合并原始样本，不把各阶段的分位数相减。本机另有构建活动，不能据此比较后端优劣或批准发行基线。

| 路径 | 模式 | 插入 | 撤销 | 插入时 UI 构建 | 撤销时 UI 构建 |
|---|---|---:|---:|---:|---:|
| Win32 DX12 | control | 13.15 / 20.79 | 13.82 / 21.41 | 0.20 / 2.56 | 0.22 / 1.81 |
| Win32 DX12 | history | 13.77 / 19.57 | 13.77 / 18.31 | 0.19 / 2.00 | 0.20 / 1.55 |
| Win32 DX12 | full | 13.23 / 15.90 | 13.36 / 17.09 | 4.90 / 6.07 | 5.10 / 6.72 |
| Win32 Vulkan | control | 4.12 / 8.77 | 4.23 / 6.29 | 1.33 / 3.35 | 1.48 / 3.07 |
| Win32 Vulkan | history | 4.05 / 7.15 | 4.10 / 6.03 | 1.21 / 3.17 | 1.24 / 2.50 |
| Win32 Vulkan | full | 9.22 / 12.71 | 9.36 / 13.69 | 4.63 / 6.68 | 4.71 / 5.47 |
| WSLg X11 Vulkan | control | 4.07 / 6.09 | 3.90 / 5.38 | 0.08 / 0.11 | 0.07 / 0.11 |
| WSLg X11 Vulkan | history | 4.19 / 6.50 | 4.22 / 6.28 | 0.07 / 0.16 | 0.06 / 0.09 |
| WSLg X11 Vulkan | full | 8.53 / 10.38 | 8.73 / 10.54 | 2.23 / 2.60 | 2.29 / 2.66 |
| WSLg Wayland Vulkan | control | 3.86 / 5.53 | 3.80 / 4.92 | 0.07 / 0.10 | 0.06 / 0.10 |
| WSLg Wayland Vulkan | history | 3.81 / 5.95 | 3.86 / 6.08 | 0.06 / 0.11 | 0.06 / 0.10 |
| WSLg Wayland Vulkan | full | 7.67 / 10.09 | 7.65 / 9.49 | 2.19 / 2.48 | 2.20 / 2.63 |

所有进程都完整恢复原文，每次最多重解析 1 块、重新投影 1 行。除初始布局外，静态和历史模式均无新增图表上传请求。全景横轴随追加数据改变，含预热的 70 帧都请求整图：Win32 Intel Graphics 150% 是 719 × 816，共 164,277,120 B；WSLg llvmpipe 100% 是 480 × 544，共 73,113,600 B。两者均为**每次运行的请求量**，不是驱动实传字节。全景模式的 UI 构建耗时在四条路径上都增加，DX12 端到端 P95 却未同向增加。

原始日志与汇总在 `build/devtools/r5/m4-stream-{dx12,vulkan}-*-15-?.log`、`m4-stream-{dx12,vulkan}-15.json` 和子目录 `m4-linux-05/stream-{x11,wayland}-*-15-?.log`、`stream-{x11,wayland}-15.json`。

### 分条上传与同帧校验

不加 `--compact` 仍汇总前三组。加上时必须四组等量；每条 `compact` 记录列出 70 帧的图像字节，逐项须为正、512 B 对齐、不超过整图的 75%，合计须吻合，同路径各进程的序列也须一致。若窗口尺寸等条件导致回退，探针应失败，而不是把整图算作分条样本。

第 164 轮四条路径各按上面的顺序轮换 4 次，共 64 个独立进程。以下是**每进程含预热 70 帧**的图像有效载荷，不是总线流量或硬件延迟。静态及历史组均无新增图像上传。两种全景组均上传 70 次，所有进程逐字节恢复原文，每次最多重解析 1 块、投影 1 行。

| 路径 | 绘图区 | 整图 B | 分条 B | 减少 |
|---|---:|---:|---:|---:|
| Win32 Intel Graphics 150% · DX12 / Vulkan | 719 × 816 | 164,277,120 | 76,529,152 | 53.41% |
| WSLg llvmpipe 100% · X11 / Wayland Vulkan | 480 × 544 | 73,113,600 | 38,101,504 | 47.89% |

严格校验曾查出双栏各为 5 个空行发出无字形的文本命令，计划比提交多 10 条。现在[只省掉空文本](../src/markdown/workspace_paint.cpp)，行高与光标仍保留。另在 [TestApp](../tests/studio/stream_test.cpp) 覆盖同窗口隐藏 122 帧、中途仅布局未绘制，以及切回后不重建几何、只补传一次。短暂切组仍复用缓存。

原始记录：`build/devtools/r5/c3-stream-{dx12,vulkan}-*-164.log` 和 `m4-linux-05/c3-stream-{x11,wayland}-*-164.log`，汇总为同目录 `c3-stream-路径-164.json`。这是程序注入的成功帧回归，未使用逐进程会话预检；不据此批准性能基线。

## 配置 PDF 和视频

只打开可信本地文件。自行准备与进程架构匹配的可信 PDFium 动态库，将下面的占位路径换成实际绝对路径；[PDFium 在进程内运行](pdf.md)，没有文档沙箱。生成样本不需要 PDFium。首次生成时选用不存在的文件和目录；已有样本可跳过两条生成命令。

```powershell
mcpp run --release -p examples/pdf lab_pdf -- --create-fixture studio-atlas.pdf
python -B scripts/dev/media_fixture.py --output studio-media
$env:CGPUI_PDFIUM = (Resolve-Path 'C:\your-approved-runtime\pdfium.dll').Path
$env:CGPUI_PDF_FIXTURE = (Resolve-Path ./studio-atlas.pdf).Path
$env:CGPUI_MEDIA_FILE = (Resolve-Path ./studio-media/sync.avi).Path
mcpp run --release -p examples/studio lab_studio
```

- 交互示例可换用其他受支持的本地文件；下方探针要用 **300 页 Solar Atlas**，会检查末页的特定红色色块。启用媒体检查时，各平台均需至少 2 秒且同时含音轨、视频轨的文件。建议使用生成的 6 秒 `sync.avi`，不能用 `sync.wav`。这里的 `CGPUI_MEDIA_FILE` 指向文件，不是媒体测试目录。
- Windows 使用 Media Foundation 和 XAudio2；Linux / macOS 使用 [DIB 或 Motion JPEG AVI](media.md#motion-jpeg-avi)，分别接 PulseAudio / [Core Audio](media.md#macos-本地播放)，不链接独立播放器的音频文件读取器和设备列表模块。初始暂停。Studio 在[控件](../examples/studio/playback.cpp)禁用静音、音量操作，在[输出端](../examples/studio/playback_output.cpp)固定零增益。不改变系统音量，但含音轨的文件仍需要可用的默认音频输出端点。
- 视频面板隐藏时取消拖动和刷新定时器、请求暂停，保留会话及原播放意图。换窗后给新渲染器重传画面。地图和 PDF 隐藏时撤销工作需求，允许保留缓存，不代表当场释放所有内存。
- 地图与 PDF 在同窗可见时，两个[图像池](resources.md)每帧合计最多上传 **1 张、16 MiB**，还受各池自身上限约束。有延迟时在[实际绘制](../examples/studio/paint.cpp)后交换下轮优先顺序并请求后续帧。地图叠加层、视频、图表和 3D 不计入该额度。

## 回归和原生探针

默认[测试套件](../tests/studio/mcpp.toml)使用 TestApp，不需要图形桌面、媒体文件或音频设备。若未同时设置上述 PDFium 和文档路径，[地图与 PDF 选字用例](../tests/studio/field_selection_test.cpp)会打印跳过原因，不应计为真实 PDFium 通过。设置两项后，该用例在 200% 模拟缩放下检查跨页复制、浮出换窗、主窗失焦、回停及再次选字，剪贴板只在内存中。原生探针是独立目标，需要图形桌面和上面的样本。在同一个已配置路径的 PowerShell 会话执行：

```powershell
./scripts/dev/test.ps1 --profile release -p tests/studio
$env:CGPUI_TEST_AUDIO = '1'
mcpp run --release -p tests/studio lab_studio_probe -- dx12 --system win32
mcpp run --release -p tests/studio lab_studio_probe -- vulkan --system win32
```

Linux 在对应的桌面会话中选择 X11 或 Wayland。设置实际库路径，已有 300 页样本时跳过生成步骤。PDF 始终必需。与交互示例不同，[Linux 探针](../tests/studio/native.cpp)在 `CGPUI_TEST_AUDIO` 不为 `1` 时忽略媒体文件，报告 `media=skipped reason=audio-not-authorized`；设为 `1` 时必须提供视频绝对路径和可用的 PulseAudio 输出。体积实验固定跳过播放。

```bash
bash scripts/dev/build.sh -j 2 -p examples/studio -p tests/studio
bash scripts/dev/test.sh -p tests/studio
mcpp run --profile dev-lines -p examples/pdf lab_pdf -- --create-fixture studio-atlas.pdf
export CGPUI_PDFIUM=/absolute/path/to/libpdfium.so
export CGPUI_PDF_FIXTURE="$PWD/studio-atlas.pdf"
# 仅在要测试静音播放时启用；已有样本时跳过生成步骤。
# python3 -B scripts/dev/media_fixture.py --output studio-media
# export CGPUI_TEST_AUDIO=1
# export CGPUI_MEDIA_FILE="$PWD/studio-media/sync.avi"
CGPUI_LINUX_BACKEND=x11 mcpp run --profile dev-lines -p tests/studio lab_studio_probe -- vulkan --system x11
CGPUI_LINUX_BACKEND=wayland mcpp run --profile dev-lines -p tests/studio lab_studio_probe -- vulkan --system wayland
```

使用 Xvfb 时显式指定屏幕，例如 `xvfb-run -a -s "-screen 0 1920x1080x24"`。让工作区能容纳 1200 × 690 逻辑客户区；部分发行版默认仅 640 × 480。该尺寸下 X11 恢复主窗后，文档组 52% 的左栏无法满足 [Markdown 双列的最小宽度](../src/markdown/workspace.cpp) 540。探针会打印实际视口并在 `documents` 阶段失败，而非跳过编辑断言。实测同一程序 640 × 480 拒绝、1280 × 720 通过；[模型回归](../tests/studio/groups_test.cpp)另查缩小再放大后的编辑历史。

macOS 需对应平台的 PDFium 和样本。与 Linux 相同，未授权则清除继承的视频路径并报告跳过。配置好 `CGPUI_PDFIUM`、`CGPUI_PDF_FIXTURE` 后，用 `CGPUI_TEST_AUDIO=1 CGPUI_MEDIA_FILE="$PWD/studio-media/sync.avi" mcpp run --release -p tests/studio lab_studio_probe -- metal --system cocoa`，再换 `sync-mjpeg.avi` 复验。需看到播放、隐藏和恢复记录；不把跳过或 Cocoa 提前终止算作通过。尚未在原机运行。

`--system` 核对实际窗口系统，不负责切换桌面。探针参数、路径或 Windows 音频开关检查不通过时程序返回 2，创建应用失败返回 3，运行异常、样本内容不符或未走完脚本返回 4。只有结束阶段为 `done` 且应用正常返回，探针才返回 0。

### 检查内容和证据边界

- [切组](../tests/studio/groups_test.cpp)和[100 轮切换](../tests/studio/switch_test.cpp)：验证可见节点、隐藏后地图任务取消和迟到结果、任务记录排空、表格和图表无额外取格或重建。100 轮测试不加载真实 PDF 和媒体，不等同于长时设备压力测试。
- [跨窗](../tests/studio/movement_test.cpp)和[日期与笔记](../tests/studio/journal_test.cpp)：检查图表、地图在同尺寸新窗口重传，编辑历史、日期区间保留，旧窗口的组合输入不落入新编辑器。[播放器测试](../tests/studio/playback_test.cpp)用测试解码器和输出检查暂停意图、计时器、捕获释放、跨窗重传及静音输入限制。
- [原生探针](../tests/studio/native.cpp)在真实窗口上注入事件。[数据与文档流程](../tests/studio/probe_data.hpp)浮出表格，在子窗口改变选区、回停、重载布局，编辑笔记、翻到 PDF 末页并选择闰日区间。[地图与媒体流程](../tests/studio/probe_field.hpp)检查 3D 后端提交和地图瓦片。启用音频时另查静音播放、隐藏、恢复时的 PCM 消费计数、视频时间戳和上传计数。第 345 轮 Win32 DX12 / Vulkan、第 348、349 轮 WSLg X11 / Wayland 各通过一次。WSLg 上存在[音频和桌面并行时的超时](media.md#linux-播放记录)，短流程通过不等于可靠性验收。
- 两池都已就绪后，探针同时请求重传，检查每轮只传一张、两轮内两池均得到服务，最后空闲不再上传。[同帧读回](../tests/studio/probe_pixels.hpp)检查海水、标记和 PDF 末页色块，不是所有面板的像素对照。日志中的 `rounds` 为重传轮数，`deferred` 为发生延迟的轮数；`map_peak` 和 `pdf_peak` 是各自缓存的字节峰值，不是进程或显存峰值。
- `first_data_ms` 从进入应用运行前计时，不含面板构造；`first_pdf_ms`、`field_ready_ms` 从切组计时。`frame_p50_ms` / `frame_p95_ms` 取本次脚本观测到的主窗和浮窗帧，包含切组及读回，不是稳定滚动基准。记录环境、实际适配器、`software` 和缩放值，不混用软件与硬件渲染结果。

程序输入、渲染器读回和零增益 PCM 时钟不能代替真实异 DPI 双屏拖放、拔屏、系统输入法与读屏、物理声画同步或音频热拔。原生探针的跨窗操作针对表格，不覆盖每个面板在真实多屏间迁移。

## 联合验证记录

2026-12-21，Windows x64 Release 使用 Intel(R) Graphics，150%，`software=0`；WSL2 Arch 使用 dev-lines、llvmpipe，100%，`software=1`。下表为单次脚本观测（Wayland 列出改动后三轮中的第一轮），单位 ms。各环境工作量不同，不能据此排名。

| 平台 / 后端 | 数据首帧 | 首张 PDF | 成功帧 P50 / P95 | 总耗时 | 静音音视频 |
|---|---:|---:|---:|---:|---|
| Win32 DX12 | 156.42 | 18.13 | 2.10 / 12.31 | 1,257.66 | 播放、隐藏暂停、恢复 |
| Win32 Vulkan | 286.72 | 21.04 | 1.72 / 3.93 | 1,103.45 | 播放、隐藏暂停、恢复 |
| WSL2 X11 / Xvfb Vulkan | 54.57 | 40.35 | 3.59 / 8.14 | 469.26 | 当时尚未接入 |
| WSLg Wayland Vulkan | 121.36 | 40.19 | 3.55 / 6.40 | 5,799.71 | 当时尚未接入 |

四条路径均完成浮动回停、布局恢复、笔记和闰日区间检查。同窗强制重传 12 张瓦片和 1 张 PDF，13 个绘制轮次共 12 轮延迟，空闲新增上传为 0。地图缓存峰值 7,864,320 B；PDF 在 Windows 为 13,534,560 B，在 WSL2 为 4,812,288 B。标记、海水、末页色块各检查 25 个像素。另在 Windows 和 WSL2 跑过 Studio、资源池、地图和 PDF 共 19 项测试。Windows 另有[无窗口长播](media.md#30-分钟连续时间码)，不是在工作台内连续播放 30 分钟。

### Wayland 等待

原记录中，子窗和地图组的 `vkAcquireNextImageKHR` 分别阻塞约 2 秒和 1 秒。[帧就绪处理](frame-readiness.md)改为在 begin 零超时轮询，未就绪则让出事件处理线程。下表为同机各三次，帧时间包含成功的获取调用，不含两次尝试之间的退避；总耗时包含等待。

| WSLg / llvmpipe | 每轮最长成功帧 ms | 每轮总耗时 ms |
|---|---|---|
| 改动前 | 2,025.88 / 16.32 / 2,043.15 | 6,408.92 / 4,574.01 / 6,649.75 |
| 改动后 | 25.41 / 15.51 / 14.87 | 5,799.71 / 4,649.82 / 6,641.96 |

改动后第一轮地图组仍用 1,105 ms 才就绪，不能宣称端到端延迟已经消失。需在原生合成器和物理 GPU 上继续测量。

三项直接采样 Windows 桌面的 Vulkan 回归曾在锁屏时未通过。2026-12-21 在本地 Default 桌面串行重跑 `vulkan_device_recovery_popup_test`、`vulkan_composition_pixel_test`、`vulkan_solid_rect_test`，均退出 0。见 `build/devtools/r5/m4-content-vulkan_*-05.log`。这是桌面像素验证，不用上表的渲染器读回替代，也不等于物理屏幕出光或输入链路验证。

## Windows 体积盘点

在 Visual Studio 开发者 PowerShell 中运行 [studio_size.py](../scripts/ci/studio_size.py)，需要 PowerShell 7、Python 3.11+、mcpp、Windows x64 MSVC 和 PATH 中的 `dumpbin.exe`。输出必须是新文件。若未配置 PDFium，删掉 `--pdfium $env:CGPUI_PDFIUM`，脚本只读文件，不加载 DLL。

```powershell
python -B scripts/ci/studio_size.py --build --pdfium $env:CGPUI_PDFIUM --output studio-pe.json
```

- `--build` 调用[仓库构建脚本](../scripts/dev/build.ps1)，从[同一次 Release 返回值](../scripts/ci/size_tools/studio_build.py)定位 11 个 EXE，核对路径和 PE 架构。报告含构建指纹、空窗入口的编译开关、构建图 SHA-256、每项按包计数的直接对象及显式链接库。不保存可能包含本机环境变量的原始 mcpp 事件。
- [构建图读取](../scripts/ci/size_tools/studio_ninja.py)只接受已验证的 Windows `cxx_link` 形式，按目标覆盖全局 `ldflags`，合并 `unit_ldflags`；`||` 后的暂存依赖不计入。[依赖规则](../scripts/ci/size_tools/studio_links.py)要求每项对象所属包和显式库的集合都与预期一致。例如空窗多出开发工具包，或图表误带 `xaudio2.lib`，即使 EXE 不增大也失败。另查禁止直接导入的 PDFium、Slang 和非媒体示例的媒体 DLL。格式不支持、缺项、混用架构或违反规则均不发布报告。
- **只读旧产物**可用 `python -B scripts/ci/studio_size.py --bin 'target/x86_64-windows-msvc/<build-id>/bin' --output existing-pe.json`。此模式不构建，不核验 Release、时效或依赖隔离。两种报告都标记 `inventory_only`，不进入五消费者的正式基线比较。

本次 mcpp 2026.12.13.2、MSVC 19.44 x64 Release，空窗入口为 `/MT /O2 /DNDEBUG`，未隔离工作区内其他改动。差值包含示例场景与样本生成逻辑，不是单个库的独占成本。

| 消费者 | EXE 字节 | 比空窗多 B |
|---|---:|---:|
| lab_empty | 1,838,592 | 0 |
| lab_dock | 2,102,272 | 263,680 |
| lab_data_grid | 1,922,048 | 83,456 |
| lab_charts | 1,987,584 | 148,992 |
| lab_dates | 1,967,616 | 129,024 |
| lab_markdown | 2,003,456 | 164,864 |
| lab_pdf | 2,053,120 | 214,528 |
| lab_maps | 2,120,192 | 281,600 |
| lab_media | 1,967,104 | 128,512 |
| lab_scene3d | 1,944,576 | 105,984 |
| lab_studio | 2,789,376 | 950,784 |

11 项均通过本地构建检查。空窗有 13 个对象所属包、1,221 个对象、17 种显式库；Studio 为 37 个包、1,363 个对象、22 种库。只有播放器和 Studio 显式链接 `mfplat.lib`、`mfreadwrite.lib`、`mfuuid.lib`、`xaudio2.lib`。Studio 的直接导入等于九个示例的导入并集，比空窗多 `api-ms-win-shcore-scaling-l1-1-1.dll`、`mfplat.dll`、`mfreadwrite.dll`。XAudio2 的运行时加载不能从直导入列表判断。

Studio 比空窗增加的 950,784 B 中，`.text` 占 769,024 B、`.rdata` 占 134,144 B。另计动态加载的 [PDFium](pdf.md) 7,835,648 B。此检查不解析对象内的默认库指令，也不证明传递依赖、资源许可或无开发环境可运行；不把 EXE 与 DLL 之和当成完整发行包。

### 查看链接器实际保留的符号

在 x64 开发者 PowerShell 中用同一套 MSVC 的 `dumpbin.exe`、`link.exe` 和已配置的 `LIB`。不要设置 `CL`、`_CL_`、`LINK` 或 `_LINK_`。目标目录和报告均须不存在，父目录须存在。

```powershell
python -B scripts/ci/studio_size.py --build --maps build/studio-maps --output build/studio-linked.json
```

[诊断重链接](../scripts/ci/size_tools/studio_maps.py)按原顺序向链接器传入同一批对象和库，只加 `/MAP` 并把输出指向临时目录。它不执行 Ninja 中的命令，也不替换或运行示例 EXE。[字节校验](../scripts/ci/size_tools/studio_pe.py)仅允许 COFF 时间戳和调试目录里与之对应的时间戳变化，其余字节必须相同。11 项都通过才保留 map 文件，JSON 记录文件哈希、归一化 EXE 哈希和[符号统计](../scripts/ci/size_tools/studio_symbols.py)。原始 map 有内部符号，仅供本机分析，不随包发布。

本次 11 项均匹配。空窗向链接器传入 `progress.obj`、`progress_paint.obj`、`effect_file.obj` 和 `button_scene.obj`，但在 map 的公开与静态函数表中四者均为 **0 行**。这不证明没有数据占用。空窗共 7,027 条函数记录，只有 5,324 个不同地址，其中 520 个地址对应多行；Studio 为 10,779 条记录、7,908 个不同地址，870 个地址对应多行。重名对象（如 `test_app.obj`）不强行归包，地址共享不重复估算字节。

11 项都含 LunaSVG 的两个动态初始化函数，见[SVG 归档对照](size-experiments.md#svg-按需归档)。该实验改变了链接输入，仅用于评估候选方案，未改变默认构建。

要区分未用代码回收、相同函数折叠和独立 PDB 的影响，见[Windows 桌面链接与外置符号](size-experiments.md#windows-桌面链接与外置符号)。第 743 轮按同批对象重链，显式打开 REF、ICF 不比默认 Release 更小。该实验与上表不是同一批构建。

### 2026-12-22 · 可选地图归档复核

第 36 轮用 `--build --maps` 重跑 11 个 Windows x64 Release 消费者（mcpp 2026.12.13.2）。全部通过对象、显式库、直接导入和重链接字节校验。只有 `lab_maps` 包含两个 `cgpui_maps-archive` 对象，归属该包的函数记录共 65 条。另 10 个程序均无该包输入，map 中也没有 `ArchiveSource@maps@cgpui` 记录。检查覆盖[两种链接图](../scripts/ci/size_tools/svg_elf_graph.py)；Linux 第 34 轮只对地图 CLI 与 Studio 做实际对象集合检查，未验证全套 ELF 的系统库配置。

| 消费者 | EXE 字节 | 比本轮空窗多 B |
|---|---:|---:|
| lab_empty | 1,862,656 | 0 |
| lab_dock | 2,119,680 | 257,024 |
| lab_data_grid | 1,939,456 | 76,800 |
| lab_charts | 2,006,016 | 143,360 |
| lab_dates | 1,985,536 | 122,880 |
| lab_markdown | 2,106,880 | 244,224 |
| lab_pdf | 2,279,936 | 417,280 |
| lab_maps | 2,166,784 | 304,128 |
| lab_media | 1,985,024 | 122,368 |
| lab_scene3d | 1,961,984 | 99,328 |
| lab_studio | 3,044,864 | 1,182,208 |

单列 PDFium 7,835,648 B。与本页早期盘点相比，Markdown / PDF / Studio 分别多 103,424 / 226,816 / 255,488 B，需继续看新增功能的分项成本。两个快照的功能集不同，也不是获批的发行基线；不能据此认定同功能回归，或拿这次盘点替代[第 34 轮分包前后对照](maps.md#归档按需链接)。本地记录 `build/devtools/r5/c7-studio-linked-36.json` 和 `c7-pe-maps-36/`，不随包分发。

### 2026-12-22 · 可选矢量与网络来源复核

第 43 轮再跑相同的 11 项 Windows Release `--build --maps` 及直接导入检查，重链接字节和 11 份 map 的 SHA-256 均通过。所有程序都没有 `maps-vector`、`maps-http` 包对象、WinHTTP 链接库和直接导入，也没有 `VectorSource`、`HttpSource` 或 `render_vector_tile` 的对应符号记录。ZIP 仍只在 `lab_maps`，2 个对象、65 行函数记录。[独立矢量示例与 HTTP 回环探针](maps.md#矢量与网络按需链接)分别测量，不挤进旧名单。

| 使用共享图像池的程序 | 第 36 → 43 轮 PE 文件 B | 差额 B | 资源包函数记录行数 |
|---|---:|---:|---:|
| lab_pdf | 2,279,936 → 2,282,496 | +2,560 | 235 → 250 |
| lab_maps | 2,166,784 → 2,170,368 | +3,584 | 233 → 253 |
| lab_studio | 3,044,864 → 3,048,448 | +3,584 | 238 → 253 |

其余 8 个程序字节数不变。三项均有 `arm_expiry`、`cancel_expiry` 的符号记录；[到期计时](resources.md#快照到期)默认关闭不意味着没有代码成本。地图还增加了来源策略并共享 CLI 入口。不能按函数记录分摊文件差额；同一份源码的第 42 轮八程序图和第 43 轮十一程序图，Studio 文件就相差 1,024 B。[相同图到期成本复核](resources.md#到期功能的链接成本)另列，暂不调整预算。记录 `build/devtools/r5/c7-studio-linked-43.json`、`c7-pe-maps-43/`。

### Markdown 多行编辑与超宽行

第 51 轮复用第 43 轮的 11 项 Windows Release 消费者和 `--build --maps`。逐一核对链接输入、重链接字节、直接导入和 11 份 map 的 SHA-256。

| 程序 | 第 43 → 51 轮 PE 文件 B | 差额 B | Markdown 对象数 | Markdown 函数记录行数 |
|---|---:|---:|---:|---:|
| lab_markdown | 2,106,880 → 2,119,680 | +12,800 | 33 → 36 | 436 → 463 |
| lab_studio | 3,048,448 → 3,060,736 | +12,288 | 33 → 36 | 322 → 356 |

其余九项的文件大小均不变，也未带入 Markdown 对象或新命令符号。两项增长包含[范围事务与源码窗口](markdown.md#多行列表与引用)等新功能，不按函数行数分摊字节，不能用作等功能优化对照。[无窗模型](sdk-packaging.md#content-component-measurements)另按归档成员检查。证据 `build/devtools/r5/c5-studio-linked-51.json`、`c5-pe-maps-51/`。

第 53 轮修复两个相邻长组合簇遮字、ZWJ 与区域指示符跨表格分隔符的问题。第 55 轮再按相同图重链接，11 份 map 复核通过。Markdown 和 Studio 分别为 **2,120,192 / 3,061,248 B**，比第 51 轮各多 512 B；其余九项大小不变。Markdown 对象数和函数记录数与第 51 轮相同。记录 `build/devtools/r5/c5-studio-linked-55.json`、`c5-pe-maps-55/`。[定时能力的独立对照](resources.md#到期功能的链接成本)用这一批输入。

### 按需接入文本剪贴板

第 61 轮 Windows MSVC Release 与第 55 轮对照，同图 11 程序的重链接、map 哈希和直接导入检查通过。mcpp 向全部 11 项提供的 app 包对象数从 4 变为 5。只有以下 5 项保留 `enable_text_clipboard` 和 `create_platform_clipboard` 函数记录，其余六项没有这两个符号且文件大小不变。所有五项均在 DX12 和 Vulkan 上完成首帧启动。首帧不触发剪贴板读写。

| 应用 | 第 55 → 61 轮 PE 字节 | 差额 B |
|---|---:|---:|
| lab_data_grid | 1,939,456 → 1,951,744 | +12,288 |
| lab_dates | 1,985,536 → 1,997,824 | +12,288 |
| lab_markdown | 2,120,192 → 2,131,456 | +11,264 |
| lab_pdf | 2,282,496 → 2,294,272 | +11,776 |
| lab_studio | 3,061,248 → 3,072,000 | +10,752 |

这是接入之前缺失的[文本服务](pdf.md#独立剪贴板验证)的文件差额，包括工厂、回调、验证及平台实现；不把所有增长归给某个对象。两个独立账本也已接入，但不在 11 项名单内。证据 `build/devtools/r5/c6-studio-linked-61.json` 和 `c6-pe-maps-61/`。Windows 系统剪贴板仍待单独验证。

### 剪贴板重入与图表分页的链接成本

[小字段剪贴板](../src/ui/workbench/field_clipboard.cpp)在第 75 轮通过线程局部指针拒绝同字段递归调用。11 份 Windows Release 链接图都保留了这项 TLS，连不使用输入框的 Dock 也比第 61 轮多 512 B。第 76 轮改为各字段自行持有标记、离开调用时自动复位，11 份图都不再保留这项 TLS，Dock 恢复，日期也比第 75 轮少 512 B。`SearchField` 的私有布局有变化，公共头和静态库须一起重编，不保证跨版本 ABI。

| 应用 | 第 61 → 76 轮 PE 字节 | 差额 B | map 中保留的相关函数 |
|---|---:|---:|---|
| lab_empty | 1,862,656 → 1,862,656 | 0 | 无 |
| lab_charts | 2,006,016 → 2,007,552 | +1,536 | 采样页 |
| lab_data_grid | 1,951,744 → 1,951,744 | 0 | 无，生成式示例不使用 GridEditor |
| lab_dates | 1,997,824 → 1,999,872 | +2,048 | 小字段 |
| lab_dock | 2,119,680 → 2,119,680 | 0 | 无 |
| lab_maps | 2,170,368 → 2,172,416 | +2,048 | 采样页 |
| lab_markdown | 2,131,456 → 2,136,064 | +4,608 | 小字段、Markdown 工作区 |
| lab_media | 1,985,024 → 1,985,024 | 0 | 无 |
| lab_pdf | 2,294,272 → 2,296,320 | +2,048 | 小字段 |
| lab_scene3d | 1,961,984 → 1,961,984 | 0 | 无 |
| lab_studio | 3,072,000 → 3,078,656 | +6,656 | 三者都有 |

核对的是 `field_clipboard_edit`、[工作区的 clipboard_key](../src/markdown/workspace_clipboard.cpp) 和[栅格 Tile::lanes](../src/raster/batch.cpp) 三处符号，不能把文件差额当作函数独占字节。两个账本仍在矩阵外。两次均核对 11 项重链、直接导入和 map SHA-256；原始记录在 `build/devtools/r5/r2-studio-linked-{75,76}.json` 及 `r2-pe-maps-{75,76}/`。

### 图像快照与长表编辑的链接成本

第 86 轮加入 [DX12 紧密位图存储转交](dx12-backend.md#image-snapshot-follow-up-2026-12-22)、[长表增量解析](markdown.md#长表正文的单行增量解析)和[查找栏取消](markdown.md#剪贴板回调与编辑目标)。第 88 轮重建后与第 86 轮的 11 个 PE 文件大小和各自 map 的 `.text*` CODE 长度之和一致。与第 76 轮对照：

| Windows MSVC Release | PE 差额 / 项 | 说明 |
|---|---:|---|
| 空窗、DataGrid、图表、日期、地图、音视频、PDF、3D | +512 B | 空窗 1,863,168 B，图表 2,008,064 B |
| Dock | +1,024 B | 2,120,704 B |
| Markdown、Studio | +1,536 B | 分别为 2,137,600 和 3,080,192 B |

新 DX12 纹理入口在 11 份图中均保留；本次差额覆盖多项功能，并非每个消费者都引入了 Markdown 或查找栏。上次去除的字段 TLS 未再出现。第 87 轮另试将私有缓存的按值参数改为左右值两个重载：虽然 CODE 总长度每项少 32–128 B，文件却仅图表和 Markdown 各少 512 B，Studio 多 512 B，其余 8 项大小不变。没有为此保留额外的重载。不能只按代码段变化判断交付大小。

三轮均核对重链、直接导入和 map 哈希。证据 `build/devtools/r5/r2-studio-linked-{86,87,88}.json` 和 `r2-pe-maps-{86,87,88}/`。不代表外部 SDK 或最终安装包。

### 字素导航的链接成本

第 99 轮复核 [C5 长字素导航](markdown.md#长字素的跳转与回访)。相对第 88 轮，11 个 MSVC Release 应用的直接导入均未变化，全部重链接及 map 哈希核对通过。

| 消费者 | 文件差额 / 项 | 本轮示例 |
|---|---:|---|
| 空窗、DataGrid、日期、PDF、音视频、3D | 0 B | 空窗 1,863,168 B |
| Dock、图表、地图 | −512 B | 图表 2,007,552 B |
| Markdown | +1,024 B | 2,138,624 B |
| Studio | +1,536 B | 3,081,728 B |

新建的字素遍历单元由 TextModel 和编辑器共用，Markdown 的导航和投影另外保存稀疏边界。单个文件大小受链接及对齐影响，不能按函数条数分摊。数据见 `build/devtools/r5/r2-studio-linked-99.json` 和 `r2-pe-maps-99/`；[无窗静态库消费者](sdk-packaging.md#content-component-measurements)是另一组程序。

第 145 轮复核[短前缀平移与共享步进](markdown.md#短前缀编辑与冷启动)，11 项重链接和 map 哈希匹配。相对第 133 轮，直接导入不变，图表、日期、PDF 和地图各 +512 B，Markdown +1,536 B（2,141,696 B），Studio +2,048 B（3,084,800 B），其余五项大小不变。见 `r2-studio-linked-145.json`。第 143 轮四条路径的 Studio full 仍为 1,286,720 点，上传 70 次并恢复原文。

### 分条上传的链接成本

第 149、156、175 轮分别对 11 个 MSVC Release 消费者重链接，核对直接导入、归一化 PE 及 map 哈希。以下是应用 EXE 的字节数，**不包括**开启实验的测试探针、外部 DLL 和安装包。

| 消费者 | 145：加入实验前 | 156：可选打包器 | 175：同帧修复后 |
|---|---:|---:|---:|
| 空窗口 | 1,863,168 | 1,863,168 | 1,863,168 |
| 图表 | 2,008,064 | 2,008,576 | 2,008,576 |
| Markdown | 2,141,696 | 2,141,696 | 2,141,696 |
| Studio | 3,084,800 | 3,084,800 | 3,085,312 |

其余七项及 11 项直接导入未变。三个实验轮次的 map 都没有 `compact_upload.obj` 或 `StripAtlas`。默认图表增加 512 B、Studio 的窗口寿命检查等再增加 512 B；不能从文件对齐后的增量反推单个函数大小。另验[未启用打包的无窗 SDK 消费者](sdk-packaging.md#content-component-measurements)。材料为 `build/devtools/r5/r2-studio-linked-轮次.json` 与 `r2-pe-maps-轮次/`。

第 186 轮把上述检查纳入 [map 分析器](../scripts/ci/size_tools/studio_maps.py)，在函数计数前检查代码和数据定义，拒绝直接或归档引入的打包对象、开关和图集符号。显式启用的图表探针 map 触发拒绝；第 187 轮默认 11 项全部通过。

### 长行编辑的链接成本

第 187 轮复核[块解析与选中路径](markdown.md#含编辑的长行跳转)。与第 175 轮比，Markdown 为 2,140,672 B（−1,024 B），Studio 为 3,083,776 B（−1,536 B）。其余九项大小和所有直接导入不变。11 项重链接和 map 哈希均已核对，见 `r2-studio-linked-187.json`。另测[无窗模型](sdk-packaging.md#content-component-measurements)，不把归档大小当作应用增量。

第 194 轮[行索引与首次移动](markdown.md#跳转后首次移动与退格)复核，11 项文件大小和直接导入与 187 相同。第 203 轮加入[跨段围栏](markdown.md#跨段代码围栏)初版后，只有 Markdown / Studio 保留 `editor_fence.obj`，分别为 2,142,720 / 3,086,336 B（+2,048 / +2,560 B）。其余九项大小和 11 项直接导入均未变。两轮均重新链接并核对 map 哈希。无窗模型无需此命令。

### 链接与图片编辑的成本

第 247 轮与 227 轮同一组 11 个 Windows x64 Release 程序，重链接及 map 哈希逐一核对。只有 Markdown 和 Studio 的 map 出现 `preview_hit`、`preview_selection` 和 `workspace_destination`。前者 **2,150,400 B（+4,096 B）**，后者 **3,092,992 B（+3,072 B）**；另九项大小及全部直接导入未变。第 246 轮重跑四条路径、每条各四种 Studio 流式模式一次，均恢复笔记源码。见 `build/devtools/r5/r2-studio-linked-247.json`、`r2-pe-maps-247/` 和两端 `c3-stream-路径-246.json`。这是本地消费和工作量复核，不是等功能优化或发行包大小。[无窗口消费者](sdk-packaging.md#content-component-measurements)另验。

### 多行标题的链接成本

在 Ctrl+7 的笔记页按 F6，反向选中开头两行。Ctrl+F 浮出后按 Ctrl+Shift+H，将两行都设为二级标题；Ctrl+Shift+M 回停后 Ctrl+Z 一步恢复。[工作台测试](../tests/studio/journal_test.cpp)验证笔记归属、选区、重做分支和已选闰日区间。Ctrl+H 仍然是查找替换，Ctrl+数字仍交给工作台。

第 729–730 轮同机重建 Windows x64 Release，11 项均核验原图链接与重链接、map 哈希、直接导入和时间戳归一化。新增[标题编辑](markdown.md#多行标题和段落)前后 Markdown **2,307,584 → 2,312,704 B（+5,120 B）**，Studio **3,263,488 → 3,268,096 B（+4,608 B）**。两者均出现 `editor_heading`、`workspace_heading`、`editor_line_ending`；其余九项没有这些对象且归一化 PE 同哈希。11 项直接导入不变。见 `build/devtools/r5/c5-729/{before,after}.json`、`pe-compare.log` 及[无窗口消费者](sdk-packaging.md#content-component-measurements)。这里记录功能增量，不将较早的 247 轮当作同输入基线。

### 任务退役与纹理回访的链接成本

第 731 轮以 730 的 `after.json` 对照，使用同一 mcpp 2026.12.13.2、x64 MSVC Release 配置和 11 项名单重建并按原图重链接。地图 **2,330,112 → 2,334,208 B**、PDF **2,456,064 → 2,460,160 B**（各 +4,096 B），Studio **3,268,096 → 3,272,704 B**（+4,608 B）。只有这三项的 map 中有 `runtime_task_group_retirement.obj` 和 `images_cache.obj`。另外八项文件大小不变，包括空窗 2,016,768 B；11 项直接导入均不变。但此次还修改了共享的运行时诊断和组取消逻辑，11 项归一化哈希均不同，不能声称未选组件的文件逐字节相同。普通表格和 3D 示例不等于文件账本和 glTF 查看器。记录位于 `build/devtools/r5/q1-731/{pe.json,maps/,pe-compare.log}`；不是发行 SDK、压缩包或单函数净增量。

### 行内组合格式的链接成本

在 Ctrl+7 的浮动笔记里反向选中 Dawn，按 Ctrl+B、Ctrl+I、Ctrl+Shift+X。Ctrl+Shift+M 回停，连续三次 Ctrl+Z 应逐级恢复。[工作台测试](../tests/studio/journal_test.cpp)还检查剪贴板、选中日期、选区方向和所属窗口。

第 733 轮在同一 Windows x64 Release 配置下，以第 731 轮为对照。Markdown **2,312,704 → 2,330,624 B**，Studio **3,272,704 → 3,290,624 B**，各增加 **17,920 B**。两个程序的链接映射里都有 `inline_delimiters`、`editor_emphasis`、`editor_inline_verify`、`editor_placeholder` 和 `paint_text_decorations`；另外九个没有，大小不变。11 项直接导入均不变。分别核对两批 22 份链接映射的哈希，另验[两个无窗口链接](sdk-packaging.md#content-component-measurements)。

**大小不变不等于文件相同。** 九个未用 Markdown 的程序仅归一化链接时间戳后仍与第 731 轮哈希不同。它们的 map 除时间行外完全相同。直接去掉装饰线对象会导致 LNK2019；在临时 mcpp 工程中另编原先的 `paint_rich_text.cpp`，重链接时同时换回调用方并移除装饰线对象，九项均恢复第 731 轮归一化哈希。逐对核查：差异在 PE 签名前的 MSVC Rich 记录区域、填充及指向 PE 头的偏移；对齐头位置并归一化时间戳后，PE 头、节表及首个文件节至文件尾均一致。这是对此次差异的诊断，不放宽原有哈希验收。见 `build/devtools/r5/c5-733/{pe.json,pe-report.log,pe-checked.log}`。

### 跨行组合格式的链接成本

Ctrl+4 打开笔记，F6 切到预览。从第二行 Dawn 末尾反向选到首行 North 开头，按 Ctrl+B，Ctrl+F 浮出后再按 Ctrl+I，F6 切栏再按 Ctrl+Shift+X。每个片段都有三种样式，标题标记和 Dawn 之后的文字不变。[工作台回放](../tests/studio/journal_inline_test.cpp)先撤销删除线，再 Ctrl+M 回停，切走再挂回笔记，验证重做、逐次撤销和剪贴板。旧窗口和隐藏组不能改写笔记。

第 734 轮以第 733 轮为对照。Windows x64 Release 下 Markdown **2,330,624 → 2,333,184 B**，Studio **3,290,624 → 3,293,184 B**，各增 **2,560 B**。`editor_inline_scope` 和 `editor_inline_lines` 仅进入这两个程序。另九个程序大小和仅归一化时间戳后的 PE 哈希均不变。核对两批 22 份 map 哈希和 11 组直接导入；[无窗样例](sdk-packaging.md#content-component-measurements)未引入两对象。见 `build/devtools/r5/c5-734/{pe.json,pe-report.log}`。这是示例可执行文件的差值，不是安装包或运行时内存增量。

### 粗体与斜体字形的链接成本

第 735 轮测量 [Markdown 字形](markdown.md#粗体与斜体字形)对 11 个 Windows x64 Release 示例的影响。第一版把已分段的字素列按值传入再返回。改为在原有列上[填入字形范围和宽度](../src/renderer/text/text_measurement_grapheme.cpp)，由[测量结果](../src/renderer/text/text_measurement.cpp)接管存储。普通文本不用判断是否有现成列，混排不用重复分段。下表单位为 EXE 字节；每列使用同一批示例与相同配置。

| 示例 | 第 734 轮 | 本轮初版 | 原位填列 | 相对第 734 轮 |
|---|---:|---:|---:|---:|
| 空窗口 | 2,016,768 | 2,018,816 | 2,017,280 | +512 |
| Markdown | 2,333,184 | 2,347,008 | 2,345,984 | +12,800 |
| Studio | 3,293,184 | 3,307,008 | 3,305,984 | +12,800 |

相对本轮初版，11 个程序均减少 1,024 或 1,536 B；`.text` 虚拟大小分别减少 976 B（Markdown）、992 B（Studio）、1,088 B（其余九项）。相对第 734 轮，Dock、表格、图表、日期、3D 与空窗口均增 512 B，PDF、地图和音视频各增 1,024 B。不要把共享测量路径的变化算成未使用时零成本。

三批 33 份 map 的哈希、构建参数与直接导入已核对。两版的 `workspace_geometry.obj` 和 `text_rich_measurement.obj` 都只出现在 Markdown 和 Studio 的 map 中。所有窗口程序的归一化哈希都与上轮不同；[两项无窗程序](sdk-packaging.md#content-component-measurements)另验。原始报告在 `build/devtools/r5/c5-735/pe.json`，原位填列版在该目录的 `in-place/{pe.json,pe-report.log,pe-baseline.log}`。未测安装包、其他平台或运行时速度收益。

### 矩形格式化的链接成本

第 736 轮 [Notes 跨窗测试](../tests/studio/journal_table_format_test.cpp)从 **8.1 m** 双击反向拖到 **Station**，令前两列加粗，浮出窗口后再加斜体并撤销。回停、切组再回来仍能重做。旧窗口和其他组的快捷键不改变笔记；Ctrl+Shift+X 不写剪贴板。测试使用 TestApp，不是实体鼠标拖放。

[矩形格式化](markdown.md#矩形多格格式化)与粘贴共享行结构复核、活动格重定位和行间字节复制。相对第 735 轮原位填列版，Windows x64 Release 的 Markdown **2,345,984 → 2,348,032 B**，Studio **3,305,984 → 3,308,032 B**，各增 **2,048 B**。新对象 `editor_table_format` 和 `editor_table_patch` 仅进入这两项。另九个窗口程序和[两个无窗示例](sdk-packaging.md#content-component-measurements)的文件大小及时间戳归一化 PE 哈希不变。核对 11 项直接导入、两批 22 份 map 哈希及构建参数。见 `build/devtools/r5/c5-736/{pe.json,pe-report.log}`。不代表安装包或运行时内存增量。

### 可见字素编辑的链接成本

第 737 轮 [Notes 跨窗测试](../tests/studio/journal_visible_edit_test.cpp)在任务末尾按退格，删除的是链接最后一个字而不是地址的右括号。选区反向扩展后浮出，旧窗口不能再改笔记；浮窗删除、撤销，回停后切组再回来仍能重做，切回源码栏可恢复全文、选区和末块 ID。此项使用 TestApp。

相对第 736 轮，Windows x64 Release 的 Markdown **2,348,032 → 2,366,464 B**（+18,432 B），Studio **3,308,032 → 3,326,976 B**（+18,944 B）。四个 `editor_visible*` 对象仅进入这两项。复核 11 项直接导入、22 个 map 哈希和编译参数，另外九个窗口及[两项无窗程序](sdk-packaging.md#content-component-measurements)的大小和时间戳归一化 PE 哈希不变。记录在 `build/devtools/r5/c5-737/b4/{pe.json,pe-report.log,headless-compare.log}`。这是示例功能的增量，不是安装包或运行时内存的增量。

### 富文本换行的链接成本

第 738 轮 [Studio 笔记测试](../tests/studio/journal_visible_break_test.cpp)从主窗反向选中任务里的链接文字，在浮窗按 Enter、提交输入法文字，切到源码栏后撤销。回停、切组再回来，重做仍能恢复新任务和链接，旧窗口不能修改已移出的笔记。使用 TestApp，不是跨显示器实测。

相对第 737 轮，[富文本换行](markdown.md#富文本换行)使 Windows x64 Release 的 Markdown 从 **2,366,464 增至 2,374,144 B**（+7,680 B），Studio 从 **3,326,976 增至 3,334,144 B**（+7,168 B）。核对编译参数、11 项直接导入与两批 22 个 map 哈希；新增的 `editor_visible_break` 和 `editor_visible_fragment` 只出现在这两个程序里。其余九个窗口及[两项无窗消费者](sdk-packaging.md#content-component-measurements)的大小和时间戳归一化 PE 哈希不变。见 `build/devtools/r5/c5-738/b4/{pe-report,headless-compare}.log`。不是安装包或运行内存测量。

### 跨行富文本换行的链接成本

第 739 轮的[浮窗笔记测试](../tests/studio/journal_visible_lines_test.cpp)在一万块文档里，从任务链接反向选到前一段粗体，中间经过标题、空行和引用。到浮窗按 Enter，原任务仍勾选，输入会落在链接里。切到源码撤销输入，回停再撤销换行，原选区方向不变。换组后旧窗口或其他面板不能误改笔记，切回可重做两步。该测试使用 TestApp，不是双屏拖放实测。

相对第 738 轮，[跨行富文本换行](markdown.md#跨行富文本换行)使 Windows x64 Release 的 Markdown 从 **2,374,144 增至 2,377,728 B**，Studio 从 **3,334,144 增至 3,337,728 B**，均增加 **3,584 B**。新对象 `editor_visible_lines` 仅进入这两个窗口程序。复核 11 项直接导入、22 个 map 哈希及 6 个已有对象的归属，其余九项和[两个无窗程序](sdk-packaging.md#content-component-measurements)的大小与时间戳归一化 PE 哈希不变。见 `build/devtools/r5/c5-739/b4/{pe-report,headless-compare}.log`。

### 跨行富文本输入与删除的链接成本

第 741 轮的[浮窗笔记测试](../tests/studio/journal_visible_lines_edit_test.cpp)在万块笔记中反向选中跨六行的内容。浮窗按 Delete 后撤销，输入“港”替换同一选区，原重做分支失效。回停到主窗后可撤销，切到表格组时不能误重做笔记。回到笔记可重做，再从源码栏撤销，恢复原选区和未改尾块。这里验证的是 TestApp 窗口归属，不是异 DPI 双屏拖放。

对比第 739 轮，Windows x64 Release 的 [Markdown](markdown.md#跨行富文本输入与删除) 从 **2,377,728 增至 2,384,384 B**，Studio 从 **3,337,728 增至 3,344,384 B**，各增加 **6,656 B**。`editor_visible_merge.obj` 只出现在两者的 map 中。11 项直接导入不变，核对 22 份 map 哈希和 7 个原有编辑对象的归属。其余九个示例与[两个无窗程序](sdk-packaging.md#content-component-measurements)的文件大小和时间戳归一化 PE 哈希不变。见 `build/devtools/r5/c5-741/b4/{pe-report,headless-compare}.log`。

### 阿拉伯文连写的链接成本

第 742 轮，Windows x64 Release 对比第 741 轮。[跨样式连写](markdown.md#阿拉伯文跨样式连写)增加一个渲染对象。11 项示例都向链接器提交 `text_rich_joining.obj`，但只有 Markdown 和 Studio 的 map 保留了其中的函数。Markdown **2,384,384 → 2,385,408 B**，Studio **3,344,384 → 3,345,408 B**，各增 1,024 B。Dock 和 DataGrid 大小不变，另七项减少 512–1,024 B。直接导入不变，11 项归一化哈希均有变化。

不能把没有保留连写对象的窗口记为“不受影响”。所有示例仍使用共享的字素、方向和原生排版逻辑；[两个无窗程序](sdk-packaging.md#content-component-measurements)也使用新的字素分类。它们的成员数和大小不变，但归一化哈希发生变化。见 `build/devtools/r5/c5-742/b4-final/{pe-report,headless-compare}.log`，已核对 22 份 map 哈希。这里是工作区实链，不是正式发行包。

### 双向视觉布局的链接成本

第 746 轮以第 742 轮 `b4-final` 为基线，使用相同的 Windows x64 Release 编译器、默认参数和显式链接库，对 11 个原始程序作 MAP 诊断重链。中间的第 745 轮没有冻结桌面实物，所以下表是**连写文字、行导航和双向布局的合计差额**，不能归给某一个改动。11 项直接导入不变、时间戳归一化 PE 哈希全部变化。

| 示例 | 第 742 轮 (B) | 第 746 轮 (B) | 差额 (B) |
| --- | ---: | ---: | ---: |
| 空窗 | 2,016,256 | 2,032,128 | +15,872 |
| Dock | 2,277,888 | 2,296,832 | +18,944 |
| DataGrid | 2,109,440 | 2,128,384 | +18,944 |
| 图表 | 2,165,760 | 2,185,216 | +19,456 |
| 日期 | 2,159,104 | 2,181,120 | +22,016 |
| Markdown | 2,385,408 | 2,405,888 | +20,480 |
| PDF | 2,460,160 | 2,481,152 | +20,992 |
| 地图 | 2,334,208 | 2,353,664 | +19,456 |
| 音视频 | 2,231,296 | 2,251,264 | +19,968 |
| 3D | 2,120,192 | 2,139,648 | +19,456 |
| Studio | 3,345,408 | 3,365,376 | +19,968 |

每个图多了 UI 的 `text_model_lines.obj` 和渲染器的 `text_bidi_levels.obj`、`text_visual.obj`、`text_visual_glyphs.obj`，程序均保留了这四个对象中的函数。富文本测量和跨样式连写仍只在 Markdown 和 Studio 留下函数。对照记录 `build/devtools/r5/c5-746/b4-final/{pe-report.log,comparison.json}`，核验两组共 22 份 MAP。另见[无窗链接](sdk-packaging.md#bidi-and-headless-links)，不把示例大小当作 SDK 或安装包大小。

第 748 轮对照第 746 轮，含配对括号、镜像、方向控制符、回退排版和编辑边界修正。这里按相同增量合并行：

| 示例 | 第 748 轮文件大小 (B) | 较第 746 轮每项 (B) |
| --- | ---: | ---: |
| 空窗、Dock、DataGrid | 2,048,512 / 2,313,216 / 2,144,768 | +16,384 |
| 图表、日期、地图 | 2,201,600 / 2,197,504 / 2,370,048 | +16,384 |
| Markdown、Studio | 2,422,784 / 3,382,272 | +16,896 |
| PDF、音视频 | 2,496,512 / 2,266,624 | +15,360 |
| 3D | 2,155,520 | +15,872 |

11 项直接导入未变，归一化哈希全部变化。各图增加 `text_bidi_{brackets,shaping,explicit,sequence}.obj`。这次所有 MAP 都有来自 `text_rich_measurement.obj` 的共享 `std::vector<BidiShapeSpan>` 析构和展开记录。其他九个程序只留下这两行；只有 Markdown 和 Studio 还保留 `measure_rich_text`、`append_rich_piece` 及跨样式连写。不能按对象文件名判定是否接入富文本。已复核两版 22 份 MAP 哈希，见 `build/devtools/r5/c5-748/b4-final/{pe-report.log,comparison.json}`。另见[无窗两项](sdk-packaging.md#bidi-and-headless-links)各 +512 B 的节对齐原因。

第 752 轮 Windows x64 Release 与第 748 轮同配置对照，涵盖期间的全部改动（含 Grid 观测与 Markdown 编辑），不能将差额单独归到光标算法。复核 22 份 MAP，11 项直接导入不变，归一化哈希均变化。

| 示例 | 第 752 轮文件大小 (B) | 较第 748 轮每项 (B) |
| --- | ---: | ---: |
| 日期 | 2,198,016 | +512 |
| Markdown、Studio | 2,438,144 / 3,397,632 | +15,360 |
| 空窗、Dock、表格、图表、PDF、地图、音视频、3D | 沿用第 748 轮 | 0 |

所有链接图均加入 `text_visual_caret.obj`、`text_visual_lines.obj` 和 `grid_trace.obj`，但只有 Markdown 和 Studio 留下了单行视觉步进、选区外缘与工作区命中函数。未发现多行定位入口或 `GridTrace` 专用符号。九个非 Markdown 程序的富文本对象仍只留下共享析构及其展开记录。结果见 `build/devtools/r5/c5-752/b4/{pe-report.log,comparison.json}`；只代表接入通用输入框**之前**的版本，不覆盖后续接入成本或 M2a 历史超限。

### 补充区连写与图表标签的链接成本

第 864 轮复核第 850 版原图与[第 862 版 Release](size-experiments.md#windows-四组同版实建)。两版均为 Windows x64、MSVC 19.44.35230、mcpp 2026.12.13.2、`/MT /O2 /DNDEBUG`。只替换工作区根路径后，原有 1,618 条编译命令全部相同。新图增加两个 DirectWrite 单元和图表的 `label.cpp`。14 个程序的显式库和原有对象仍按同一顺序链接。重新核对旧版重链与新版诊断共 28 份 MAP；下表不含三项探针。增量是两版全部变更的合计，不是新增对象的独占成本。

| Windows 示例 | 第 850 版 EXE (B) | 第 862 版 EXE (B) | EXE 增量 (B) | 单 EXE ZIP 增量 (B) |
|---|---:|---:|---:|---:|
| 空窗 | 2,083,328 | 2,089,472 | 6,144 | 3,437 |
| Dock | 2,346,496 | 2,353,664 | 7,168 | 2,666 |
| DataGrid | 2,177,536 | 2,184,192 | 6,656 | 2,964 |
| 图表 | 2,232,832 | 2,246,656 | 13,824 | 6,806 |
| 日期 | 2,250,752 | 2,257,920 | 7,168 | 3,684 |
| Markdown | 2,487,808 | 2,494,976 | 7,168 | 2,951 |
| PDF | 2,548,736 | 2,556,416 | 7,680 | 3,819 |
| 地图 | 2,395,136 | 2,401,792 | 6,656 | 3,516 |
| 音视频 | 2,301,952 | 2,308,608 | 6,656 | 3,009 |
| 3D | 2,187,264 | 2,193,920 | 6,656 | 3,685 |
| Studio | 3,450,880 | 3,464,192 | 13,312 | 5,895 |

11 项直接导入不变，时间戳归一化后的 PE 摘要全部改变。11 份新 MAP 都能定位到 `DWriteFeatures` 构造和 `dwrite_select_font`，未见私有字体作用域 `ScopedDWriteFontCollection` 的符号。按[唯一直接入口](size-experiments.md#windows-代码节按区间分账)计算，特性、字体集两个对象分别覆盖 2,591 与 2,020 B。字体集对象还承接了原有的系统字体查询，不是全部新增。只有图表与 Studio 保留了 `paint_label` 和 `fit_name`，对应标签对象覆盖 6,490 / 4,535 B。以上按一次原件 ZIP 统计，未消除时间戳对压缩的影响；旧版构建没有固定 Ninja 日志摘要，不比较耗时。

### 长表结构编辑的链接成本

第 114 轮加入[长表插删行](markdown.md#长表插行删行与撤销)和自适应重排，第 118 轮再修复全页源码列宽、预编辑草稿边界。两轮的 11 个 Windows Release PE 均重链接并核对 map 哈希，直接导入与第 99 轮相同。两轮的 Markdown 和 Studio 分别为 2,140,160 / 3,082,752 B，比第 99 轮多 **1,536 / 1,024 B**，其余九项文件大小不变。这是示例的功能成本，不是归档瘦身。记录 `build/devtools/r5/r2-studio-linked-{114,118}.json` 和 `r2-pe-maps-{114,118}/`。

第 122 轮重跑四条窗口路径的 Studio full，均到达 1,286,720 点，含预热的上传请求为 70 次，恢复原文。工作台未做十万行插删；该场景由[独立窗口探针](markdown.md#编辑后的可见行重排)核对。两者均为程序输入。

第 132–133 轮复核[整列与大范围事务](markdown.md#整列与大范围事务)。四条 Studio full 路径的点数、上传次数及恢复结果不变。Windows 11 项 Release 重链接通过，逐项核对 map 哈希；相对第 118 轮，直接导入和文件大小全部不变。Markdown / Studio 的 map 中 `.text*` CODE 长度之和分别为 1,522,244 / 2,277,056 B，各少 176 B，没有减小 EXE。记录 `build/devtools/r5/r2-studio-linked-133.json`、`r2-pe-maps-133/`。不是分发体积结论。

### 体积候选的窗口回归

- [Windows：启动到首帧和上传对照](size-experiments.md#windows-窗口对照)：DX12 / Vulkan × 普通 / 归档，11 个示例各启动 4 次，4 次 Studio 联合探针包含静音播放和恢复。短测时桌面锁定，不能据此批准性能基线。
- [Linux：段回收和 SVG 归档](size-experiments.md#linux-段回收与归档)：WSL2 中 10 个示例 × 4 种链接方式 × X11 / Wayland，8 次联合探针均通过。该轮未运行独立播放器，Studio 记录 `media=skipped`。普通 Release 的 Studio 为 11,258,240 B，仅加段回收为 4,518,080 B。这组数字来自 Linux 播放适配器接入前的快照，不能用作当前播放器或 Studio 的打包大小。两种窗口系统均为软件 Vulkan，不计入物理设备验收。
- [Linux Studio 独立预设](size-experiments.md#linux-studio-独立预设)：两次干净候选与一次路径归一化 Release，各在 Wayland / X11 上验证直链、段回收、有无外置 PDF 共 24 次首帧启动，另跑 6 次同图探针。两轮候选都用独立符号包还原了真实绘制栈。首帧启动不代表 PDF 已渲染，末页像素和同帧上传预算由独立探针检查。
- [Linux 五组优化矩阵](size-experiments.md#linux-studio-优化矩阵)：Release、O2、Os、Oz 与 Os + LTO 在 X11 和 Wayland 各 30 次进程首帧计时；同图探针另计数据、PDF、地图与 3D 阶段，每组 X11 30 次、Wayland 5 次短测，均不含预热。四种候选都通过独立符号栈恢复，最小的 Os + LTO 为 2,042,592 B，但两端启动 P95 相对未 strip 的同批 Release 分别增长 45.2% 和 38.6%，不设为默认。
