# M2a：原生截图与独立检查窗

[主计划](superpowers/plans/2026-12-18-makepad-devtools-alignment.md) · [M1 观测与定位](frame-observation.md) · [受控预览子进程](preview-session.md) · [R0 计量口径](component-lab-baseline.md)

需要脚本查询两窗、点选、发动作或重载时，使用独立的 `lab_preview`。本页的 `lab_inspector` 是进程内检查窗，不接受外部控制管道。

只需经用户同意查看节点角色和命令数时，使用 [I5 本地只读检查](local-inspection.md)。它不复用本页的截图入口，也不继承预览动作权限。

## 运行检查窗

Windows PowerShell，在仓库根目录执行：

```powershell
. ./scripts/dev/mcpp-env.ps1
& $Mcpp run --release -p examples/inspector lab_inspector
```

[示例](../examples/inspector/main.cpp)打开两个独立的 Progress 窗口（A 初始 25%，B 初始 75%）和一个检查窗。检查窗启动时申请一次 A 的截图。切换窗口和刷新才会再次读回，不随拖动、动画或鼠标移动连续截图。

传入 [`--live <文件>`](live-reload.md) 可在不重启窗口的情况下调整颜色和间距。检查窗同时显示当前配置与上次截图的版本；**F5** 更新截图。不传参不会启动文件监听。

要直接在检查窗里调整已登记的样式，使用 [`--edit --live <文件>`](#i4-临时参数编辑)。单独传 `--live` 不开启编辑。

- 在 A 拖动滑块，检查窗保留之前的画面并标记为历史帧。回到检查窗点 **Refresh** 或按 **F5** 获取新帧。**Switch / Tab** 切换目标。
- 点预览内的滑块，可查看键、名称、值、逻辑边界、焦点和启用状态。**Live hit** 表示以同一帧代际调用窗口当前命中逻辑，没有向业务窗口发送鼠标事件。**Bounds candidate** 仅表示保存的边界包含该点，未模拟裁剪、遮挡或自定义命中；历史帧不会调用实时命中逻辑。
- 可点右侧节点，或在检查窗中直接键入 `demo/bar`、`slider` 等 ASCII 子串筛选显式键路径。用 ↓ / Enter 循环选择、↑ 选父级、Backspace 删除、Esc 清空。此示例只为三节点场景设计，节点列表显示前三行，不是大型树的虚拟滚动器。
- **F6** 在选中节点显式标记的绘制命令间循环。薄荷绿框标出节点，琥珀色叠层标出[当前命令的范围](#i2-绘制命令范围)。下方[绘制详情](../examples/inspector/panel_draws.cpp)显示 UI 命令序号、图元、层级、参数或间距来源、裁剪、透明度和仿射变换。没有标记时显示未知，不从像素位置臆测绘制者。查看历史截图时也只读该帧样本。
- 关闭 B 后仍可读已保存的画面，刷新不返回其他窗口的截图。关闭主窗口 A 退出。检查窗自身通过 `exclude_window` 排除，不参与树采集、像素读回或其他窗口的无障碍路由。

[可选工具包](../packages/devtools/mcpp.toml)不由 UI、应用或普通 Lab 引用。[预览映射](../src/devtools/inspect/preview.cpp)按实际 framebuffer 宽高比等比缩放，去掉留白后按两个轴分别映射到逻辑视口；不从 DPI 猜像素尺寸。sRGB 输入转换到线性 UNORM 预览纹理，不改原始像素或 Alpha。[选取逻辑](../src/devtools/inspect/selection.cpp)保留精确结果和几何候选的区别。工具只读取本进程中显式启用的示例，默认不写截图、不监听端口。画面和语义样本可能包含敏感信息。

## I2 绘制命令范围

在默认场景键入 `demo/bar`，先看整条轨道，再按 **F6** 看填充部分。A 窗口初始为 25%，按 **Tab** 切到 B 后重新从轨道开始，下一条是 75% 填充。用 S1 程序绘制时，整条进度条是一条效果命令，不按颜色拆成两个矩形。

[采集](../src/ui/observation/paint_trace.cpp)仅在启用绘制采样且明确标记归属后，为每条命令保存一个额外的局部矩形，不保留纹理、文字或效果句柄。[叠层](../examples/inspector/paint_outline.cpp)先按截图两个轴的实际缩放映射窗口裁剪，再用该帧的合成变换定位命令。旋转、错切和镜像保留原方向；裁剪不重复应用命令变换。历史帧不会读取目标窗口的新布局。

这是命令声明的范围，不是实际着色像素或命中区域。文字取排版框，阴影取投影前的盒子，圆角和透明像素不改变矩形；诊断颜色不继承被查对象的透明度。空框或非有限几何不画叠层。[样本结构](../include/cgpui/ui/paint_sample.hpp)已增加字段，需要同步重编使用该类型的库和应用。

## I2 Grid 轨道检查

```powershell
. ./scripts/dev/mcpp-env.ps1
& $Mcpp run --release -p examples/inspector lab_inspector -- --grid
```

`--grid` 单独使用，默认入口仍展示 Progress。[Grid A](../examples/inspector/grid_scene.cpp) 从左向右，**Tab** 切到从右向左的 Grid B。两窗都有三列、两行，第二、三列由 `nested` 子网格共享。点击预览中的卡片，或输入 `nested` 选中子网格，按 **↑** 回父网格，**Esc** 清空筛选。调整目标窗口大小后按 **F5** 刷新。

[叠层](../examples/inspector/panel_grid.cpp)用青色标列、橙色标行。**F6** 依次切换列与行，粗框是当前轨道，下方显示宽度或高度、轴向、边界线名、显式 / 隐式 / 继承来源。例：第一列宽 96 逻辑像素，`gap` 和 `separation` 均为 12；第一行使用分布对齐，窗口有剩余空间时实际分隔大于 `gap` 8。最后一条没有相邻轨道，显示 `-`。

检查窗读取[同帧样本](frame-observation.md#同帧-grid-轨道)，只按保存的几何选取，不转发输入，也不以命中结果推导轨道。主窗重绘后，旧画面、名称与框线一起保留，直到下一次捕获。每帧上限 4,096 条轨道，出现 `partial` 或 `Incomplete grid samples` 时不将缺失项当作空网格。

`--grid-smoke` 单独启动自动检查。它验证两个目标的独立截图票据、工具窗呈现、每个目标三个布局交点的颜色和面板选择。F6 检查绘制命令，不是工具窗像素对比。面板事件为程序输入，目标读回不是屏幕截图，均不替代真实输入、显示器或物理延迟验证。[无显示器用例](../tests/devtools/panel_grid_test.cpp)另用模拟截图传输验证历史帧、RTL 和叠层映射。

Windows 可用同一版程序分别回归原有入口和 Grid 入口：

```powershell
. ./scripts/dev/mcpp-env.ps1
foreach ($backend in 'dx12','vulkan') {
  $env:CGPUI_RENDERER = $backend
  foreach ($mode in '--grid-smoke','--smoke') {
    & $Mcpp run --release -p examples/inspector lab_inspector -- $mode
    if ($LASTEXITCODE) { throw "$backend $mode failed" }
  }
}
```

在未指定 `CGPUI_DX12_ADAPTER` 的新终端运行。第 751 轮 Win32 x64 Release 的 DX12 / Vulkan 均为 Intel(R) Graphics，非软件且无回退。两个后端各通过 A / B 两张不同票据，每张检查三个目标像素，共 12 点；同版 Progress 的 25% / 75% 与时间线回归均通过。证据：`build/devtools/r5/i2-751/probe2-verified.json` 和同前缀日志。只记 T2。

## I2 CSS Flex 检查

```powershell
. ./scripts/dev/mcpp-env.ps1
& $Mcpp run --release -p examples/inspector lab_inspector -- --flex
```

在[示例](../examples/inspector/flex_scene.cpp)的检查窗里，青色框表示行，橙色框表示子项。点击预览中的卡片，或按 **F6** 循环查看子项；粗框对应当前行和当前子项。点击行内间距或自动外边距只选中该行，点击行间空白只选中容器；再按 **F6** 分别从该行第一项或容器第一行开始。

输入 `review` 检查嵌套的纵向布局，按 **↑** 选回父容器，**Esc** 清空筛选，**Tab** 切换到主轴和换行方向都反转的窗口。调整目标窗口尺寸后按 **F5** 更新。历史画面按[同帧几何](frame-observation.md#同帧-css-flex-行与子项)选取，不触发目标窗口中的点击。

以 400 × 240 逻辑像素的初始窗口为例，内容宽 376。首行三个子项共宽 316，减去两段 10 的固定间距还剩 40，Draft 的两个自动外边距各得 20。第二行余 36，没有自动外边距，`space-between` 把这 36 平分给两段间距，所以显示 `spacing 28`。这两行可以用来区分间距和外边距。每帧最多采集 4,096 项，`partial` 表示部分容器没有样本。

`--flex-smoke` 是独立的[原生检查入口](../examples/inspector/flex_smoke.cpp)。它需要两个目标窗口及工具窗，逐窗核对方向、行分配、三个卡片内部像素、选择与父级返回。与 Grid 共用[同票据和适配器检查](../examples/inspector/layout_smoke.cpp)。F6 核对面板绘制命令，不是工具窗像素验收；程序事件和目标读回不代替真实键鼠或物理显示验证。[无窗用例](../tests/devtools/panel_flex_test.cpp)单独检查叠层与历史帧，使用模拟传输。

第 791 轮在第 775 版 Windows x64 Release 上复测。父进程持有可见桌面互斥，DX12 / Vulkan 各运行 `--flex-smoke`、`--grid-smoke` 和 `--smoke`，共 6 次通过。两种布局各后端都核对了两个不同目标和请求，Intel(R) Graphics、非软件、无回退，共 24 个目标像素；嵌套、F6、返回父项均通过，目标未收到工具窗输入。原场景的 25% / 75%、搜索、计时开关、时间线及捕获释放也通过，原场景日志不含软件回退标记。只计程序输入与原生窗口读回，不是物理设备全链路验证。

## I4 临时参数编辑

```powershell
. ./scripts/dev/mcpp-env.ps1
& $Mcpp run --release -p examples/inspector lab_inspector -- --edit --live examples/inspector/progress.live.json
```

在**检查窗**按 **F4** 或点 **Edit**，用 ↑ / ↓ 选行、← / → 调整，也可直接点行内的 − / +。对 A、B 两窗生效，不替换各自的进度、焦点或窗口主题覆盖。关闭页面（Esc / F4）保留临时值；**关闭检查窗**恢复最后一次接受的文件配置并停止监听。检查器退出不修改源文件。

| 字段 | 调节范围 |
|---|---|
| fill、track、demo.surface | 七种预设色和该字段的源色；从默认绿色向右一步是 `#FF7043` |
| demo.gap | 0–24，步长 1 |
| demo/slider.width | 96–200，步长 8；[换型或移除滑块](live-reload.md#h3-可变容器与状态)后显示 No slider，不操作其他键 |
| demo/hint.visible | 显示或隐藏 |

**Z** 撤销，至多 32 步；**R** 重置整组，重置本身可以撤销。**E** 显式将差异作为一行 JSON 输出到标准输出，只含场景标识、模式号与已改的叶属性。例如：

```json
{"schema":1,"scene":"progress","parameters":{"fill":"#FF7043"},"layout":{"demo/slider":{"width":192}}}
```

只把要保留的字段合入源配置；直接用差异替换整份文件会让未列出的配置回到默认值。没有隐式保存、剪贴板写入或自动截图。临时值不占用文件版本号：Live rN 和 Snapshot rM 仍指文件版本，不能凭两者相等就判断画面是当前帧。退出编辑页再按 F5 查看最新效果。内容有变化的合法重载清空临时值和撤销历史；相同内容、迟到的更新和错误配置都不覆盖临时值。

[编辑状态](../examples/inspector/progress_edits.cpp)和[差异导出](../examples/inspector/edit_diff.cpp)只供本进程的 Progress 示例使用；不提供任意属性、表达式或函数入口。与 `--watch-effect` 互斥，不扩展 CG1、I5 或普通应用权限。[模型测试](../tests/devtools/progress_edits_test.cpp)遍历 64 种字段组合，另测部分失败、布局和历史边界。[双窗探针](../tests/devtools/native_edits.cpp)验证像素、宽度、两个进度值、坏配置、换版、源文件不变及关窗恢复，详见[实测及体积](preview-experiments.md)。

## I3 时间线预览

点 **Trace / F7** 开始记录，再操作 A 或 B，例如在 A 里用方向键调整进度，或者[保存一次 Shader](live-effects.md)。事件和成功帧以 A、B 区分，会话级重载标成 All。[时间线页](../examples/inspector/panel_timeline.cpp)每次显示 8 条，最新在上。空格冻结或继续；↑ / ↓ 自动暂停并浏览较新 / 较旧的条目；Home 回到顶部但不恢复录制。再次按 F7 或 Esc 退出并清空，之前的截图和选中节点保持独立。

- [记录器](../examples/inspector/timeline.cpp)仅用于此示例，默认关闭，最多保留 128 条。暂停期间不补录。不主动读取像素、不保存输入文本、节点对象、程序和原始事件，不检查工具窗本身。编号是写入行的顺序，非时间戳；热更新可能同步触发绘制，故同版本的成功帧可能先于更新决策记录。
- 事件显示种类、目标视图和元素 ID、元素祖先数量、消费及取消状态。帧显示版本、焦点元素、指针捕获、提交与丢弃的绘制数和字形/图像上传字节。重载显示尝试版本、生效版本、结果和可用的错误位置。未提供或已饱和的数据用 N/A，确实测得的零计数仍显示 0。
- **Input changed** 对比同窗相邻两次观测的窗口焦点、键盘焦点元素及视图、指针捕获者。比如拖动 B 的滑块后松开，可以看到 `free → element #3 → free`。捕获者的元素和视图 ID 分开解释。记录不包含坐标、草稿或预编辑。它和其他条目共享 128 条上限。
- `Observed at #N` 指检测到变化的派发完成记录或成功帧的时间线序号，不是因果判定。事件间途经但未采样的状态不补写。首次观测、停止后重开、冻结后恢复或丢失该窗输入样本时重新建立基线。见[采样逻辑](../examples/inspector/timeline_input.cpp)和[交错与断点测试](../tests/devtools/timeline_input_test.cpp)。
- **Async request** 显示[哪次回调请求哪个窗口刷新](#异步刷新来源)，不是已呈现帧。成功帧可按 [F8](#f8-渲染器分段) 查看渲染器六段，按 [F9](#f9-ui-分段) 查看 UI 四段。摘要里的 CPU stages 仅为[渲染器阶段之和](../src/ui/runtime_renderer_diagnostics.cpp)。开启时间线会增加观测与检查窗绘制工作，性能测量应关闭它。

2026-12-21，Release `lab_inspector --smoke` 在 Xvfb X11、WSLg Wayland 各运行 3 次，均通过两窗选取、筛选、时间线控制以及单独的时间线呈现帧检查（图像命令为零）。启动暴露事件可使截图落后一帧；仅限冒烟模式，同一窗口代际最多重取 3 次，仍要求精确实时命中。此检查只确认渲染命令和成功帧，不等同于时间线整窗像素对照。

### F8 渲染器分段

在检查窗按 **F7**，操作 A/B 后用空格冻结，按 **F8** 将已有的成功帧行改为两行 CPU 明细。再按 F8 恢复焦点、绘制与上传摘要。录制中也能切换。切换不改变滚动位置、暂停状态或容量，不添加新行，不发起截图；退出时间线后恢复摘要。

| 第一行 | 第二行 |
|---|---|
| 帧号、`pace` 帧准入及同步、`prep` 资源准备、`acquire` 取图像 | 资源版本、`record` 命令录制、`submit` 队列提交、`present` 呈现相关 CPU 作用域 |

[记录器](../examples/inspector/timeline_presented.cpp)只复制成功样本已有的[六段 CPU 墙钟](../include/cgpui/renderer/renderer_frame_timing_diagnostics.hpp)，不从 UI 分段推算。检测到饱和、缺少总数或各段无法精确组成总数，整组不可用。单段为零时无法区分缺测与不足时钟分辨率，显示 N/A；非零且不足 1 微秒显示 `<1 us`，其余仅在[格式化](../examples/inspector/panel_cpu.cpp)时截断并按量级换单位。

这些作用域不包含整个事件循环或 UI 布局；不同后端工作划分不一定相同。特别是 DX12 的 pace 不含先前未就绪的探测，Metal 源码仅记录部分阶段。present 不是屏幕出光时间，提交也不是 GPU 执行时间。见[双窗与溢出](../tests/devtools/timeline_cpu_test.cpp)、[按键与绘制断言](../tests/devtools/panel_cpu_toggle_test.cpp)、[原生双窗票据逐段对照](../tests/devtools/shader_timeline.hpp)。

### F9 UI 分段

F7 录制期间按 **F9** 查看同一成功帧的 UI 线程墙钟。F8、F9 可直接互切，再按当前键恢复摘要。冻结、页码、录制状态和票据不变。暂停后仍能查看已记录的内容，关闭后清空。

| 行内字段 | 计时区间 |
|---|---|
| build | 调用视图生成、安装树，含构造时生成的快照；不含 after-render 回调 |
| layout | 布局和发布，包括相应的无障碍更新、主窗 IME 定位 |
| paint | 视图与元素向 PaintList 记录绘制命令 |
| forward | 转交图像失效、上传和命令给 RenderFrame，不是 F8 的设备队列 submit |

仅在录制时开启[独立计时](frame-observation.md#可选-ui-计时)。四段都在同一次成功绘制中完成才显示；缺失为 N/A，已采集但不足 1 微秒（含时钟同一刻度）为 `<1 us`。它们不覆盖等待取帧、观测树复制、截图、present 等整个生命周期；嵌套回调的工作可能在区间内，不和 F8 相加，不表示 CPU 自耗时或 GPU 时间。

### 异步刷新来源

例如开启 F7 再保存一次合法的 [Shader](live-effects.md)。按空格暂停，找到这次重载附近的 **Async request**。两行若有相同的 `Timer #N` 和 `Callback #M`，但分别标记 A、B，即同一次定时器回调请求了两个目标窗。下次触发同一计时器会产生不同的 Callback 编号。版本是发出请求时的资源版，不是将来一定呈现的版本。

记录[六类回调](frame-observation.md#异步回调的刷新请求)执行期间的请求，按原始意图分别显示；相邻多次请求可能只触发一帧，未发出请求的回调没有行。未包在这些回调中的直接调用不作来源推断。队列与未采样绘制按观察次序合并，不增加轮询；无后续事件或帧时可按空格取出并冻结。`Earlier requests lost` 表示观察器队列溢出，与时间线自身的 128 行滚动淘汰不同。见[标签、顺序与冻结回归](../tests/devtools/timeline_async_test.cpp)和[双窗定时器核验](../tests/devtools/shader_async.hpp)。

### 异步请求与分段实测

2026-12-21，Release：Win32 Intel Graphics（DX12、Vulkan），WSL2 Arch llvmpipe（Xvfb X11、WSLg Wayland，Vulkan）。四组各运行两次检查窗冒烟，每次在 A、B 两窗核对 F8、F9 互切及焦点、捕获变化。另在四组各运行一次[双窗 Shader 流程](../tests/devtools/native_shader.cpp)，每组 6 个检查点。对照定时器 ID、同一次回调的请求次序，以及[两窗时间线](../tests/devtools/shader_timeline.hpp)和各自票据的窗口、帧、资源版本、UI 四段与渲染器六段。没有用 A 窗的数据填 B 窗。

故意破坏 r4 时，Vulkan SDK 1.4.341.1 的外部 `slangc`（2026.1-52-gc8ddf20bb） 报语法错误后异常退出（Windows 3221225477、Linux -11）。CGPUI 拒收 r4，继续呈现 r3，修正后呈现 r5。这里验证的是应用的错误隔离，不是编译器正常退出。原始日志：`build/devtools/r5/m4-async-{smoke,shader}-02.log` 及 `build/devtools/r5/m4-linux-05/async-{smoke,shader}-02.log`。均为程序输入和 T2 读回。

### 未采样绘制与等待区间

F7 录制时，**No frame sample** 显示 A/B、绘制尝试编号、窗口代际、资源版本和[最后检查点](frame-observation.md#未发布样本的绘制尝试)。`Deferred` 表示等待，`Presented: observation limit reached` 表示呈现成功但采集超限，二者都不能当作 GPU 故障。没有对应的成功样本或可补看的截图。对成功帧做像素断言并留存失败区域，使用[独立的双窗用例](preview-session.md#失败记录与重试)。

未发布样本的绘制可能没有 after-frame 回调。[会话](../examples/inspector/session_trace.cpp)在下一次现有事件、被观察窗帧、重载决策或时间线操作前取出记录，不增加轮询或为缺失帧伪造回调。无后续活动时可能延迟出现。按空格或翻页先取出再暂停。观察器队列与时间线各限 128 条；前者溢出会在第一条保留记录上标明 `Earlier attempts lost`，这行也会随时间线正常淘汰。

2026-12-21 在 WSLg Wayland 的 Shader 回归中，r2 已经写入，检查两窗像素时，最近 128 行里有 117 行是 `not_ready`，导致决策行被挤出。现在只把**相邻、同窗、同代、同资源版、尝试号连续且中间未丢记录**的等待压成一行，显示完整起止编号。不合并其他检查点，不改变实际重试调度或队列。见[256 次连续等待回归](../tests/devtools/timeline_attempt_test.cpp)。单独复跑由连续 3 次失败变为包含联合回归在内连续 3 次通过，未增加容量或放松 Shader 断言；不是 Wayland 延迟优化结论。

### 派发明细与刷新请求

按 F7 后拖动 B 的滑块，暂停，找到 `Pointer button` 汇总。在它下面查看标有相同 `Event #N` 的[处理器返回记录](../examples/inspector/timeline_dispatch.cpp)。按 **Return 1 → 2 → …** 读调用返回次序（界面最新在上）。示例里滑块是命中目标，最终消费按键和请求重绘的是 Progress 视图；不能仅凭目标或祖先深度判断谁处理了事件。

| 行 | 如何解读 |
|---|---|
| Target / Bubble | 动态树实际调用的目标和祖先。禁用、缺失的节点没有调用行，消费或取消后不补写祖先。静态树只提供命中和祖先，处理由视图完成。指针捕获会重定向目标，运行时没有独立的捕获遍历。 |
| Click target / Click bubble | 指针松开或键盘激活后的合成点击，和第一次派发分开。只跟踪运行时直接调用，不拆开控件自己的内部转发。 |
| Action handler / View | 只记录启用并实际执行的处理器，按聚焦元素、视图、窗口、应用区分作用域，不复制动作名。动作先返回，调用它的元素或视图后返回。快捷键动作已消费不一定表示整个按键被消费。 |
| Scroll / Text selection / Accessibility | 显示真正使用的滚动节点、拖选起点所属输入框或无障碍处理节点。它们可能和当前命中节点不同。 |

**Request** 是同窗同步请求的最高级别：`render` > `layout` > `paint` > `none`，按调度合并前的意图记录。行内不重复归属嵌套处理器；事件汇总还包括派发前置处理和超出明细上限的请求。另一个窗口的请求、嵌套事件、事件完成回调和延迟任务不记入本次派发。它不能证明发生了新帧，也不是异步任务到帧的因果追踪。**Wall (incl.)** 是用单调时钟在调用两侧采样的墙钟时间，含构造上下文、嵌套回调和等待，不能相加，不能解释为 CPU 自耗时、GPU 时间或输入延迟。滚动与拖选的内建处理不单独计时，显示 N/A；计时器返回零则显示 0 ns。

[FrameObserver](../include/cgpui/ui/observation/observer.hpp) 的 `set_dispatch_limit(n)` 默认 0，最大 256。检查器仅录制时设为 32。只在现有 after-event 回调中把原始上下文引用传给 `observer.dispatch_trace(cx)`；获取的[不可变结果](../include/cgpui/ui/observation/dispatch.hpp)可以独立保留。复制上下文、回调结束、替换观察器、改变限额、窗口被排除或无处理步骤时返回空。运行时不向常规事件记录增加明细，也不安装第二个回调。`truncated` 表示单事件超限，只保留前缀；`older rows lost` 表示旧明细已被时间线的 128 行总预算淘汰。两者都不影响真实派发或最终结果。

回归：[目标与冒泡](../tests/ui/dispatch_trace_test.cpp)、[重入](../tests/ui/dispatch_trace_scope_test.cpp)、[静态树和快捷键](../tests/ui/dispatch_trace_preflight_test.cpp)、[滚动与拖选](../tests/ui/dispatch_trace_pointer_test.cpp)、[请求和计时](../tests/ui/dispatch_trace_invalidation_test.cpp)、[冻结与淘汰](../tests/devtools/timeline_dispatch_test.cpp)。

### 派发开销对照

独立目标 [lab_dispatch_cost](../tests/ui-testing/dispatch_cost.cpp) 通过 `scripts/dev/build.ps1 --release -p tests/ui-testing` 或对应的 `build.sh` 构建。三个 TestApp 轮换次序，分别不挂观察器、挂观察器但不录制、录制 32 步。预热 120 组，再测 2,400 组同键派发，每次核对祖先深度、视图消费和明细边界。只计驱动线程普通 C++ new，不含对齐分配、malloc、GPU 或检查窗绘制。每个深度的 2,400 组中，前两种模式的分配次数和字节数逐组相同；这不是说派发自身零分配。

2026-12-21，Release。把逐步扩容改为[复用现有祖先深度估算一次遍历与视图所需容量](../src/ui/observation/dispatch.cpp)，最多预留 32 步，不超过用户限额，首步消费或取消时不做深度预留。表中分配为最后一键的总次数 / 字节，5 轮读数一致。时间为每组“录制 − 挂载但关闭”的差取 P95，再取五轮中位数，单位 ns。

| 环境 / 动态节点 | 关闭分配 | 录制分配：优化前 → 后 | 额外墙钟 P95：前 → 后 |
|---|---:|---:|---:|
| Windows MSVC / 1 | 14 / 160 | 17 / 424 → 16 / 352 | 300 → 300 |
| Windows MSVC / 16 | 21 / 1,208 | 30 / 5,360 → 23 / 2,480 | 1,500 → 900 |
| WSL2 Arch GCC / 1 | 14 / 160 | 17 / 424 → 16 / 352 | 133 → 137 |
| WSL2 Arch GCC / 16 | 18 / 1,000 | 25 / 5,584 → 20 / 2,272 | 956 → 872 |

原始日志：`build/devtools/r5/m4-i3-cost-{01,02}.log`、`build/devtools/r5/m4-linux-03/i3-cost-{01,02}.log`。两批先后构建，存在并行负载和计时粒度差异；不能据此断言所有输入都更快。未测复杂控件内部转发、真实平台输入、屏幕输出或帧耗时。

### 派发明细的原生复测

2026-12-21，Release。每组 `lab_inspector --smoke` 两次，确认 B 窗按下、释放时实际进入滑块、视图消费、请求 render、计时可用、捕获变化和时间线独立呈现。另运行一次[双窗 Shader 探针](live-effects.md)，不加 `--measure`，验证 A 的按键、视图消费及 render 请求，两个窗口的帧和热更新结果。每组 6 个检查点都返回 `trace=ok`；故意损坏的 r4 被拒绝且保留 r3，r5 恢复。故意比较错误颜色的 8×8 区域均产生预期的 64 个差异。

| 窗口及设备 | Shader 报告目录 |
|---|---|
| Win32 DX12 · Intel(R) Graphics | `20261221T050005.344260Z-dx12` |
| Win32 Vulkan · Intel(R) Graphics | `20261221T050009.227087Z-vulkan` |
| Xvfb X11 Vulkan · WSL2 llvmpipe | `20261221T045750.564085Z-vulkan-x11` |
| WSLg Wayland Vulkan · WSL2 llvmpipe | `20261221T045753.072231Z-vulkan-wayland` |

Windows 报告根为 `build/devtools/runs/`，冒烟日志为 `build/devtools/r5/m4-i3-smoke-07.log`；Linux 均归档于 `build/devtools/r5/m4-linux-03/`，冒烟日志为 `i3-smoke-06.log`。探针使用 TestContext 与渲染器读回，属于 **T2**，不是 OS 输入、物理出光或时间线整窗像素比对。Windows 和 WSL2 各通过 326 项定向测试（287 项结构、1 项独立头、12 项派发/嵌套/调度、26 项工具和场景），不等于全仓回归。

### 同步捕获与输入迁移复测

X11 设置指针捕获时可以同步派发 `PointerCaptureChanged`。此前回调覆盖外层路由，按下、松开各被记成第二条捕获通知，丢失原始目标。[运行时](../src/ui/runtime_route_scope.cpp)现在按路由存储位置保存嵌套前的目标及祖先链，不回滚真实输入状态；[模拟回归](../tests/ui/nested_event_route_test.cpp)覆盖主窗、子窗、跨窗重入、回调内再次派发、延迟执行和关窗。采样可能先看到捕获通知，再收到已消费的按键；不以两者的先后推断原因。

2026-12-21，[新增冒烟步骤](../examples/inspector/smoke_input.cpp)通过 B 窗 TestContext 移动、按下、松开，分别核对两个命中滑块且被消费的按键和两次有序的捕获变化、焦点及对应观测序号，最后等待检查窗单独呈现时间线。Win32 DX12 / Vulkan、WSL2 Xvfb X11 / WSLg Wayland 软件 Vulkan 每组各两次通过。日志：`build/devtools/r5/m4-h3-smoke-01.log`、`build/devtools/r5/m4-linux-02/h3-smoke-02.log`。不等于物理鼠标输入或屏幕像素对照。

## 截图票据

```cpp
// 在 UI 线程，窗口激活后调用。observer 和 ticket 均由调用方跨帧持有。
ticket = observer.request_capture(runtime, window_id);
// 请求可能同步完成，也可能在稍后的成功帧中完成。不要在 UI 线程阻塞等待。
if (ticket.status() == cgpui::CaptureStatus::ready) {
  auto snapshot = ticket.frame();
  auto pixels = ticket.pixels();
  auto rgba = pixels->pixel_rgba8(10, 10);  // framebuffer 坐标
}
```

[CaptureTicket](../include/cgpui/ui/observation/capture.hpp) 的 `id()` 包含请求号、会话、窗口及其代际、最早可接受的成功序号和 surface 代际。**以票据自己的 frame 和 pixels 为一对**，不能把旧图配给之后的 `latest`。同一窗口最多一个等待项，默认每图上限 64 MiB。票据在 UI 线程读写，完成后的不可变样本和 RGBA8 数据可独立持有。调用方可以 `cancel()`；队列只持弱引用，尚未进入绘制时丢弃最后一份票据不会触发读回。

| 状态 | 含义 |
|---|---|
| `pending` / `busy` | 已请求重绘 / 已有等待项。绘制开始后到达的新请求留给下一次尝试。只有 begin 阶段的 `frame_not_ready` 保留票据等待调度。 |
| `ready` | [当前绘制尝试](../src/ui/observation/capture_attempt.cpp)在 present 前申请成功，present 成功后立即核对设备、尺寸及像素有效性并复制；帧事务提交后才可读。 |
| `unsupported` / `failed` | 后端不支持（包括 TestApp）/ 帧失败、申请或读回失败。不会把 renderer 上次成功保存的图冒充新图。申请被拒绝不阻断正常呈现。 |
| `invalidated` / `cancelled` | surface、DPI、实际读回尺寸或设备变化 / 手动取消、关闭窗口、排除窗口或销毁会话。旧票据不会重新激活。 |
| `limit_exceeded` / `unavailable` | 快照或像素超预算 / 窗口不可用、会话不符、已排除或不具备有效 framebuffer。 |

## Windows 复测

```powershell
./scripts/dev/test.ps1 --profile release -p tests/ui frame_
./scripts/dev/test.ps1 --profile release -p tests/ui element_tree_lookup
./scripts/dev/test.ps1 --profile release -p tests/devtools
./scripts/dev/test.ps1 --profile release -p tests/ui-testing
./scripts/dev/test.ps1 --profile release -p tests/architecture
. ./scripts/dev/mcpp-env.ps1
& $Mcpp run --release -p tests/ui-testing lab_observation_cost
$old = $env:CGPUI_RENDERER
try {
  foreach ($backend in 'dx12','vulkan') {
    $env:CGPUI_RENDERER = $backend
    & $Mcpp run --release -p tests/ui-testing lab_capture_probe -- $backend
    if ($LASTEXITCODE) { throw "Capture: $backend" }
    & $Mcpp run --release -p examples/inspector lab_inspector -- --smoke
    if ($LASTEXITCODE) { throw "Inspector: $backend" }
  }
} finally { $env:CGPUI_RENDERER = $old }
```

- [原生像素探针](../tests/ui-testing/capture.cpp)：Windows x64 Release，DX12 和 Vulkan 均核实实际后端，两个窗口分别为红、蓝背景。逻辑 400×240，DPI 1.5，实际 600×360。主窗成功帧 2 的进度条局部 (10,10) 为绿、(60,10) 为蓝；用 TestContext 聚焦并注入键盘右方向键后，帧 3 为 75%，两点均绿，焦点保留。副窗仍为 25%，(60,10) 仍蓝。每通道容差 2/255。不等同于操作系统级输入。
- [检查窗冒烟](../examples/inspector/smoke.cpp)：两后端各验证两个目标、检查窗排除、图像命令提交、实时候选、点选、父级和键筛选，不把命令提交当作检查窗最终合成像素逐点验证。[历史帧测试](../tests/devtools/live_pick_test.cpp)覆盖重绘、resize、关闭后仅可查看几何信息。
- [票据](../tests/ui/frame_capture_ticket_test.cpp)及[多窗口测试](../tests/ui/frame_capture_window_test.cpp)覆盖旧图、申请拒绝、准入等待、关闭中重入、读回错误、预算、代际与取消。设备变化在模拟 renderer 中注入，未宣称实机设备丢失恢复。macOS 和完整 T2 金图流程仍需验证。
- [M2c 自定义效果](custom-effects.md)允许用 `--effect` 加载离线包，配合 `--live` 更新两个窗口的颜色参数。[M3 源码热更新](live-effects.md)另用监督脚本启动，Windows DX12 / Vulkan 和 WSL2 的 X11 / Wayland 软件 Vulkan 有独立回归。

## Progress 原生回归

在仓库根目录运行[回归脚本](../scripts/dev/probe_progress.py)。完整模式下 Windows 和 Linux 共用双目标包，需要 [Slang、DXC 和 spirv-val](shaders.md)，Cocoa 使用 [Metal 单目标](custom-effects.md#固定后端与-metal)，只需 Slang。只测 M1、M2a、M2b 可加 `--basic`，不打包效果、不计 S1 通过。Windows 用 PowerShell 7，Linux 可以分别指定 `x11` 或 `wayland`。

```powershell
python -B scripts/dev/probe_progress.py --system win32 --jobs 1
```

```bash
# 需要同时能连接 X11 与 Wayland；也可以在 Wayland 会话中用 xvfb-run -a 提供独立 X11。
python3 -B scripts/dev/probe_progress.py --system both --jobs 3
# 也可在固定后端环境只跑一个 v2 目标；不抵扣默认双包检查。
python3 -B scripts/dev/probe_progress.py --system both --target vulkan
# Apple Silicon 原机待验；同一 Metal 包用于 S1 和 H1 + S1。
MACOSX_DEPLOYMENT_TARGET=26.0 python3 -B scripts/dev/probe_progress.py --system cocoa
```

Windows 完整回归可选 `--target dx12` 或 `--target vulkan`；Linux 只接受 `--target vulkan`，此时不再要求 DXC。`--basic` 与 `--target` 互斥。报告的 `requested_target` 为单目标名称、`dual` 或基础模式的 `null`，请另查每条记录中的实际后端。

每次通过仓库构建入口定位本次 Release 产物，用临时副本串行运行，单进程超时 40 秒。输出 `build/devtools/runs/<时间戳>-progress-<系统>/report.json`，含二进制和可选效果包 SHA-256、实际窗口系统、后端、适配器、软件标记、检查点与回退版本。检查系统使用[原生窗口句柄](../tests/support/native_probe_surface.hpp)，不以请求的环境变量代替。报告不保存构建事件、临时路径或图像。加 `--measure-live` 可在普通 H1 场景中[另测 50 次保存](live-reload.md#双窗保存复测)，不对组合模式或 Shader 源码编译计时。

[截图程序](../tests/ui-testing/capture.cpp)曾在主窗按键派发时同步收到子窗成功帧，读到尚未申请的票据，打印 `capture 0 status=0` 后又以成功退出。[回调保护](../tests/support/native_probe_frames.hpp)只允许外层操作票据，注入后重新检查全部已申请项；调用退出前锁定第一次终态，迟到的重绘不能覆盖结果。[报告检查](../tests/ci/progress_report.py)还要求完整且有序的帧和像素，除 H1 故意制造的单条指定错误外，任何 stderr 都使本轮失败。不会仅凭退出码 0 通过。

### 2026-12-21 回归结果

| 系统与后端 | 设备与实际截图 | M1 观测 | M2a 主窗 / 子窗帧号 | H1、S1、H1 + S1 |
|---|---|---|---|---|
| Win32 DX12 | Intel(R) Graphics，150%，600×360 | 1 → 2 | 2 → 3 / 2 | 三项通过 |
| Win32 Vulkan | Intel(R) Graphics，150%，600×360 | 1 → 2 | 2 → 3 / 2 | 三项通过 |
| Xvfb X11 Vulkan | llvmpipe，100%，400×240 | 1 → 2 | 2 → 3 / 1 | 三项通过 |
| WSLg Wayland Vulkan | llvmpipe，100%，400×240 | 1 → 2 | 2 → 3 / 1 | 三项通过 |

- 四组各 5 项。M1 直接设置进度，两个成功帧各 3 个节点。M2a 仍要求票据本身的最早帧、主窗 25% 蓝 → 75% 绿、子窗 25% 蓝，以及各自红、蓝背景。S1 另测每帧 4 条效果提交与变换、裁剪和遮挡。纯 H1 和 H1 + S1 都是 r1 → r1（第 2 行第 37 列报错，拒绝 r2）→ r3 → r4；仅本批次从 r1 开始。
- 本地报告：Windows `build/devtools/runs/20261221T024932.857761Z-progress-win32/report.json`；Linux 归档 `build/devtools/r5/m4-linux-01/20261221T024859.354605Z-progress-both/report.json`。Linux 是 WSL2 Arch 软件 Vulkan。除 M1 外，输入使用 TestContext，输出为渲染器读回，属于 T2。不是 OS 键鼠、桌面合成、异 DPI 双屏拖放或拔屏验证。

### 固定布局与真实文件保存

2026-12-21，沿用上面的完整矩阵复跑，四组各 5 项通过。现在 [Live 探针](../tests/devtools/native_live.cpp)通过文件换名保存[窄滑块配置](../tests/devtools/live_saves.hpp)，同时改主题、颜色与 H3 布局。普通绘制和 S1 绘制均核对两窗实际滑块居中、进度、焦点、窗口主题优先级、颜色及截图版本。每组实际宽度按保存 → 拒绝 → 修复 → 删除依次为 **128 → 128 → 200 → 200**，资源版本为 **1 → 1 → 3 → 4**。第二次非法颜色不能提前撤销布局。计时循环仍只交替原始 H1 内容，本批没有重测 P95。

报告：Windows `build/devtools/runs/20261221T033236.453196Z-progress-win32/report.json`，Linux `build/devtools/r5/m4-linux-01/20261221T033208.715984Z-progress-both/report.json`。与[专用管道批次](preview-session.md#本地实测)分开记录，文件保存测试不证明独立进程控制，反之亦然。

接入可变容器和嵌套路由保护后，按相同条件再跑一次，Windows 和 Linux 分别通过 10 项。报告：`build/devtools/runs/20261221T042557.826496Z-progress-win32/report.json`、`build/devtools/r5/m4-linux-02/20261221T042204.324408Z-progress-both/report.json`。这轮文件保存仍使用固定布局；可变容器由 [CG1 重载](preview-session.md#可变容器与短会话复测)及双窗状态测试覆盖。

## 1,000 节点开销

[独立探针](../tests/ui-testing/observation_cost.cpp)对两个 TestApp 实例分别关闭和开启只读观察，每种场景预热 32 对，再交替先后顺序绘制 240 对。每帧校验 1,000 节点、来源及帧号，不截屏。以每对 `draw_frame` 墙钟耗时之差取 P95，不是两个 P95 相减。下表为 Windows Release 五轮新旧程序交错运行，各轮统计量再取中位数，单位 ms。

| 场景 | 关闭观察 P50，优化前 → 后 | 开启观察 P50，优化前 → 后 | 额外耗时 P95，优化前 → 后 |
|---|---:|---:|---:|
| 静态树 | 0.215 → 0.211 | 0.409 → 0.288 | 0.251 → 0.124 |
| WidgetTree | 2.851 → 0.635 | 3.279 → 0.749 | 1.056 → 0.452 |

[元素存储](../src/ui/element_tree_storage.cpp)对连续 ID 先按相对偏移定位并验证完整 ID，不增加常驻索引；不匹配回退查找。[回归测试](../tests/ui/element_tree_lookup_test.cpp)覆盖换根、删除、重排、越界和挂载重入。[采集器](../src/ui/observation/collector.cpp)按静态树大小或根的直接子项数预留有上限的空间，不额外遍历。这是两项改动的组合对照，含系统调度与分配器噪声。并行工作区构建，不拆分单项收益，不代表真实窗口 CPU 自耗时、GPU 时间、复杂深树或完整 P0 验收。

## 关闭工具的消费者复测

运行 `python scripts/ci/size_report.py --measure --backend dx12 vulkan`。Windows x64 MSVC Release /MT，结果 `build/size/20261218T175606.185012Z/report.json`。对照 [M1](frame-observation.md) 的 `20261218T172049.222378Z`，下表单位均为字节。ZIP 各含一个主程序，已核对归档内容、长度与 SHA-256。

| 消费者 | EXE | 相对 M1 | ZIP |
|---|---:|---:|---:|
| lab_empty | 1,652,224 | +1,536 | 754,728 |
| lab_button | 1,710,592 | +512 | 781,358 |
| component_lab | 1,693,184 | +1,536 | 774,604 |
| hello_window | 1,935,872 | +8,192 | 894,356 |
| example_workbench | 1,857,024 | +512 | 850,423 |

五个消费者均按两种后端请求启动成功。独立进度探针确认实际后端与硬件 Intel(R) Graphics，逻辑 400×240，DPI 1.5，各预热 120 帧再采 1,200 帧。DX12 普通分配 P50 为 615 次 / 202,511 B，Vulkan 为 558 次 / 248,201 B，均与 M1 一致；稳态字形及图片上传合计均为 0。工作区同时存在 Grid 等改动，不能把 EXE 差值全部归因于调试工具，也没有据此宣称二进制已经缩小。
