# M2b：文件热更新与参数预览

[对齐计划](superpowers/plans/2026-12-18-makepad-devtools-alignment.md) · [检查窗与截图](frame-inspector.md) · [帧观测](frame-observation.md)

本页介绍 H1、[H3 固定布局](#h3-固定布局预览)和[可变容器](#h3-可变容器与状态)。要同时编辑 Slang 源码和参数，改用 [M3 源码热更新](live-effects.md)；同一批次任一项验证失败，主题、参数、布局与程序均保持上一版。

## 改一次颜色，不重启窗口

在仓库根目录用 PowerShell 启动检查窗。以下命令先创建一份独立副本，便于试验删除和错误回退，不改仓库里的[示例配置](../examples/inspector/progress.live.json)。

```powershell
. ./scripts/dev/mcpp-env.ps1
$file = Join-Path $env:TEMP ("progress-" + [guid]::NewGuid() + ".live.json")
Copy-Item ./examples/inspector/progress.live.json -Destination $file
Write-Host "Edit: $file"
& $Mcpp run --release -p examples/inspector lab_inspector -- --live $file
```

1. 在 Progress A 拖动滑块，把它留在 75%。用编辑器打开终端输出的文件，改 `fill` 为 `"#FF0000"`，把 `demo.gap` 改为 `20` 并保存。A、B 两窗的进度条填充变红，滑块下移，原有进度不变。
2. 同时修改间距和颜色，把颜色故意写为 `"red"`。整次保存被拒绝，间距也不会生效。检查窗显示位置和原因，终端报告拒绝的版本和保留的版本。改对后保存即可继续。
3. 检查窗的 **Live rN** 是应用中的资源版本，**Snapshot rM** 是当前展示的截图版本。切回检查窗按 **F5** 刷新，**Tab** 切换目标。保存不会自动请求像素读回，旧图不会被标为新版本。
4. 用 `{"schema":1,"scene":"progress"}` 替换文件内容，或删除刚创建的副本。稳定缺失后恢复初始主题和默认颜色，滑块值不重置。关闭检查窗停止监听，关闭主窗 A 退出。不传 `--live` 时没有文件轮询。

## 配置范围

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

| 可选字段 | 类型与作用 | 省略时 |
|---|---|---|
| `theme.colors.demo.surface` | 窗口背景，`#RRGGBB` | 启动时的应用主题或场景默认色 |
| `theme.spacing.demo.gap` | 间距，0–24 逻辑像素，允许小数 | 原主题或 10 |
| `parameters.fill` / `parameters.track` | 100×20 进度条的已完成部分和底色，`#RRGGBB` | 绿色 / 蓝色 |
| `layout["demo/slider"].width` | 居中滑块宽度上限，96–200 逻辑像素；小窗再按实际可用宽度收窄 | 200 |
| `layout["demo/slider"].action` | 左右方向键仅能选 `adjust`（50 个百分点）或 `fine-adjust`（5 个百分点）；同步调整可访问性范围的大步长 | `adjust` |
| `layout["demo/hint"].visible` | 底部操作提示是否绘制，只接受 JSON 布尔值 | `true` |

`demo.surface` 和 `demo.gap` 各是一个完整的键。每次文件都是完整的覆盖集合，不与上一次文件合并。窗口自己设置的主题仍优先。默认用普通矩形绘制；同时传入 [`--effect <包路径>`](custom-effects.md) 时，`fill` 和 `track` 更新 S1 的颜色参数，不重编 Shader。不能在配置中写进度值、`effects`、Shader 源或任意 C++ 逻辑。

[解析器](../src/devtools/reload/live_config.cpp)只接受上述固定层级 JSON 子集。必填 `schema: 1` 和 `scene: "progress"`；上限 16 KiB，允许 UTF-8 BOM，字符串解码后限 96 个可打印 ASCII 字符。拒绝未知或重复键、非法颜色、越界或非有限数值以及尾随内容。语法错误带行列；文件错误和超限用 `0:0`。**空文件是错误，不等同于删除。**

## H3 固定布局预览

把下列配置保存到上述副本，或作为[预览会话](preview-session.md)的 `reload a` 参数（管道内写成单行）：

```json
{
  "schema": 1,
  "scene": "progress",
  "layout": {
    "demo/slider": { "width": 128, "action": "fine-adjust" },
    "demo/hint": { "visible": false }
  }
}
```

在 400×240 逻辑视口，滑块从 x=100、宽 200 变为 x=136、宽 128。点击 (110,160) 不再调整进度，(168,160) 对应 25%；向右一次变为 30%。进度条仍是 100×20。两窗保留各自的进度、元素 ID 和焦点。提示只是绘制项，不新增可操作节点。省略 `layout` 或改成 `{}` 可撤销布局覆盖，不重置进度。只有布局变化时也会发布新版本。

[登记规则](../include/cgpui/devtools/live_layout.hpp)按稳定键逐项开放属性和动作，由[解析器](../src/devtools/reload/live_layout.cpp)验证。未登记的场景连空 `layout` 也不接受。空节点、重复键、未登记动作、隐藏滑块、改变类型或写入值都会拒绝整批，不能借配置执行函数。与 H1 一起提交时，先校验完整候选，再对活动窗口应用，最后允许同步重绘。见[语法测试](../tests/devtools/live_layout_test.cpp)和[双窗交互测试](../tests/devtools/live_progress_layout_test.cpp)。

实测分为两条：用[检查窗的真实文件监听](frame-inspector.md#固定布局与真实文件保存)确认坏配置没有提前撤销布局，用[独立预览进程](preview-session.md#本地实测)确认新旧命中范围、方向键步长和 PNG。两条均覆盖 Win32 DX12 / Vulkan、WSL2 X11 / Wayland 软件 Vulkan。

## H3 可变容器与状态

不提供 `controls` 时仍是原来的三节点场景。下面将滑块移入一行，并添加百分比输入框；完整替换配置即可改成 `column`、交换顺序或删除子节点。文件和 CG1 的 `reload a` 使用同一个[受限语法](../src/devtools/reload/live_controls.cpp)。

```json
{
  "schema": 1, "scene": "progress",
  "controls": {
    "key": "demo/controls", "type": "row", "gap": 8,
    "children": [
      {"key": "demo/slider", "type": "slider"},
      {"key": "demo/value", "type": "number"}
    ]
  }
}
```

- 只允许这一层容器。`gap` 为 0–12 逻辑像素，默认 8；与容器上方的主题间距 `demo.gap` 独立。子项按声明顺序布局，窄视口压缩行内宽度。`children: []` 删除所有交互项，不删除进度条。
- 两个键、两种类型各最多出现一次，可交换类型。省略键、未知类型、重复键、重复类型、递归子项和任意动作均拒绝。`layout.demo/slider` 的宽度和动作只在该键确实对应滑块时有效，不能把属性隐式转交给另一个键。
- 百分比属于各窗口的业务模型；输入框只编辑最多三位 ASCII 数字，Enter 提交 0–100，Backspace 删除，Esc 或失焦放弃。输入草稿和预编辑不写入控件可访问性值或 CG1 字段。CG1 禁止读取任何包含输入框的帧的像素。
- 每个窗口独立持有一个[具名控件树](../include/cgpui/ui/keyed_widget_tree.hpp)，适用于小型、单一安装者的场景。跨顺序、换父时按键和角色保留身份及元素状态，不按数组位置或屏幕坐标恢复。移除、改名、换型后旧 ID 退休，重新添加也分配新 ID。行列切换替换容器，不丢弃同键同型的子项。配置验证失败不改变活动树。
- 提交时先更新两窗布局和资源版本，再请求重绘。若窗口缩到零尺寸或绘制推迟，[清理逻辑](../src/ui/workbench/keyed_widget_input.cpp)会立即禁用已移除的交互叶子，撤销其焦点、捕获、按下/拖动和输入状态，不等下一帧；恢复后只安装最新布局。合帧期间“删除再恢复”不会复用旧身份。Tab 切出立即清空编辑状态，未在当前输入框开始的组合提交不能写入新框。

参见[根窗输入生命周期](../tests/ui/keyed_widget_tree_test.cpp)、[双子窗重排和输入测试](../tests/devtools/live_progress_controls_test.cpp)与[独立预览协议](preview-session.md)。这些测试检查程序级输入、候选框放置请求和过期提交防护，不证明系统输入法已结束原生组合会话，也不代表 H4/H6 的跨进程状态迁移。

## 接入与帧一致性

- 仅预览程序链接 [cgpui.devtools](../packages/devtools/mcpp.toml)。用 [LiveSchema](../include/cgpui/devtools/live_config.hpp) 注册场景、颜色键、间距范围和参数名。`parse_live_config` 可独立验证字符串；`live_theme(original, patch)` 从原始主题构造新副本。
- [LiveFile](../include/cgpui/devtools/live_file.hpp) 只应指向可信本地普通文件。独立工作线程约每 20 ms 重新打开该路径，比对内容，不依赖时间戳、不扫描目录，兼容编辑器换名保存。稳定 100 ms 后在锁外解析，读回文件再次核对。析构停止并等待工作线程，不适用于会长时间阻塞的网络盘。
- [单槽结果缓冲](../src/devtools/reload/reload_buffer.cpp)只保留最新输入与至多一份待取结果。新输入立即作废旧任务和未取结果；重复内容不延长等待。工作线程实际串行执行，乱序完成用测试注入。
- [会话](../examples/inspector/live_session.cpp)在 UI 线程每 25 ms 调用 `take()`。[Progress 绑定](../examples/inspector/live_progress.cpp)拒绝过期批次；读取或解析错误保留最后有效版。语义相同的补丁清除旧错误，不重绘业务窗口。有效改动先更新活动场景参数和 `FrameObserver::set_resource_revision`，最后通过 `set_app_theme` 触发重绘，不重建 View。
- [帧观测器](../src/ui/observation/observer.cpp)在每次绘制开始时固定 `FrameSample::resource_revision`，成功呈现才发布。两窗各自确认同一版本，不保证物理显示器同时刷新。批次号可跳过，且与帧号独立。

## Windows 复测

```powershell
./scripts/dev/test.ps1 --profile release -p tests/devtools
./scripts/dev/test.ps1 --profile release -p tests/ui
./scripts/dev/test.ps1 --profile release -p tests/ui-testing
./scripts/dev/test.ps1 --profile release -p examples/component_lab
./scripts/dev/test.ps1 --profile release -p tests/architecture
python tests/ci/component_lab_baseline_test.py
. ./scripts/dev/mcpp-env.ps1
$old = $env:CGPUI_RENDERER
try {
  foreach ($backend in 'dx12','vulkan') {
    $env:CGPUI_RENDERER = $backend
    & $Mcpp run --release -p tests/devtools lab_live_probe -- $backend --measure
    if ($LASTEXITCODE) { throw "Live reload: $backend" }
  }
} finally { $env:CGPUI_RENDERER = $old }
```

- [防抖与乱序](../tests/devtools/reload_buffer_test.cpp)：虚拟时钟下每 1 ms 注入一次，共 100 次，只启动最后一份；倒序完成两个批次，旧错误不得覆盖新结果。[文件测试](../tests/devtools/live_file_test.cpp)另测实际换名、相同长度和时间戳、重复内容、超限、删除和恢复默认。
- [TestApp](../tests/devtools/live_progress_test.cpp)核对元素身份、窗口覆盖、焦点、无效配置和无操作不重绘、关闭 B 后更新 A。[帧测试](../tests/ui/frame_observation_runtime_test.cpp)核对绘制中途改变版本不污染当前帧。
- [原生探针](../tests/devtools/native_live.cpp)在独立临时目录写入配置，使用检查窗实际监听与计时器。通过 TestContext 聚焦主窗滑块并注入右方向键（25% → 75%，不是 OS 级按键）。核对实际后端、双窗口成功版本、像素、间距、滑块值与主窗焦点。A 依次显示绿底红条 → 错误保存后不变 → 蓝底绿条 → 删除后黑底绿条，B 保持白底与间距 4。两窗均检查进度条内 (60,10) 填充、(90,10) 底色，确认检查窗仍持有 r0 截图。终端出现一次 `expected #RRGGBB` 是预期的错误回退测试。

### 本机测量

Windows x64 MSVC 19.44.35230 Release，Core Ultra 9 275HX。两个后端均报告 Intel(R) Graphics 硬件，系统同名控制器驱动 32.0.101.8826。原生窗口可见，先完成以上功能检查，再连续交替保存两种配置。去掉 `--measure` 可只做功能检查。

| 后端 | 保存次数 | P50 | P95 |
|---|---:|---:|---:|
| DX12 | 50 | 166.634 ms | 182.191 ms |
| Vulkan | 50 | 156.553 ms | 176.516 ms |

从写临时文件前开始，至每 10 ms 的检查首次发现两个窗口最新成功帧都带新版本。包含写盘、换名、轮询、防抖、UI 调度、呈现及检测延迟；计时段不主动发起截图。每后端取升序第 25 和第 48 个样本，非 GPU 时间。两者均低于本机 250 ms 初始目标；未隔离系统负载、文件缓存或锁定显卡，不能推断其他设备、Linux、macOS 或 Shader 编译耗时。

## 双窗保存复测

2026-12-21 [Progress 原生回归](frame-inspector.md#progress-原生回归)分别运行纯 H1 与 H1 + S1。两种模式都通过双窗提交、错误保留旧版、修复及删除回退。另在同一入口加 `--measure-live`，只对普通矩形 H1 计时，不包含 [H2 源码编译](live-effects.md)。

| Release 环境 | 有效保存 | P50 | P95 | 双窗帧号（删除后 → 第 50 次保存） |
|---|---:|---:|---:|---|
| Win32 DX12，Intel(R) Graphics | 50 | 171.572 ms | 203.283 ms | 10 / 8 → 60 / 58 |
| Win32 Vulkan，Intel(R) Graphics | 50 | 171.803 ms | 203.054 ms | 10 / 8 → 60 / 58 |
| Xvfb X11 Vulkan，llvmpipe | 50 | 127.432 ms | 150.408 ms | 11 / 8 → 61 / 58 |
| WSLg Wayland Vulkan，llvmpipe | 50 | 124.885 ms | 150.085 ms | 10 / 7 → 60 / 57 |

本轮关闭时间线，先完成含像素核对的四步更新，再连续写入。原生程序确认双窗均已成功提交同一版本；[独立检查](../tests/ci/progress_timings.py)从删除后的 r4 和两窗帧号开始，逐次核对 r5 至 r54 无断档、两窗帧号各自严格递增、耗时为正，并重算第 25 / 48 个样本。任一条件不满足不生成成功报告。版本连续是此串行测量的要求，并非要求日常热更新禁止合并。

本机 Core Ultra 9 275HX。Windows 为 MSVC 19.44.35230、150%，在锁屏会话内读回；Linux 为 WSL2 Arch、GCC 16.2.1、LLVM 22.1.8 软件 Vulkan、100%。四组均低于 250 ms 初始目标。没有固定窗口前后台、缓存、系统负载或驱动状态，不据此给平台排名，也不把本轮与上面历史数据的差异归因于单项改动。原始序列在两份本地报告的 `checks[].timing`：Windows `build/devtools/runs/20261221T025407.817639Z-progress-win32/report.json`，Linux `build/devtools/r5/m4-linux-01/20261221T025309.428015Z-progress-both/report.json`。

## 关闭开发工具的消费者

运行 `python scripts/ci/size_report.py --measure --backend dx12 vulkan`。使用[体积比较工具](component-lab-baseline.md#比较两次发布体积)核对 [M2a](frame-inspector.md) 与本次同配置构建。五个消费者在两种后端请求下均正常退出。各 ZIP 仅含对应 EXE，已核对字节与 SHA-256。

| 消费者 | 本次 EXE / 暂存目录 B | 相对 M2a 增量 B | ZIP B |
|---|---:|---:|---:|
| lab_empty | 1,652,224 | 0 | 754,892 |
| lab_button | 1,711,104 | +512 | 781,526 |
| component_lab | 1,693,696 | +512 | 775,055 |
| hello_window | 2,043,904 | +108,032 | 951,608 |
| example_workbench | 1,857,024 | 0 | 850,571 |

**仅 `hello_window` 触发初始体积评审。** 文件增量为 `.text` +94,720、`.rdata` +8,704、`.pdata` +3,584、`.data` +1,024 B，直接导入 DLL 未变。两份构建间还有并行布局等改动。段差异不能归因到库成员，需要链接 map 或隔离对照；没有更新批准基线，也不能据此宣称瘦身完成。

第 749 轮重验两批实物：`hello_window` 为 1,935,872 → 2,043,904 B，16 项直接导入一致，两份 ZIP 均只含对应 EXE。两个工作区记录都是同一提交上有未提交改动；没有对应的 MAP、源快照和原始对象集，编译数据库也不等于最终链接清单。[当前五程序的 MAP](component-lab-baseline.md#五个程序的链接检查)不能反推这 108,032 B 来自哪项改动。超限仍保留。

独立 Progress 探针每后端预热 120 帧再采 1,200 帧，Intel(R) Graphics、逻辑 400×240、缩放 1.5。每帧普通分配 P50 与 M2a 一致：DX12 615 次 / 202,511 B，Vulkan 558 次 / 248,201 B。稳态字形与图片上传合计均为 0。这不是开启文件监听时的开销测试。
