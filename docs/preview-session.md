# M4：受控 Progress 预览会话

修改 C++ 后要保留进度和逻辑焦点，另用 [H4 / H6 重建恢复](rebuild-progress.md)。该模式以新进程和独立管道完成交接；普通会话拒绝 `handoff`，不能通过 `reload` 替换程序。

[对齐计划](superpowers/plans/2026-12-18-makepad-devtools-alignment.md) · [检查窗](frame-inspector.md) · [布局与主题](live-reload.md) · [帧观测](frame-observation.md)

[监督脚本](../scripts/dev/preview_session.py)通过仓库的 mcpp 构建脚本编译 Release，核对本次构建的目标、主机、配置和产物路径，将 `lab_preview` 复制到本次会话临时目录再启动。只控制这个副本的两个 Progress 窗口，不接受 PID、其他可执行文件、脚本或网络地址。普通应用、SDK 和 `lab_inspector` 不启动该入口。只在信任的本地工作区使用，**进程分离不是安全沙箱**。

## 快速使用

在仓库根目录运行。需要桌面会话、相应渲染后端、Python 和 mcpp；不依赖 Slang。窗口会在批次结束后关闭。

```powershell
# 不授权读回：验证握手、交互、重载、错误路径，以及 capture 被拒绝。
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --probe

# 同一会话依次读树、操作 B 与 A、修改布局和颜色、导出 A 的新帧。
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --allow-capture `
  --command "tree a" --command "act b demo/slider left" --command "act a demo/slider right" `
  --command 'reload a {"schema":1,"scene":"progress","parameters":{"fill":"#FF0000"},"layout":{"demo/slider":{"width":128,"action":"fine-adjust"},"demo/hint":{"visible":false}}}' `
  --command "capture a"

# 先启动默认会话，再启动显式授权会话；只记录采样点，不导出整图。
python -B scripts/dev/preview_session.py --system win32 --backend vulkan --jobs 1 --probe --allow-capture

# 单独验证启动时和握手成功后的非法控制字符、超长行和半行断开。不可与读回授权合用。
python -B scripts/dev/preview_session.py --system win32 --backend vulkan --jobs 1 --probe-disconnect
```

以上用 PowerShell 7 的原生命令参数传递。Linux 示例：

```sh
xvfb-run -a -s "-screen 0 1920x1080x24" python3 -B scripts/dev/preview_session.py --system x11 --backend vulkan --jobs 3 --probe --allow-capture
python3 -B scripts/dev/preview_session.py --system wayland --backend vulkan --jobs 3 --probe --allow-capture
```

第二行需要运行中的 Wayland 合成器。指定的系统和后端要与运行中的两个窗口一致；脚本不把回退当成成功。Cocoa / Metal 提供参数入口，尚未在 macOS 复测。

每次成功构建后分配独立的 `build/devtools/runs/<UTC>-session-<system>-<backend>/`，终端输出路径。`report.json` 包含协议、构建标识、程序 SHA-256 和受限回执或检查结果，不存构建事件、请求正文或原始事件。批次遇到非 `ok` 回执即停止，保留该回执并以 1 退出。传输错误、握手失败或子进程异常退出不生成成功报告。上例中第一个请求是自动握手，所以图像为 `6-a.png`。

## 允许的命令

| 命令 | 行为 |
|---|---|
| `windows` | 自动执行一次；也可显式复查。返回 A/B 的窗口号、代际、成功帧序，以及系统、后端、适配器和本次读回授权。客户端拒绝中途换窗、换设备或权限变化。 |
| `tree a` | 从成功帧导出根、`demo/bar` 和已登记控件的结构、边界、视口、缩放、进度、焦点和资源版本。A 初始 25%，B 初始 75%。不是任意控件树序列化。 |
| `pick b 200 160` | 非负整数逻辑坐标。只认可当前帧在当前窗口的真实命中测试；返回命中的滑块或输入框的实际键，其他位置返回 `miss`，视口外返回 `outside`。不派发指针事件。 |
| `act a demo/slider right` | 仅允许滑块的 `left` / `right`。在目标窗口用 TestContext 聚焦并派发按键，核对新成功帧的焦点及预期百分比。步长由该窗口的可访问性范围给出。可加后缀 ` trace`，要求在派发返回时确认同窗新键盘事件、目标为该滑块、已消费且未取消，成功额外返回 `dispatch` 序号。普通命令回执不变。 |
| `wait a 2 75` | 等到帧号至少为 2 且进度为 75%。不使用固定睡眠推断成功。 |
| `reload a {"schema":1,"scene":"progress"}` | 仅 A 可提交完整 [H1/H3 配置](live-reload.md)。此例撤销覆盖，不重置进度。新配置用请求号作为版本，确认 A、B 两窗版本一致才成功。语义相同不升级；拒绝时只返回行、列和保留版本。不是 H2 源码编译或 H4 重启。 |
| `capture a` | 默认 `denied`。仅启动时授权后可用，同一票据的成功帧与 RGBA8 像素绑定；最多 16 MiB。批次只导出明确请求的窗口，保留原始字节并标注线性或 sRGB。不是桌面截图。 |

授权只覆盖这两个示例窗口。导出前验证节点数量、键、父子关系、角色和百分比格式；不传任意文本、草稿、预编辑、剪贴板内容或原始事件。未知结构拒绝导出。不要直接复用在含业务数据或敏感区域的应用中。

配置[可变容器](live-reload.md#h3-可变容器与状态)后，`tree` 增加 `demo/controls` 的边界、`children`（如 `demo/value:number,demo/slider:slider`，空为 `-`）、各叶子的边界和 `editing`（输入框焦点）。`focused` 仍指滑块。无容器时不增加字段。`act` 只接受当前滑块的实际键，不向输入框发键。**只要存在 number，即使未聚焦并且已授权，capture 也返回 denied**。请求前和票据完成后均检查角色，不能靠交换键绕过。

## Win32 系统无障碍实测

本项单独按 **T3 / Windows UI Automation** 记录。需要 Windows 桌面、Windows PowerShell 5.1、.NET UI Automation、Python、mcpp 和对应后端。仅在可信工作区运行：

```powershell
python -B tests/ci/preview_uia_probe.py --backend dx12
python -B tests/ci/preview_uia_probe.py --backend vulkan
```

[启动器](../tests/ci/preview_uia_probe.py)只接受后端选项，自行构建并启动临时目录内的预览副本。不给读回权限，不使用 CG1 的 act、reload 或 capture。[独立 UIA 客户端](../tests/ci/preview_uia_client.ps1)核对本次进程的完整映像路径、窗口归属、系统标题和 UIA 名称；不搜索全桌面。Windows 在 A 的 UIA 子树中也列出了它拥有的 B 窗，因此在每个 HWND 的直接子项中查唯一的 Completion 滑块，而不递归进入另一扇窗。要求滑块是叶节点，已启用、可聚焦、可写，范围 0–100，步长 1 和 50。

| 步骤 | 输入来源 | 系统 UIA 与 CG1 都应读到 A / B | 实测成功帧 A / B |
|---|---|---|---|
| 初始 | 无 | 25 / 75 | 1 / 1 |
| 改 B | UIA RangeValue.SetValue(61) | 25 / 61 | 1 / 2 |
| 改 A | UIA RangeValue.SetValue(38) | 38 / 61 | 2 / 2 |

每次修改后用 CG1 等待目标窗帧号推进且数值符合预期，再检查两窗及资源版本 0，下一次 UIA 读数使用新客户端。只要求目标窗帧号前进，不写死上表的帧号。[离线负例](../tests/ci/preview_uia_fixture_test.py)验证帧号不变、误改另一窗、会话关闭等情况必须失败或停止，不计 T3。

2026-12-21，Win32 x64 Release、Intel Graphics，DX12 和 Vulkan 先各两次，四次均通过并正常退出。日志 `build/devtools/r5/m4-uia-{dx12,vulkan}-{06,07}.log`。结构检查通过后又用同一个预览二进制在每个后端各复测一次 UIA，以及独立的 T2 默认与授权会话，见 `build/devtools/r5/m4-uia-paired-08.log`。

系统标题在[创建 HWND](../src/platform/win32/win32_window_proc_lifecycle.cpp)时由默认消息处理保存。[无显式名称的根节点](../src/platform/win32/win32_uia_provider.cpp)让系统读取原生标题，显式名称优先。只有[片段根](../src/platform/win32/win32_uia_provider_state.cpp)返回 HWND 宿主，虚拟子项不会循环挂回整窗。见[原生标题及重命名](../tests/platform/win32_child_window_ownership_test.cpp)和[提供器回归](../tests/platform/win32_uia_provider_object_test.cpp)。

这不是读屏软件、鼠标键盘、中文 IME、菜单、激活、Dock 拖放或实物双屏测试；无截图，也不测物理输入到显示的延迟。

## Win32 原生菜单实测

**T3 / Win32 应用菜单栏与加速键**，独立于上面的 UIA 客户端和 CG1 预览。2026-12-21，Windows x64 Release，`win32_native_menu_` 组 6/6 通过，见 `build/devtools/r5/m4-os-menu-01.log`。在仓库根目录重跑：

```powershell
./scripts/dev/test.ps1 --profile release -p tests/platform win32_native_menu_
```

其中[双窗集成测试](../tests/platform/win32_native_menu_integration_test.cpp)创建主窗 A 和子窗 B。每次安装、替换或清空菜单时，核对两个 HWND 上的原生菜单及注册的加速键数量。测试只向本进程的目标 HWND 投递 `WM_KEYDOWN` 和 `WM_KEYUP`，由平台消息循环经 [TranslateAcceleratorW](../src/platform/win32/win32_native_menu_accelerator_table.cpp) 转换，不直接发送菜单命令。八次按键按下表依次执行：

| 菜单 | 目标窗与键 | 预期 |
|---|---|---|
| File | A F13 → B F14 → B F13 | 两窗各收到一次 `file.open`；F14 已注册，但 Save 禁用，不派发命令。 |
| 替换为 Edit | B F13 → A F15 → B F14 | F13 恢复为普通按键；A 收到 `edit.undo`，B 收到 `edit.redo`。 |
| 清空 | A F15 → B F14 | 两窗均无菜单，两个键均恢复为普通按键。 |

每次以目标窗收到抬键为检查点，核对命令只送达目标窗一次、来源为加速键、动作名和原生菜单项 ID 一致；已撤销的快捷键必须重新产生普通按下事件。此项不测试鼠标展开和点击菜单、窗口激活、真实键盘或渲染后端，不计入 T4/T5。

## Win32 双窗输入法定位

**T3 / IMM32 接口**。运行 `./scripts/dev/test.ps1 --profile release -p tests/platform win32_ime_`。在[定位测试](../tests/platform/win32_ime_placement_scale_test.cpp)中，两个自有 HWND 临时共用同一个私有 HIMC。通过 `SetFocus` 切换焦点，发送模拟 `WM_DPICHANGED`，直接从 IMM32 读取组合窗的 `CFS_POINT` 和候选窗的 `CFS_EXCLUDE`，最后恢复两个窗口原有的关联。读取失败不能记通过。

主窗仅设置一次逻辑锚点 (24,36) 和候选矩形 (30,42,6,18)。144 → 96 → 144 DPI 往返时，锚点应为 (36,54) → (24,36) → (36,54)，排除区右下角应为 (54,90) → (36,60) → (54,90)。子窗不另设候选矩形，按组合矩形回退；192 DPI 聚焦时核对 (20,40) 和排除区 (20,40,28,56)。后台窗设置或缩放都不能改变前台窗的表单，切回后无需再次设置。

2026-12-21 Windows x64 Release，初跑降至 96 DPI 后仍读到 (36,54) 和 (45,63,54,90)，退出 8。逻辑锚点未变，运行时不会重发。现由 [Win32 缩放](../src/platform/win32/win32_window_size.cpp)和[获得焦点](../src/platform/win32/win32_window_events.cpp)触发[物理坐标重算](../src/platform/win32/win32_window_ime_placement.cpp)，只写当前焦点窗。见 `build/devtools/r5/m4-os-ime-red-02.log`、`m4-os-ime-07.log`，修复后同组 2/2 通过。未切换系统输入法，未验证中文实际组词、屏幕候选窗、物理跨屏或触控。

## 失败记录与重试

只复跑登记的双窗用例：进度条重载、[控件换型与滑块恢复](#控件换型与滑块恢复)或[无截图的热更新回退](#无截图的热更新回退)。**不执行任意命令日志**。前两项要求显式授权读回，第三项拒绝读回授权。先看进度条用法，在仓库根目录运行：

```powershell
# 正常预期；成功返回 0。打开输出目录的 index.html 查看步骤。
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --allow-capture --check-bar

# 负对照：只把断言预期设为红色，不改变实际填充。预期返回 1。
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --allow-capture --check-bar FF0000

# 用上行输出的目录名（不含路径）重试；不会修正预期或覆盖首跑。
$runId = Read-Host '失败首跑的目录名'
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --allow-capture --retry-bar $runId
```

也可运行 [三次独立进程的联合回归](../tests/ci/preview_replay_probe.py)：`python -B tests/ci/preview_replay_probe.py --system win32 --backend vulkan --allow-capture`。Linux 用 `python3`、`--system x11`（可加 Xvfb）或 `--system wayland`。仅在正常预期通过、负对照和重试均按预期失败、首跑文件摘要不变时，联合回归才成功。

1. [用例](../scripts/dev/preview_bar_case.py)握手，检查 A=25%、B=75% 与 400×240 布局。先 B 向左、再 A 向右，核对实际派发序号递增，按 A 的本次成功帧号等待 75%。先检查 A 默认绿色，再同步重载：间距 20、滑块宽 128、实际填充线性 RGB 字节 `40C080`。两窗帧号都须前进，资源版本须等于本次重载请求号。分别检查重载后的 A、B，最后复查窗口身份与帧号。首次失败即停止，不重发动作。
2. 每张图只配合同一票据的树、视口与帧使用。[比较器](../scripts/dev/preview_bar.py)将逻辑 100×20 的 `demo/bar` 投影到实际像素，向内取整再去掉 1 像素外缘；像素中心到填充边界距离 ≤1 像素的列不计分。纯色预期按该票据的 linear 或 sRGB 编码计算，不透明 RGBA8，每通道容差 2。这个区域没有文字、时钟或随机内容，seed 固定为 0，字体哈希为 null。不是文字基准、整窗金图或授权导出其他区域。
3. [每次尝试](../scripts/dev/preview_replay.py)写独立的 `report.json` 和[离线页](../scripts/dev/preview_replay_view.py) `index.html`：构建、预期、资源摘要、窗口别名、实际输入派发与回执、脱敏树、版本、比较结果和退出状态。仅成功呈现且像素不符时才写 `expected.png`、`actual.png` 和 `diff.png` 三张区域图。差异图洋红为不符、灰为忽略、黑为相符。超时或断连标记未确认，不把先前图像当作失败帧。`report.json` 中 `clean_exit` 和断言是否通过分开记录。运行时没有发布样本的绘制可在 [F7](frame-inspector.md#未采样绘制与等待区间) 另看检查点。
4. [重试入口](../scripts/dev/preview_retry.py)仅接受本地 `build/devtools/runs` 中同系统、同后端、已握手的失败首跑 ID，限制 64 KiB、拒绝重复键和不匹配的用例与资源。重新构建、重新授权、重新解析窗口及代际，用本次的请求号与等待条件。旧步骤、句柄、超时、路径、图像和权限均不执行或继承。适配器名摘要、软硬件类别、DPI、视口、已知尺寸或编码不同则标未验证并非零退出。构建摘要是否相同另列，允许修复后重试。摘要用于关联，不是签名。重试只描述本次结果，不消除首跑失败；不自动更新基准。

### 控件换型与滑块恢复

```powershell
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --allow-capture --check-slider
# 对照组：只改变预期颜色，失败后用该次输出的目录名重新授权复跑。
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --allow-capture --check-slider FF0000
$runId = Read-Host '滑块失败首跑的目录名'
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --allow-capture --retry-slider $runId
# 三个独立进程，另核对首跑文件摘要与两次重载的帧号。
python -B tests/ci/preview_replay_probe.py --system win32 --backend dx12 --jobs 1 --allow-capture --slider
```

1. [两个场景共用的检查](../scripts/dev/preview_case.py)先定位 A、B，向 B 发左方向键、向 A 发右方向键，将数值变成 B=25%、A=75%，核对滑块焦点、实际按键派发和成功帧。
2. [换型用例](../scripts/dev/preview_slider_case.py)先将原来聚焦的 `demo/slider` 改为数字框，用 `demo/value` 作为滑块。第 7 步**只读 B 的树**，验证控件角色、几何、旧焦点已释放、未进入编辑态和数值未变；不读取数字框内容，不截取带编辑器的画面。第二次重载移除数字框，只保留 128 宽的 `demo/slider`。两次重载均要求两窗帧号前进、版本等于各自请求号。
3. 第 9 步只获取 B 的一张同票据图，确认恢复的滑块没有继承旧焦点。以 400×240 视口中的水平中心带[比较](../scripts/dev/preview_slider.py)旧轨道位置已恢复背景、新填充、圆形滑块和轨道。取逻辑 x=[116,268)、y=[158,162)，投影后上下各内缩一个像素，填充起点、圆形滑块和圆角末端的一像素边界不计分。默认预期为线性 RGB `66D9C4`；[两种用例](../scripts/dev/preview_region.py)共用编码转换、逐通道容差 2、裁剪和差异图输出。只在像素不符时保存这一小段，不导出整窗、提示文字或其它区域。
4. 重试只接受本场景的失败首跑，不能交叉使用 `--retry-bar` 和 `--retry-slider`。旧记录不能选择要截取的窗口、区域、命令或资源。见[回执与失败即停](../tests/ci/preview_slider_replay_fixture_test.py)、[不同 DPI 和 sRGB](../tests/ci/preview_slider_fixture_test.py)及[原生结果检查](../tests/ci/preview_slider_replay_probe.py)。

### 无截图的热更新回退

需要确认错误配置有没有把一半改动留在另一个窗口时，用[回退用例](../scripts/dev/preview_rollback_case.py)。只核对状态和派发，不请求图像或导出配置正文。运行时不要加 `--allow-capture`。

```powershell
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --check-rollback
# 负对照：只把拒绝后的预期步长改为 50，不改动作或配置。应在第 11 步失败。
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --check-rollback 50
$runId = Read-Host '回退用例失败首跑的目录名'
python -B scripts/dev/preview_session.py --system win32 --backend dx12 --jobs 1 --retry-rollback $runId
# 三个独立进程依次验证正常、负对照和重试，并复核首跑文件摘要。
python -B tests/ci/preview_rollback_probe.py --system win32 --backend dx12 --jobs 1
```

| 请求 | 要验证的结果 |
|---|---|
| 1–5 | 重新绑定两窗，按键后 A=75%、B=25%，两窗滑块聚焦。 |
| 6–8 | 两窗采用宽 128、间距 20、步长 5。重复同一配置不增加资源版本，帧号可不变但不能倒退。随后提交先改回宽 200 和粗调、再给出无效颜色的配置；必须收到 `rejected`、原版本和本行错误列。 |
| 9–14 | 先查两窗的值、焦点、几何和版本，再用 A 左右、B 右左各走一个来回。在键盘操作重新聚焦之前就要发现丢焦。A 应从 75 到 70 再回 75，B 从 25 到 30 再回 25。 |
| 15–22 | 恢复默认配置，要求两窗均呈现新版本、还原宽 200、保持焦点并通过步长 50 的往返检查；最后核对窗口身份和帧序。 |

该场景只有第 8 步预期拒绝，其他错误或断言不符立即停止。原生报告为 `T2 / state-only`。重试只接受[与场景相符的失败首跑](../scripts/dev/preview_rollback_history.py)，按新进程重新派发，不能换成像素用例或继承旧参数。

- **重试前核对首个失败点。** [回执检查](../scripts/dev/preview_rollback_evidence.py)先验两窗各自的帧号、版本、焦点、数值和布局，以及跨窗递增的派发序号。第 8 步收到 `rejected`、版本 6 和位置 1:116，不能再把这一行当作意外接受或诊断缺失。多项不符时按实际断言次序归因，例如先发现步长错误，不因该帧滑块位置也错而改变失败原因。未收到回复的请求、断言失败后退出异常、全部检查通过后退出超时分别处理。见[中断和矛盾记录](../tests/ci/preview_rollback_history_fixture_test.py)。
- **手动重试和三次对照不同。** 手动重试允许换成修复版，并记录 `same_build`。[三进程入口](../tests/ci/preview_rollback_probe.py)另用[独立检查](../tests/ci/preview_rollback_audit.py)核对固定配置摘要、构建工具版本、目标、程序摘要、设备组、重试来源及首跑文件未变。只有预期步长从 5 改为 50，不允许换构建后当作同组对照。
- [固定回执](../tests/ci/preview_rollback_fixture_test.py)检查脚本与报告。[无窗宿主测试](../tests/devtools/preview_rollback_test.cpp)则把第 2–21 步交给 C++ 的 `PreviewHost`、配置解析器和两个 Progress 视图；分别用相同缩放和模拟的 100% / 200% 运行。TestApp 在首末设备查询均须回答 `device`，读回请求须回答 `denied`。这两类测试都不算原生三进程或实体双屏验收。下方历史实测只包含前两种像素用例。

### 双窗回放实测

2026-12-21，Release。每组正常用例的 3 张票据均无差异。表中为**故意错误预期**下第 9 个请求（A 窗、重载后 75%）的差异。各组首跑与独立重试均得到相同结果，12 次会话全部正常退出。实际读回均为 linear，sRGB 在[构造票据测试](../tests/ci/preview_bar_fixture_test.py)覆盖。[重试后通过](../tests/ci/preview_replay_fixture_test.py)通过固定回执验证，不宣称在原生负对照中自动恢复。

| 系统 / 后端 | 设备、缩放 | 差异 / 比较像素 | 首跑 → 重试的 UTC 时间（目录前缀去掉日期） |
|---|---|---:|---|
| Win32 DX12 | Intel Graphics、1.5 | 3080 / 4060 | 051840.301876Z → 051848.331072Z |
| Win32 Vulkan | Intel Graphics、1.5 | 3080 / 4060 | 051906.063204Z → 051916.021245Z |
| Xvfb X11 Vulkan | WSL2 llvmpipe、1 | 1314 / 1728 | 051841.389717Z → 051842.674044Z |
| WSLg Wayland Vulkan | WSL2 llvmpipe、1 | 1314 / 1728 | 051850.469949Z → 051855.929415Z |

以 `build/devtools/r5/m4-replay-{dx12,vulkan}-04.log` 与 `build/devtools/r5/m4-linux-04/replay-{x11,wayland}-04.log` 为准。此前 03 轮报告把后续截图序号写回了重载行，不作为帧序证据。修复后独立检查两次回复，且回放拒绝截图帧号不晚于重载的旧证据。WSL2 在其独立工作副本运行，归档不作为 Windows 的重试输入。

### 两个登记场景复测

2026-12-21，同一轮重跑进度条和换型恢复。每场景、每环境各一次正常预期、一次故意错误、一次独立重试，共 24 次会话。8 次正常预期均零差异，不写图片；8 次负对照和 8 次重试均只在预定区域失败，三张图的尺寸与裁剪一致。重试引用首跑报告的 SHA-256，对照结果与首跑相同。24 次都正常退出，不能把进程退出码当作断言通过。

| 环境 | 进度条 A 差异 / 比较 | 滑块 B 差异 / 比较 | 滑块读回区域 x,y,w,h | 滑块失败 → 重试 UTC |
|---|---:|---:|---|---|
| Win32 DX12，Intel，1.5 | 3080 / 4060 | 144 / 878 | 174,238,228,4 | 061200.456775Z → 061208.272680Z |
| Win32 Vulkan，Intel，1.5 | 3080 / 4060 | 144 / 878 | 174,238,228,4 | 061245.353818Z → 061253.209616Z |
| Xvfb X11 Vulkan，llvmpipe，1 | 1314 / 1728 | 46 / 288 | 116,159,152,2 | 060935.877854Z → 060937.132340Z |
| WSLg Wayland Vulkan，llvmpipe，1 | 1314 / 1728 | 46 / 288 | 116,159,152,2 | 060951.846205Z → 060958.451073Z |

换型期间第 7 步只查 B 窗树；第 9 步 B 窗已无编辑器，才比较滑块。数据来自 `build/devtools/r5/m4-async-{bar,slider}-{dx12,vulkan}-03.log` 和 `build/devtools/r5/m4-linux-05/async-{bar,slider}-{x11,wayland}-03.log`。仅验证 T2，非整窗金图、屏幕实拍或物理设备输入。

## CG1 帧和生命周期

[请求解码](../src/devtools/session/preview_protocol.cpp)在可选开发工具包中；[预览主机](../examples/inspector/preview_host.cpp)负责状态与授权。[父端](../scripts/dev/preview_pipes.py)只传两条匿名管道的子端，Windows 限定继承句柄列表，POSIX 指定文件描述符；不用标准输入输出，不监听端口。下列 LF 均为单字节换行。

```text
CG1 id timeout_ms window generation verb [arguments] LF
CG1 id window generation status [key=value ...] payload_bytes LF
<exactly payload_bytes bytes>
```

- 一个会话同一时刻只能有一个在途请求。请求是最多 512 字节的可打印 ASCII（不含 LF）；响应头最多 2048 字节（含 LF）。只有已授权的成功截图携带二进制数据。响应检查编号、目标、字段集合、长度与图像尺寸。
- 正整数请求号严格递增，拒绝重放；`windows` 指向 `0 0`，其余必须使用本会话绑定的非零窗口号和代际。窗口不存在返回 `missing`，代际过期返回 `stale`，不得回退到主窗。正尺寸变更清空样本后，每条命令对每窗最多补请求一次绘制；零尺寸不绘制，已在等待的票据优先处理自身终态。
- 自动握手的请求期限为 10 秒；批次其余请求用 `--timeout-ms`（1–10000，默认 3000）。子进程按单调时钟判定，父进程另留 3 秒传输余量。**动作或重载超时表示未及时确认，不表示回滚。** 仍在线的客户端先查树和版本，不盲目重发；CLI 新批次则是全新进程。
- Wayland 首次 `windows` 在双窗都已提交后，还要[确认显示服务处理了启动请求](../examples/inspector/preview_ready.cpp)。先在 B 的表面请求一次帧回调，不换缓冲区；窗口被遮挡时可能没有回调，最多等 250 ms 就取消该回调。此后在同一连接上发异步 `wl_display_sync`，收到应答才就绪。两步都在原握手期限内，由事件循环派发，不阻塞检查管道或另开线程。之后的 `windows` 不重复等待。这既不是屏幕可见证明，也不保证 GPU 已空闲。
- [启动](../examples/inspector/preview.cpp)先等一条完整的传输帧（上限 10 秒），通过长度、字符和换行检查才创建应用和窗口。半行可以分次写入；超时、半行断开、超长行或非法控制字符不创建交换链，退出 4。传输合法不代表命令合法，版本、目标和动作仍由原协议检查；首条请求只交给主机一次。
- 创建窗口后 UI 线程按定时器检查请求，专用线程发送回执；写端积压超过 3 秒中止。空闲时收到 EOF 才算正常断开，半行、非法控制字符、在途断开或异常写入不能报成功。子进程先释放两端再退出事件循环。父端区分控制管道 EOF（最多 1 秒）和原生退出（总计最多 5 秒）；无法按期结束则回收自己启动的子进程，不能把超时或强制结束记为通过。

## 验证范围

[跨进程探针](../tests/ci/preview_session_probe.py)复查默认权限和显式授权两种会话。两种都验证窗口隔离、错误版本与重放、过期代际、等待超时、动作、布局变化、重复提交、整批拒绝与复位。授权会话另核对 A 在 60% 处蓝 → 绿 → 红，B 仍蓝，复位后 A 恢复绿。无桌面的回归包括[协议边界](../tests/devtools/preview_protocol_test.cpp)、[缩放与恢复](../tests/devtools/preview_resize_test.cpp)、[字段限制](../tests/devtools/preview_snapshot_test.cpp)和[父端异常](../tests/ci/preview_pipes_fixture_test.py)。

[可变布局探针](../tests/ci/preview_controls_probe.py)核对两窗的重排、换型、清空、恢复和错误回滚。含输入框的两种键排列都拒绝截图。授权场景移除输入框后，另测 B 窗 25% 的 128 宽滑块：[读取旧边缘背景、填充、滑块中心和未填充轨道](../tests/ci/preview_slider_probe.py)，按票据的 linear / sRGB 编码和实际尺寸核对 RGBA，每通道容差 2。结果另存为 `slider_sample`，默认权限为 null，不持久化原图。

这是 **TestContext 合成输入 + 原生窗口渲染器读回（T2）**。不能证明系统输入、IME、桌面合成、真实异 DPI 双屏拖放、拔屏或物理输入到屏幕输出。H3 仅支持已登记的 Progress 容器和叶节点，不提供任意进程附加、求值、JIT、原始 GPU 指令或 I5 授权检查。

## 本地实测

2026-12-21，Release，Windows mcpp 2026.12.13.2、Linux mcpp 2026.11.21.1。下列每组都运行了 `--probe --allow-capture`。默认 / 授权会话最后一个递增请求号分别为 34 / 38（不含故意重放和错误版本的重复编号）。四组均确认 A=75%、B=25%，布局宽度 200 → 128 → 200、方向键步长 50 → 5 → 50，缩窄前的边缘坐标不再命中。默认会话无像素，授权会话五个色点均与预期一致，八个进程均正常退出。

| 窗口与后端 | 适配器 / 读回 | 默认 / 授权管道 EOF，ms | 报告目录 |
|---|---|---:|---|
| Win32 DX12 | Intel(R) Graphics · 600×360 | 16 / 16 | `20261221T033006.217365Z-session-win32-dx12` |
| Win32 Vulkan | Intel(R) Graphics · 600×360 | 15 / 15 | `20261221T033016.765002Z-session-win32-vulkan` |
| Xvfb X11 Vulkan | WSL2 Arch · llvmpipe · 400×240 | 9.832 / 9.981 | `20261221T032840.232127Z-session-x11-vulkan` |
| WSLg Wayland Vulkan | WSL2 Arch · llvmpipe · 400×240 | 9.972 / 8.895 | `20261221T032845.528493Z-session-wayland-vulkan` |

EOF 是父端从开始关闭到确认管道结束的一次主机观测，**不是进程退出或帧延迟基准**。Windows 报告根为 `build/devtools/runs/`，Linux 副本归档在 `build/devtools/r5/m4-linux-01/`，每个目录内见 `report.json`。另用上文批次核对 `6-a.png`：DX12 `20261221T033027.919897Z-session-win32-dx12`、X11 `20261221T032855.615718Z-session-x11-vulkan`、Wayland `20261221T032859.828289Z-session-wayland-vulkan`。三张都核对红色填充、蓝底、缩短的滑块、原滑块边缘和已隐藏的提示区。

**异常断连单列。** 对照报告 SHA-256 运行同一产物副本。四组都拒绝标准流作为管道（退出 2），截断、等待中断开、同批两条命令、停止读取大图都没有误报成功。停止读图时四组约 3.07–3.13 秒退出 4。Win32 双后端和 X11 的非法控制字符、超长行也退出 4。WSLg 这两项先收到管道 EOF，但原生清理超过 5 秒，监督端已强制回收，**不能算正常自退**。早先在独立诊断副本将慢点定位在子窗的 `vkDestroySwapchainKHR`，单次见 5.32 秒；没有跳过 Vulkan 资源销毁或放宽生产超时。异常记录为 `build/devtools/r5/m4-abort-02-win32-*.json` 和 Linux 归档根的 `m4-abort-02-*-vulkan.json`。控制管道已提前释放；WSLg 短会话销毁延迟仍待跟进。

## 可变容器与短会话复测

2026-12-21，Release。每组重新启动默认及授权两个会话，最后递增请求号 **73 / 77**。除上一轮的固定布局检查外，依次验证行、反序列、两键换型、单滑块、空容器和恢复。两窗始终各自保留已提交的值；旧动作与过期目标被拒绝。授权会话的 B 窗单滑块在 r63 读回，四组均为 linear，背景、填充、滑块和轨道的 RGB 依次为 `20,26,40`、`102,217,196`、`237,242,255`、`62,77,99`，Alpha 均为 255。默认会话没有任何读回；两个含输入框的布局在两种会话中都被拒绝。

以下时间单位为 ms，均为同一主机的单次观测。握手从父端发起首条 `windows` 算起，不含构建；退出从父端关闭请求写端算起，**已包含 EOF**。Windows 仍为 Intel(R) Graphics 600×360，Linux 为 WSL2 Arch llvmpipe 400×240。报告在 Windows `build/devtools/runs/`、Linux `build/devtools/r5/m4-linux-02/` 各目录的 `report.json`，同一平台普通与异常批次使用相同 SHA-256 的可执行文件。

| 窗口与后端 | 握手：默认 / 授权 | EOF：默认 / 授权 | 退出：默认 / 授权 | 常规报告目录 |
|---|---:|---:|---:|---|
| Win32 DX12 | 235 / 187 | 16 / 16 | 63 / 63 | `20261221T043006.627406Z-session-win32-dx12` |
| Win32 Vulkan | 453 / 391 | 15 / 15 | 109 / 93 | `20261221T043020.195085Z-session-win32-vulkan` |
| Xvfb X11 Vulkan | 61.744 / 67.028 | 9.852 / 9.847 | 17.560 / 25.503 | `20261221T043314.968998Z-session-x11-vulkan` |
| WSLg Wayland Vulkan | 5392.922 / 6412.054 | 9.982 / 10.059 | 17.428 / 17.508 | `20261221T043318.248680Z-session-wayland-vulkan` |

[断连探针](../tests/ci/preview_disconnect_probe.py)每个用例使用独立子进程、不申请截图。在启动时和成功握手后分别发送非法控制字符、513 字节行、半行后关闭。要求无额外回复、1 秒内 EOF、从发出错误输入开始共 5 秒内自行退出 4；即使 wait 返回预期状态也复查墙钟。下表两列均按这三种错误的顺序列出退出耗时，24 项均通过。

| 窗口与后端 | 启动时 | 已握手 | 异常报告目录 |
|---|---:|---:|---|
| Win32 DX12 | 16 / 16 / 47 | 62 / 47 / 62 | `20261221T043034.331301Z-session-win32-dx12` |
| Win32 Vulkan | 31 / 16 / 15 | 94 / 94 / 78 | `20261221T043043.689481Z-session-win32-vulkan` |
| Xvfb X11 Vulkan | 12.863 / 2.936 / 7.943 | 22.244 / 11.174 / 22.473 | `20261221T043302.796458Z-session-x11-vulkan` |
| WSLg Wayland Vulkan | 3.093 / 2.677 / 8.013 | 16.255 / 25.366 / 35.870 | `20261221T043304.164879Z-session-wayland-vulkan` |

**Wayland 的等待并未消失。** 启动前拒绝坏帧不能解决握手后立即断连。诊断中仅等一次 display sync 或仅等一次 frame 回调，均复现过父端超时。组合处理后，WSLg 又跑了一组 6 项（`20261221T043333.166187Z-session-wayland-vulkan`），全部自行退出，最长 27.632 ms。但同一程序较早一组（`20261221T042653.317336Z-session-wayland-vulkan`）握手只有 123–164 ms，异常请求后退出却用了 2.18–4.24 秒。不能用退出变快推断总时延改善或保证合成器在所有负载下及时应答。仍需原生 Linux 环境与长时间压力验证，也未覆盖在握手进行中断开连接的所有时序。
