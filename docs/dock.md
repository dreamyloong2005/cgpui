# Dock 工作区 · C1 预览

[组件计划](superpowers/plans/2026-12-18-makepad-components.md#c1--完整-dock-停靠系统dock)中的同窗交互和多窗首批实现。独立包 [cgpui.dock](../packages/dock/mcpp.toml) 只依赖 UI，没有引入第三方库、资产或后台服务。它不在 prelude、普通应用或 Component Lab 默认依赖中。Windows 和 WSL2 已验证[本地安装的可选 widgets 组件](sdk-packaging.md#optional-workspace-widgets)，不是正式发行验收。

## 运行

```powershell
./scripts/dev/build.ps1 --release -p examples/dock
mcpp run --release -p examples/dock lab_dock
# 可选：启动时读取此文件；只有按 Ctrl+S 才写入
mcpp run --release -p examples/dock lab_dock -- --layout "$PWD/workspace.dock"
```

初始三栏六页，当前面板为 main.cpp。点击面板后可追加文字、退格、Ctrl+Z 撤销和 Ctrl+Y 重做。面板内容只演示编辑状态，并非完整编辑器。关闭有编辑的标签要求确认；拒绝或对话框不可用时保留面板。关闭浮窗会把剩余面板合并回主窗；退出应用不保存文档。

| 操作 | 指针 | 键盘 |
|---|---|---|
| 选择标签、切组 | 单击标签或内容 | 标签栏聚焦时 ←/→、Home/End；Ctrl+Tab / Ctrl+Shift+Tab 切组 |
| 排序、合并 | 拖到标签间的插入线，或目标内容中央 | Ctrl+Shift+PageUp/PageDown 排序；Ctrl+PageUp/PageDown 合并到相邻组 |
| 拆分 | 拖到内容四边；整个 Dock 最外 8 个逻辑像素另作外缘目标 | Ctrl+方向键；加 Shift 沿外缘拆分 |
| 改比例 | 拖分隔线，双击均分 | 分隔线聚焦后方向键，Shift 加大步长 |
| 放大组、还原 | 双击标签 | Ctrl+Enter |
| 浮动、回停 | 拖出 Dock 或拖入其他窗口的目标区域 | Ctrl+F 浮动当前页，Ctrl+Shift+F 浮动整组，Ctrl+M 回主窗，Ctrl+Shift+M 移到下一窗口 |
| 找回离屏浮窗 | — | 在主窗按 Ctrl+Shift+Home 收回全部浮动面板，不重建文档 |
| 取消、关闭 | 失焦或丢捕获取消拖动，关闭按钮或中键关页 | Esc 取消拖动，Ctrl+W 关页 |
| 保存与恢复 | — | Ctrl+Shift+1/2 存内存布局、Ctrl+1/2 恢复、Ctrl+0 重置。指定文件后 Ctrl+S 保存、Ctrl+O 重读 |

## 组件边界

- [DockLayout](../include/cgpui/dock/layout.hpp) 是可复制的分割树快照。每个窗口有独立的根、焦点组和放大状态。面板 ID 非零且唯一。主窗允许最后一页移走，保留一个可回停的空组。由应用持有 [TextModel](../examples/dock/workspace.hpp)，避免在分栏和换窗时搬移或重建撤销栈。
- [DockSession](../include/cgpui/dock/session.hpp) 在 UI 线程串行发布布局。移动和恢复先改候选副本，校验树和所有权；用 `open` 预创建缺失窗口，失败则用 `retire` 撤销已创建窗口，成功再交换快照并回收空窗。打开失败须自行释放该次未完成的资源，回收回调不得抛异常。会话和回调引用的应用状态须比窗口活得久。
- [DockHost](../include/cgpui/dock/host.hpp) 每窗一个。用 `layout → append_elements` 接入同一 WidgetTreeBuilder，调用方安装一次树，转发事件并用 `paint` 的回调绘制当前可见页。默认每组最小 140×96 逻辑像素，窗口放不下时按比例退让。复用 TabStrip 的字宽测量、滚动、键盘与语义节点，以及 Splitter 的比例和输入；仅标签变化时重建标签列表。指针按下不改变选中项，移动只更新预览，松开才提交。拖动期间会话版本发生改变时放弃旧目标。
- 当面板继续挂载但树顺序改变时，用 [`WidgetTreeBuilder::preserve_focus`](workbench-widgets.md) 恢复原字段。若当前焦点窗格因最小尺寸限制不再提供内容节点，在 `append_elements` 后、安装树前调用 [`fallback_to_tabs`](../src/dock/paint.cpp)，让焦点回到本组标签条，不覆盖已聚焦的分隔条或其他标签条。内容重新出现时，先检查 `divider_focused()`，不要让新控件抢走分隔条的下一次方向键。
- [场景工厂](../examples/dock/scene.cpp) `lab::dock::make_workspace` 供演示程序和测试共用。安装元素树后，`Content::sync` 从当前窗口重新取得焦点，再同步编辑器和输入法位置，不沿用本帧开始时的旧编号。[示例窗口管理](../examples/dock/workspace.cpp) 使用运行时的 after-event 回调处理浮窗关闭；集成已有应用时应由同一个生命周期入口分派，不能覆盖应用自己的回调。
- [布局格式](../src/dock/persistence.cpp) `CGPUI-DOCK 1` 保存 ID、比例、活动页、焦点组、放大状态和逻辑坐标。最多 512 KiB、64 窗、2,048 节点、4,096 面板、深度 64。环、孤立节点、共享子树、重复或未知面板、错版与无效比例均拒绝，不部分载入。保存使用同目录排他临时文件再改名，不覆盖无法解码的文件。**文件不含文档或撤销历史**；跨进程保存内容需应用另行实现。

## 跨窗和显示器变更

[坐标模型](../include/cgpui/dock/display.hpp)区分外框左上角、客户区原点与逻辑内容尺寸。[命中策略](../examples/dock/placement.cpp)先从源客户区换到桌面，再按目标客户区的比例换回逻辑坐标；不直接相减两个窗口的位置。[平台接口](../examples/dock/desktop.hpp)按实际原生表面识别能力，不根据环境变量猜测。

- [Win32](../examples/dock/desktop_win32.cpp)：桌面统一用系统 DPI 换算，各 HWND 分别用窗口 DPI；恢复先移动，再取新 DPI 和装饰尺寸，调整客户区。
- [X11](../examples/dock/desktop_linux.cpp)：浮窗是独立顶层窗口，XCB 沿窗口树计算客户区和命中。[RandR 1.5](../examples/dock/x11_displays.cpp) 与当前桌面工作区求交；不支持时退到整桌面工作区。仅 Linux 示例依赖 `xcb-randr`，见[安装说明](platform-dependencies.md)。X11 后端目前共用一个缩放值，窗口管理器还可能调整放置结果。
- Wayland：不读取或指定全局位置。状态栏提示限制，使用 Ctrl+F、Ctrl+Shift+M、Ctrl+M 或 Ctrl+Shift+Home。支持创建和复用窗口，不承诺恢复窗口几何或原生跨窗拖放。
- [Cocoa](../examples/dock/desktop_macos.mm)：按 Metal 图层匹配窗口，将 AppKit 坐标翻为左上原点，使用可见工作区；以点计量，不重复乘 Retina 倍率。待 macOS 编译及实测。

### 运行中恢复

[主窗就绪后](../examples/dock/recovery.cpp)才创建文件中的浮窗。可定位平台每 750 ms 用主窗定时器检查工作区和缩放；有预览的放手事件和重载也会复查。顺序变化不算拓扑变化。空枚举不是断屏：保留上次有效结果供比较，但不据此定位，新建浮窗只给出尺寸。拓扑变化使旧拖动失效，在源窗下次渲染或事件中释放捕获。普通窗口按标题栏原点或最近工作区拟合，扣除边框和标题栏。重连不重复开窗，可用已存布局移回原屏。

[延迟定位](../examples/dock/deferred_placement.cpp)不强制还原最小化、最大化或全屏窗口。回到普通状态后，即使屏幕没有再次变化，也会在取得有效工作区且没有新拖动或捕获时处理一次：

- 屏幕变化只拟合此刻的实际窗口；显式加载布局则保留文件或快捷槽的目标。等待期间再保存，不会用最大化尺寸或暂存位置冲掉该目标。Ctrl+0 和 Studio 切组成功后放弃旧目标，仍检查窗口是否在屏内。
- 已关闭窗口的请求不能转给后来复用同一编号的浮窗。系统拒绝移动时提示 Ctrl+Shift+Home 收回，不会每 750 ms 抢回用户移动过的窗口。
- 实际定位、观测和命中诊断使用[同一显示器列表检查](../examples/dock/outputs.cpp)。任一工作区尺寸为零、坐标或缩放无效，整次采样按未知处理，不把剩余部分当成新拓扑。
- Win32 和 Cocoa 读取窗口生命周期。[X11 适配器](../examples/dock/x11_window_state.cpp)检查实际映射状态和窗口管理器的 `_NET_WM_STATE`，包括单轴最大化。查询失败暂缓定位；无窗口管理器时不要求有该属性。X11 的 minimized 对应窗口管理器报告的 HIDDEN，不证明用户进行了最小化操作。仅因父窗口临时取消映射而不可见时记为未知。Wayland 仍由合成器定位。

[工作区回归](../tests/dock/deferred_placement_test.cpp)使用 TestApp 和可控桌面；[X11 状态判定](../tests/dock/x11_window_state_test.cpp)不连接 X 服务器。实机复测时，另在浮窗最小化、最大化和全屏时分别拔屏或重读文件，恢复普通状态后检查一次定位、旧窗口身份和再次手动移动。上述自动化不代替原生状态切换和实体拔屏。

### 浮窗四态恢复探针

[lab_dock_placement](../tests/dock/placement_main.cpp) 每次启动只测试一种状态。它会创建两个可见窗口，并改变自己浮窗的状态和位置；不操作其他程序或修改显示设置。先关闭其他可见探针，在空闲本地桌面依次运行。不是普通单元测试，也不生成物理输入。

```powershell
$old = $env:CGPUI_RENDERER
try {
  foreach ($backend in 'dx12','vulkan') {
    $env:CGPUI_RENDERER = $backend
    foreach ($state in 'normal','minimized','maximized','fullscreen') {
      mcpp run --release -p tests/dock lab_dock_placement -- $backend win32 $state
      if ($LASTEXITCODE) { throw "Dock placement: $backend $state" }
    }
  }
} finally { $env:CGPUI_RENDERER = $old }
```

Linux 示例：`CGPUI_LINUX_BACKEND=x11 CGPUI_RENDERER=vulkan mcpp run --release -p tests/dock lab_dock_placement -- vulkan x11 maximized`。macOS 用 `metal cocoa maximized`，同样分别运行四种状态。无窗口管理器的 Xvfb 和 Wayland 不适用。请保存每次完整输出，确认进程正常退出、后端与适配器正确，且存在对应的 `dock.placement ok` 末行。超时、窗口被提前关闭、缺少确认和软件 GPU 都不能记为硬件通过。

也可用[四态检查器](../scripts/dev/check_dock_placement.py)依次启动同一份已构建的探针。**这会打开并切换可见窗口**，请在空闲桌面运行。每次启动单独限时 45 秒，检查[日志顺序和还原确认](../scripts/dev/dock_placement_events.py)、退出码、适配器名称和程序摘要。一项失败就停止，不拼接旧日志。保存完整输出和退出码，退出 0 且有 `dock.placement.batch ok` 末行才算本组通过。

```powershell
# Windows：$probe 为本次 Release 的 lab_dock_placement.exe 绝对路径。
python -B scripts/dev/verify_benchmark_lease.py $probe
if ($LASTEXITCODE) { throw "Dock 占用检查失败：双后端四态都应在创建窗口前退出 3" }
foreach ($backend in 'dx12','vulkan') {
  python -B scripts/dev/check_dock_placement.py $probe --backend $backend
  if ($LASTEXITCODE) { throw "Dock 四态核验失败：$backend" }
}
```

Linux X11 桌面和原生 macOS 分别运行 `python3 -B scripts/dev/check_dock_placement.py "$probe" --backend vulkan` 或 `--backend metal`。Linux 检查器只选择 X11，不把 XWayland 或 WSLg 当作独立 Linux 验收。检查器不会操作任何实体设备，也不核验跨屏、实物拔屏或输入到出光；输出固定为 `physical=unverified`。

第 816 版检查器在每个子进程启动前和正常返回后比对程序 SHA-256。探针日志按 UTF-8 严格读取，每条记录（含最后一条）必须以 LF 或 CRLF 结束；不接受截断的末行。失败和超时时，已收到的子进程输出写到标准错误，只作诊断。

- [恢复步骤](../tests/dock/placement_probe.cpp)先分离 main.cpp，保存与原位置、尺寸不同的目标，序列化再解码。普通状态应立即处理；其余三种先要[连续观察](../tests/dock/placement_sequence.cpp)系统和 Dock 状态一致，再重载。浮窗非普通状态下，至少 900 ms 保留 `restore`，不得提前到达目标。随后只请求一次还原，不主动调用拓扑轮询或强制重绘。
- 还原后必须同时看到相同的运行时窗口与原生窗口、普通状态、待办清除、目标外框原点及客户区尺寸（容差 1 逻辑单位）、对应的新呈现帧、两窗 5+1 个标签。连续匹配至少 250 ms 后还要核对重新保存的位置及文档撤销。仅请求成功、待办消失、旧帧或截图不算通过。
- [X11](../tests/dock/placement_x11.cpp) 检查窗口管理器双向标识与根窗口事件重定向，最小化须同时确认 HIDDEN、非可见和 ICCCM IconicState，最大化须在一次查询中确认两轴。普通工作区仍按单轴就保护。客户区尺寸从 X 服务器读取，不拿渲染视口代替。[Win32](../tests/dock/placement_win32.cpp) 全屏检查样式和整屏边界；[Cocoa](../tests/dock/placement_macos.mm) 核对应用窗口和 Metal 图层。自动探针在 [AppKit 事件循环](../tests/support/native_probe_loop_macos.mm)返回后才判定结果，提前终止视为失败。

- 第 797 版起，Win32 最小化、最大化另须在请求还原前打印 `dock.placement normal_position=unchanged`。对同一 HWND 在重载前、重载后立即及保持期每次采样检查 `GetWindowPlacement` 的状态和还原矩形。这里比较系统保存的原始值，不把工作区坐标当屏幕坐标；最小化时即使没有可读的客户区也不能提前改写还原位置。其他平台与全屏不出具这一项。

第 796 版 Windows x64 Release 单屏实跑：Intel(R) Graphics，DX12 / Vulkan 各四态，8 个独立进程均按上述步骤通过（不含第 797 版新增的还原矩形核验）。这是原生窗口命令测试，仍为 `physical=unverified`。真实拖动、拔屏、跨屏缩放和还原后再次手动移动另按下方矩阵验收。

第 799 版独立复测：Win32 单屏 2560×1600、144 DPI，Intel(R) Graphics。浮窗最小化且已确认延迟恢复后，分别向探针自身的主窗或浮窗请求关闭。DX12 和 Vulkan 共 4 个独立进程均以错误码 4 退出，未打印成功标记。提前退出不能当作恢复成功，也不能代替四态完整复测。

2026-12-27，第 799 版 Release 补验（本机 `states799d`）：同一次运行、同一个可执行文件，Windows 本地解锁桌面，单屏 2560×1600、144 DPI、240 Hz，Intel(R) Graphics。DX12、Vulkan 的普通、最小化、最大化、全屏共 8/8 进程退出 0。四个最小化或最大化用例均先确认 `normal_position=unchanged` 再请求还原；八项全部核对复用、边界、视口、5+1 标签及撤销。独立校验脚本出具的 `receipt.json` SHA-256 为 `d21ceca0c281c18ab132371e09f21acd7f3d3df5bb0bc1fc800a3bf0860cf061`。这是原生窗口命令，不是人工拖放或实体断屏。

## 复测

```powershell
./scripts/dev/test.ps1 --profile release -p tests/dock
./scripts/dev/test.ps1 --profile release -p tests/header_cleanliness dock_
./scripts/dev/test.ps1 --profile release -p tests/ui workbench_
./scripts/dev/test.ps1 --profile release -p tests/architecture
# 需要可用的 Windows 图形桌面。去掉 --stress 只执行一次往返。
$env:CGPUI_RENDERER = 'dx12'
mcpp run --release -p tests/dock lab_dock_probe -- dx12 --system win32 --stress
mcpp run --release -p tests/dock lab_dock_probe -- dx12 --system win32 --restore "$PWD/tests/dock/offscreen.layout"
$env:CGPUI_RENDERER = 'vulkan'
mcpp run --release -p tests/dock lab_dock_probe -- vulkan --system win32 --stress
mcpp run --release -p tests/dock lab_dock_probe -- vulkan --system win32 --restore "$PWD/tests/dock/offscreen.layout"
```

```bash
# Linux：在各自可用的会话中分别执行，--system 与实际后端不符即失败。
bash scripts/dev/test.sh -p tests/dock
CGPUI_RENDERER=vulkan CGPUI_LINUX_BACKEND=x11 mcpp run -p tests/dock lab_dock_probe -- vulkan --system x11 --stress
CGPUI_RENDERER=vulkan CGPUI_LINUX_BACKEND=wayland mcpp run -p tests/dock lab_dock_probe -- vulkan --system wayland --stress
# macOS
mcpp run -p tests/dock lab_dock_probe -- metal --system cocoa --stress
# 各平台另跑一次：将 --stress 换成 --restore "$PWD/tests/dock/offscreen.layout"
```

[模型](../tests/dock/model_test.cpp)与[格式](../tests/dock/persistence_test.cpp)测试包含部分创建失败、关闭拒绝、非法树、断开显示器后的坐标拟合和 100 次模型往返。[同窗输入](../tests/dock/host_test.cpp)覆盖按压、取消、重排、内外分栏、最小宽度、150% 缩放和源失效。[工作区](../tests/dock/workspace_test.cpp)检查 6 个标签与 3 个标签栏、模拟拒绝关闭、200% 浮窗、撤销、布局文件重读、新 TestApp 与新会话恢复，损坏文件拒绝覆盖。

[拓扑测试](../tests/dock/recovery_test.cpp)模拟负坐标、双向不同缩放、静置或拖动时移屏、仅缩放变化、重连、重复通知、分隔线捕获、重载幂等、定位失败和命令回退。属于 T1。

[原生探针](../tests/dock/native.cpp)检查根窗六页与浮窗单页的语义和渲染读回，比较色条和邻近背景；首轮以程序事件跨栏、拖出、跨窗拖回（Wayland 改用 Ctrl+M），此后交替验证原生窗口关闭和会话回停。每轮等待窗口记录、活动窗口、待回收窗口、订阅和窗口观察者回到基线；最后校验布局编解码、文档与撤销。**100 次往返不是 100 次跨窗拖放**。

[恢复探针](../tests/dock/restore_probe.cpp)加载[离屏布局](../tests/dock/offscreen.layout)，断言主窗 5 页、浮窗 1 页均已渲染。可定位平台改变浮窗位置和大小后再恢复，核对原窗口 ID、实际位置及渲染视口；Wayland 只重读布局、核对复用和未指定位置。

## 2026-12-20 · Windows x64 Release 记录

- MSVC 19.44、Intel(R) Graphics，两个后端均返回 `software=0`、缩放 1.5。DX12 和 Vulkan 分别两轮、每轮 100 次原生浮窗往返，通过；结束时均为 1 个窗口记录、0 个连接订阅。默认启动和带离屏浮窗文件启动的首帧退出也均通过。输入为程序注入，根窗经 TestContext，浮窗经对应 View 的事件处理；证据等级 T2。
- 同次 `./scripts/dev/build.ps1 --release -p examples/dock -p examples/component_lab`：`lab_empty.exe` 1,796,608 B，`lab_dock.exe` 2,043,392 B，净增 **246,784 B（241 KiB）**。含示例逻辑、文档模型及文件处理；不是库本身体积、完整分发目录或与上次构建隔离的因果对照。
- Dock 4 个程序、4 个独立头、8 个 workbench 回归和 271 个架构测试通过。未跑全量 UI。

| 后端 | 第一轮 P50 / P95（ms） | 第二轮 P50 / P95（ms） | 两轮探针峰值工作集（B） |
|---|---:|---:|---:|
| DX12 | 15.165 / 237.011 | 2.876 / 6.354 | 121,171,968 / 120,832,000 |
| Vulkan | 2.075 / 2.726 | 2.097 / 2.681 | 203,489,280 / 198,975,488 |

每轮排除第一次带读回往返，统计其余 99 个新浮窗首帧的 `FrameStatistics::frame_time_ms`（渲染器总计时，非窗口创建到可见、GPU 时间或稳态帧率）。外部以 psutil 约每 25 ms 读取子进程 `peak_wset`；包含运行时、驱动、帧观测和读回，不是 Dock 私有堆。两轮均有其他编译负载；DX12 首轮长尾需空闲机器复核，不据此判断后端优劣。

## 2026-12-20 · 跨平台适配后复测

| 平台与环境 | 首轮回停 | 启动与运行中重载 | 100 次往返 |
|---|---|---|---|
| Windows x64 Release，Intel Graphics，150%，DX12 / Vulkan | 各自跨窗命中 | 二窗、5+1 页，复用及位置尺寸往返通过 | 各通过一次 |
| WSL2 Arch，Xvfb 1600×1000，Vulkan llvmpipe，100% | X11 跨窗命中 | 二窗、5+1 页，复用及位置尺寸往返通过 | 通过 |
| WSL2 Arch，WSLg，Vulkan llvmpipe，100% | Wayland 命令回停 | 二窗、5+1 页，复用通过，几何由合成器决定 | 通过 |
| macOS / Metal | 未运行 | 未运行 | 未运行 |

以上使用程序输入（T2），结束时均为 1 条窗口记录、0 个连接订阅。Linux 使用软件 GPU；Xvfb 无真实窗口管理器，WSLg 不是独立 Linux 桌面。另在 X11 上指定 `--system wayland`，按预期失败。Windows 和 Linux 的 6 个 Dock 测试以及 Linux 两项唤醒回归通过。实物双屏、拔插、原生系统输入和真实读屏另验。

## 系统事件与窗口复用

单独运行 [lab_dock_system](../tests/dock/system_main.cpp)，不在普通单元测试中自动启动。不同于上面的 T2，本用例不调用 TestContext、视图事件处理器或模型移动接口。先在文档模型插入一个字符，再由[事件驱动步骤](../tests/dock/system_drag.cpp)操作 `main.cpp`：

1. 等主窗六页呈现且系统与运行时都已聚焦。按下标签，确认捕获，移出窗口。出现拖出预览后发 Esc，确认**松开鼠标键前**已撤销捕获和预览；补发松开事件不能改变布局或修订号。
2. 重做并松开，等主窗五页和浮窗一页在相同设备呈现。激活浮窗，改变位置和尺寸，再恢复。检查两次位置、逻辑视口、原生句柄、窗口 ID、焦点组和系统焦点。
3. 从浮窗拖到露出的主窗内容中心，核对目标组和中心预览。激活主窗触发失焦取消。先核对捕获释放和布局不变，再松开。重新激活浮窗，重复拖动并提交，必须落到预览的组，不能误建第三窗。
4. 等活动窗口、窗口记录及待回收子窗数回到基线，复核主窗六页、活动标签、焦点组、订阅、观察者、唯一归属和撤销结果。缺事件或超时不通过。

**Win32**：[仅向本线程自有 HWND 投递消息](../tests/dock/system_win32.cpp)，用 `GetFocus`、`GetActiveWindow`、`GetCapture` 及运行时记录复核。不是全局鼠标输入。跨窗用例要求桌面解锁，主窗至少有一栏中心可见。`--close` 是另一个用例，步骤 3 改成在浮窗内拖动、失焦取消、重获焦点后向该浮窗投递 `WM_CLOSE`，检查面板回到原主窗焦点组。它只打印 `native-close=ok`，绝不在跨窗用例失败时自动改跑。

```powershell
$env:MCPP_JOBS = '1'
foreach ($backend in 'dx12','vulkan') {
  $env:CGPUI_RENDERER = $backend
  mcpp run --release -p tests/dock lab_dock_system -- $backend win32 --close
  if ($LASTEXITCODE) { throw "$backend close failed" }
  mcpp run --release -p tests/dock lab_dock_system -- $backend win32
  if ($LASTEXITCODE) { throw "$backend redock failed" }
}
```

**Linux X11**：运行 `python3 -B tests/ci/dock_xvfb_probe.py`，需 Xvfb、XTEST 扩展、xcb/xtest.h 和 libxcb-xtest.so.0。可用 `VK_DRIVER_FILES` 选择 Vulkan ICD。[启动器](../tests/ci/dock_xvfb_probe.py)只接受本次 Release 产物，使用私有鉴权文件和单独 Xvfb，不复用会话显示。[适配器](../tests/dock/system_x11.cpp)检查实际连接对端 PID、UID、Xvfb 和工作目录后才允许设置焦点与 XTEST 输入。未安装 XTEST 时普通应用不因此增加链接依赖。此用例不在真实 Linux 桌面注入事件，不代表窗口管理器或 Wayland 实测。

**macOS**：`mcpp run --release -p tests/dock lab_dock_system -- metal cocoa`，由[应用内 AppKit 事件队列](../tests/dock/system_macos.mm)投递。尚未在 Mac 编译或运行。

### 2026-12-21 系统探针记录

| 环境 | 结果与限制 |
|---|---|
| Windows 11 x64 10.0.26300、Intel Graphics 32.0.101.8826、150%、单屏 | DX12 / Vulkan 各两次 `--close` 通过；两者另跑离屏文件启动恢复均通过。WTS 锁定时两后端均在三栏 `hit=occluded` 后退出 4。解锁后不带 `--close`，两后端**各三次跨窗回停通过**，焦点、Esc 与失焦取消、同窗恢复及撤销均通过。 |
| WSL2 Arch、私有 Xvfb 1920×1080、100%、Vulkan llvmpipe LLVM 22.1.8 | 同一 SHA-256 的 XTEST 跨窗回停四次通过。缺 PID、连接对端不匹配、传入 Win32 专有选项均被拒绝。只算该 X 服务器上的系统集成，不是物理键鼠、真实双屏或独立 Linux 桌面。 |

建窗时系统可在渲染器就绪前通知聚焦，旧版曾出现平台焦点为真而运行时为假。现在[主窗](../src/ui/runtime_run.cpp)和[子窗](../src/ui/runtime_window_activation.cpp)按各自平台状态初始化，不伪造输入回调。[多窗测试](../tests/ui/window_runtime_multi_window_input_test.cpp)检查相反的首次焦点以及后续输入隔离。X11 旧版持有捕获时，跨窗移动却按同一连接的目标窗分发，浮窗不更新预览。将[指针抓取](../src/platform/linux/x11/x11_cursor_capture.cpp)的 `owner_events` 设为 false 后，移动与松键均按捕获窗坐标交付。

Windows 记录在 `build/devtools/r5/m4-os-{close,dock,restore}-{dx12,vulkan}-07.log`，另有 `close` 的 08 轮。X11 失败与复测在 `build/devtools/r5/m4-linux-05/os-dock-x11-{02,07,08,09,10}.log`，拒绝记录在同目录 `os-x11-reject-10.log`。通过的系统探针均回到 1 个窗口记录、0 个连接订阅。此处不采集桌面像素或判断物理出光。

解锁后 Win32 T3 日志：`build/devtools/r5/m4-content-dock-{dx12,vulkan}-{04,05,06}.log`，同目录 `m4-content-desktop-*.json` 记录本地 Default 桌面。输入只投递给测试自己的窗口，仍是 `physical=unverified`。另跑的 T2 `lab_dock_probe` 在 DX12 第 04 轮读回两窗成功，但在浮窗回停阶段退出 4；第 05、06 轮通过。Vulkan 三轮均通过。T2 首次失败原因未确认，现已在[探针](../tests/dock/native.cpp)区分候选栏被浮窗覆盖、没有本机目标、落点拒绝和各拖动步骤失败，不重试、不绕过命中。

### 回停时的原生命中与关闭检查

T2 只在浮窗外的候选栏中心核对命中。现在由[测试用桌面适配器](../tests/dock/drop_desktop.cpp)记录做决定的**同一次**命中，不再次查询、移动或激活窗口。`hit=root` 为预期主窗，`floating` 为源浮窗，`none` 为无目标，`other` 表示返回了两者之外的非零标识，不能据此认定是什么应用。无查询或多次查询单独标记。`work=inside` 只代表点落在枚举到的某个显示器工作区内，不证明主窗可见。日志不含原生句柄。

第 483、491 轮，Win32 两后端在进程启动前和退出后都采到本地会话锁定。两栏中心在浮窗内，第三栏为 `hit=other work=inside outputs=1`，退出 4，未完成回停。第 493 轮两后端独立 `--restore` 都过了双窗、标签数、窗口复用和位置往返，不替代回停。

第 731 轮，2026-12-23 04:32 和 04:34，先用已有的 Release `lab_dock_probe`，再用当前工作区重新构建的版本在解锁桌面复测。Win32 Intel Graphics 150%，DX12、Vulkan 前后都记录 WTS 本地解锁和一个活动显示器；四次均为 `group=3 hit=root work=inside outputs=1`，双窗读回、原生命中回停、恢复、撤销通过，退出 0。不改候选位置或命中规则，输入仍由程序注入。不是实体拖放、异 DPI 或拔屏。二进制哈希和状态见 `build/devtools/r5/q1-731/unlocked-{retained,fresh}-state.log`。

WSLg X11 第 487 轮确实命中主窗，但第 82 轮之后停在关闭检查，记录里只剩主窗且没有待绘请求。另用[同步回调测试](../tests/dock/native_progress_test.cpp)复现：子窗成功帧里请求主窗重画时，可以立即重入同一个尚未退出的探针，主帧被忙标志跳过。将[关闭检查](../tests/dock/native_progress.cpp)交给运行时的零延迟计时器；若期间已有主窗帧处理过检查，就不重复请求。探针另每 2 秒检查一次，连续 10 秒阶段和轮次都未变化时报告状态并退出，不驱动重绘；若平台事件循环本身阻塞仍需外层超时。此变更只影响测试驱动，不改变 Dock 命中、拖动或窗口调度。

第 490 轮 WSL2 软件 Vulkan，X11 和 Wayland 各完成 100 轮，分别为原生命中及命令回停。补充探针停止后的回调保护后，第 492 轮 WSLg X11 和私有 Xvfb 又各过 100 轮，494 Wayland 单轮通过。未抹去第 482、486 轮 X11 超时和 485 的 `hit=none`；另有 Wayland 两次外层超时（11、100 秒），不能把所有超时都归因于重入。**同进程 100 次窗口开关只在第一次测回停**。

## 双屏手动观测

[lab_dock_manual](../tests/dock/manual_main.cpp)使用与 lab_dock 相同的场景和关闭回调，不生成操作、不读屏幕像素、不改显示设置。先运行 `--check`，再在具备设备的桌面上单独运行 `--observe`。PowerShell 7 示例，每次使用新目录：

```powershell
$run = New-Item -ItemType Directory -Path "build/dock-$(Get-Date -Format yyyyMMdd-HHmmss)"
$old = $env:CGPUI_RENDERER
try {
  $env:CGPUI_RENDERER = 'dx12' # 或 vulkan
  mcpp run --release -p tests/dock lab_dock_manual -- $env:CGPUI_RENDERER win32 --check > "$run/check.log"
  if ($LASTEXITCODE) { throw 'Dock preflight failed' }
  python -B scripts/dev/dock_manual_report.py "$run/check.log"
} finally { $env:CGPUI_RENDERER = $old }
```

观察时把上面 `--check` 改为 `--observe --layout "$run/desk.layout"`，两处日志改为 `observe.log`。**在窗口中操作后正常关闭主窗**，不要直接结束进程。按 Ctrl+S 才会写入布局。重启验证时复用保存的布局文件，改用新日志；`--check --layout FILE` 要求文件已存在。Linux 例：`CGPUI_RENDERER=vulkan CGPUI_LINUX_BACKEND=x11 mcpp run --release -p tests/dock lab_dock_manual -- vulkan x11 --check > check.log`；Wayland 两处都换成 `wayland`。macOS 参数为 `metal cocoa`，须另行原机验证。

1. 核实不是镜像、远程会话或虚拟输出，登记实际硬件和排列。若只有单屏，先验单窗和既有浮窗恢复，不计双屏。输入一个无敏感信息的测试标记，观察 main.cpp 的归属、撤销和焦点。
2. 用实体鼠标双向拖出、换屏、回停；每个落点停留至少一秒，对照预览、释放位置和可编辑性。保存浮窗布局再重启；只有布局会恢复。静置拔屏与拖动中拔屏分两次，每次重连并复核捕获、窗口唯一性和 Ctrl+Z；记录是否用过找回命令。
3. [快照](../tests/dock/manual_snapshot.cpp)约每 100 ms 轮询，只有状态变化才写行，可能漏掉短事件。检查 `layout_valid`、`panel_window`（3 号面板所在窗口）、`undo`、`preview`（空为无预览，0 为分离）、窗口和订阅计数。原始日志含工作区坐标、窗口位置及文档字节数，不记录文档内容、输入文本或原生句柄。不要把原日志当作可公开数据。
4. [离线报告](../scripts/dev/dock_manual_report.py)要求同一会话、连续序号、时间不倒退、首尾完整；末行重复最后一次实时状态，不算新样本。进程退出码和报告均须检查。`check` 只报告预检，`observe` 只报告相邻采样的变化，始终是 `physical=unverified`、`manual_review=pending`。显示器数量减少不证明拔线；`*_from_capture` 只说明前一次采样时应用持有捕获，分隔条或按下未拖动也可能触发。平台捕获与应用捕获分列，不支持时为 null，不把消失的窗口当成释放成功。

Wayland 的空显示列表与空窗口坐标表示未知，不统计为断屏；X11 使用统一缩放，不能通过它推断各屏真实 DPI。窗口变尺寸后首帧尚未恢复时 `presented=false, scale=null`，不沿用过期帧。即使检测到多个原点及缩放，也不能替代下面的逐项人工核验。

**窗口状态与待定位请求（schema 3）。** 每个窗口新增 `display_state`（normal、minimized、maximized、fullscreen 或 null）和 `placement`（fit 为拟合、restore 为恢复已存目标、null 表示未观察到请求）。缺失或不活动的窗口不能用来证明还原，状态查询失败也不推断为最小化。Wayland 的两字段均为 null。观察时先让非普通浮窗保持至少两个轮询周期，再手动还原，对照原始坐标、用户操作和窗口身份。

[离线计数](../scripts/dev/dock_manual_placement.py)的 `placement` 只比较连续样本中 Dock 编号和运行时编号都相同的活动窗。重点核对 `non_normal_to_normal`、`normal_return_with_clear` 和 `pending_final`。待办清除不等于移动成功：拒绝、无需移动和目标被替换也可能结束请求。若还原与处理跨越多个样本，两者不合成一次。v3 摘要不输出窗口编号或坐标；原 v2 日志仍可单独复算，不混拼、不补造状态。

**双向缩放与显示器减少的复查（仅 schema 3）。** 用 `python -B scripts/dev/dock_manual_report.py --transitions "$run/observe.log"` 查看[附加计数](../scripts/dev/dock_manual_transitions.py)。不加参数时保留原摘要；v2 不能补推。只输出数量，不输出坐标或窗口标识。

- `transitions.scale`：按同一持续活动的 Dock 编号和运行时编号比较已呈现帧。相邻变化为 `adjacent_up/down`；若中间只有一条或多条未呈现记录，另计 `after_gap_up/down` 或 `resumed_unchanged`。例如 100% → 未呈现 → 150% 只算一次 `after_gap_up`，不改变老字段 `same_runtime_scale_changes`。未呈现期间没有比例；不推断换屏时刻、路径或原因。窗口消失、替换、不活动、布局无效或已呈现但比例未知会打断比较；已开始的间隙计入 `interrupted_gaps`，尾部未结束的计入 `open_gaps`。
- `transitions.display_decreases`：相邻非空枚举减少时按**前一个样本**区分同窗拖动且有应用捕获、只捕获和空闲。无活动窗、多捕获、拖动归属不符、已知平台捕获不一致或前后布局无效均为 `ambiguous`。不支持读取平台捕获不视为不一致。即使是 `dragging_with_capture` 也不能证明拖动的是标签或发生了物理拔屏。
- `transitions.post_decrease`：[跟踪捕获源](../scripts/dev/dock_manual_recovery.py)，只针对上项的 `dragging_with_capture` 和 `captured_only`。从显示器减少的样本开始，要求源窗持续活动且 Dock 编号和运行时编号都不变。源窗的应用捕获和拖动均为 false、全局预览为空且所有活动窗的平台捕获均为 false，计入 `clear_on_decrease`（当次）或 `clear_later`（后续）。若此时没有已知的平台捕获，但有窗口不支持查询，则只计 `platform_unknown_on_decrease` 或 `platform_unknown_later`，结束本次跟踪，不推定平台已释放。
  - 显示器数量再次变化记 `display_count_changed`；空枚举、布局失效、源窗中断或数量相同但工作区、单位比例或缩放变化，记 `interrupted`。比较方式与[原生枚举](../examples/dock/outputs.cpp)一致，忽略顺序但保留重复项。其他窗口出现捕获或拖动、源窗在跟踪中已为 false 的信号重新变为 true，或跟踪中预览清空后再次出现，记 `input_changed`。这些都终止原跟踪，不把下次正常松手算作本次清理；日志结束时仍在跟踪记 `pending_final`。以上各结果互斥，每次符合条件的减少只记一个结果。
  - `captured_samples`、`dragging_samples`、`platform_capture_samples`、`preview_samples` 分别累计跟踪中源窗仍有应用捕获、拖动、平台捕获或全局仍有预览（含 0）的变化样本，可重叠。例如仅剩分离预览，下一样本预览消失且平台捕获均为 false，计一次 `preview_samples` 和一次 `clear_later`。计数不是持续时间；采样间可能漏掉释放或新输入，仍须在现场核实取消原因和后续操作。
- `transitions.returns`：分别统计最小化、最大化、全屏到普通的相邻状态变化，要求两次布局有效且为同一活动窗口。对照 `placement`、现场目标位置和再次手动移动的结果；这不是定位成功或窗口管理器验收结论。

### 同一次面板往返

在主窗为唯一窗口时编辑 main.cpp，确认已可撤销。拖出后让**同一浮窗**从低缩放屏移到高缩放屏再移回（例如 100% → 150% → 100%），每次移动后稍作停留，再拖回主窗，等浮窗关闭。若还要测试启动恢复、命令回停、拔屏，分开记录。用以下命令同时查看[往返](../scripts/dev/dock_manual_round_trips.py)和各窗口独立计数，两个开关也可单用，仅限 schema 3：

```powershell
python -B scripts/dev/dock_manual_report.py --round-trips --transitions "$run/observe.log"
```

- `round_trips.departures` 从有效主窗中面板 3 转入活动浮窗起算。首次采样时已在浮窗不算离开。主窗和浮窗的 Dock 编号、运行时编号以及工作区代次须保持一致，不能中转另一浮窗。每次离开只归入 `returned`、`interrupted` 或 `floating_final` 之一。回停时原浮窗可以已关闭，不因此推断它释放了捕获。以下统计只针对已回停的往返，每次每项最多记一。
- `scale_up/down` 看浮窗内的变化，`both_directions` 要求同一连续区段有升也有降。未呈现可间隔，已呈现但比例未知则断开。两次单向往返、两个浮窗或主窗的比例不能合并。比例变化不说明经过哪些屏幕，也不保证回到原比例。
- `detach_preview` 要求离开前一条是主窗拖动且预览分离，目标浮窗此前不存在；`main_preview` 要求返回前一条是源浮窗拖动且预览主窗。均须唯一捕获且没有已知的平台矛盾。`paired_previews` 在同一次往返观察到两者；`both_directions_with_previews` 还要求浮窗内双向缩放。日志没有拖动面板 ID，仍需现场核对操作和落点。
- 从离开前一条到回停，`undo_throughout` 表示所有采样都可撤销，`bytes_changed` 表示已知文档长度发生过变化，`document_unknown` 表示有缺测。这不能证明内容或历史一致，须检查标记并亲自撤销。
- `baseline_on_return` / `baseline_later` 表示当次或后续采样恢复为原主窗、一个运行时记录、与离开前相同的订阅数。离开前不是单窗单记录或缺诊断记 `baseline_unavailable`。等待时新建窗口、再次离开或主窗连续性中断，记 `baseline_interrupted`；末尾仍未恢复记 `baseline_pending_final`。这五项合计等于 `returned`，计数相同不证明对象相同，也不是泄漏检测。

**日志版本 2**：每次启动使用独立的随机 `run_id`。即使窗口系统、渲染后端、序号和时间相容，混合两个会话的行也会被拒绝。它只防误拼接，不能认证日志来源，不进入摘要。旧版没有会话标识，请重新运行，不要手动补字段。

2026-12-21，Win32 Intel Graphics 150% 单屏，DX12 / Vulkan 均在默认启动时记录 1 个已呈现窗口、面板 3 属于窗口 1；加载 [offscreen.layout](../tests/dock/offscreen.layout) 后记录 2 个窗口、面板 3 属于窗口 2。另用程序只向自建观测窗口发送最小化、还原和关闭，分别得到 3 / 4 个变化采样（含首样本）。两端都记录到呈现帧失效、恢复和正常尾行。见 `build/devtools/r5/m4-manual-{dx12,vulkan}-{root,restore,observe}-13.log` 及同名 JSON。未产生物理拖放或拔屏。

WSLg X11、Wayland（llvmpipe 软件 Vulkan）同样通过 v2 默认与恢复预检，窗口及面板归属与上面相同。X11 报告一个 100% 工作区；Wayland 的 `displays=[]`、`bounds=null`、`platform_capture=null` 表示这些信息不可用。报告中的显示列表长度 0 配合 `unknown_display_samples=1`，**不是检测到没有屏幕**。日志在 `build/devtools/r5/m4-linux-05/manual-{x11,wayland}-{root,restored}-15.log`，不是独立 Linux 桌面证据。

2026-12-25，第 770 轮，Windows Release 定向构建，Intel(R) Graphics 单屏 150%。旧逻辑在 TestApp 的浮窗最小化、模拟断屏、还原后没有补定位。新版 Dock 十项回归及四项结构检查通过。另在本地解锁桌面实跑 v3 的 DX12、Vulkan，各自默认和离屏文件启动共四次 `--check`。默认主窗 1152×660；重载后主窗 960×520、浮窗 480×300，面板 3 属于浮窗。均已呈现、状态普通、原点在工作区，采样时没有待定位请求。这四次仅为启动预检，不包含真实窗口还原过程或拔屏。

## Dock 验收矩阵

按[执行顺序](superpowers/plans/2026-12-18-makepad-components.md#dock-执行顺序)从 R1 开始，以下各行独立执行。“待测”指缺少该环境的实测证据。

| 项目 | 启动条件与操作 | 通过条件 | 当前状态 |
|---|---|---|---|
| Windows / DX12、Vulkan | 单屏即可做 T3。用系统输入跨窗拖出、取消、回停并恢复已有窗口 | 命中对应窗口，取消不改布局，恢复后焦点、大小及位置正确 | T3 单屏两后端通过，另有原生关闭与离屏启动恢复。T2 的 DX12 复跑记录见上 |
| Linux / X11 / Vulkan | 原生 X11 桌面就绪，检查窗口移动、缩放和跨窗回停 | 客户区命中与预览一致，关闭后无残留 | Xvfb T2 与私有 XTEST 回停通过，原生桌面待测 |
| Linux / Wayland / Vulkan | 原生 Wayland 会话就绪，记录合成器与协议能力；测试受限路径及移动命令 | 不依赖全局坐标；受限时明确提示，命令可移出和返回 | WSLg T2 命令通过，原生桌面待测 |
| macOS / Metal | 原生 macOS 桌面就绪，检查坐标方向、不同 backing scale 和跨窗回停 | 正确命中并保留焦点；不把 Vulkan 结果算到 Metal | 适配与探针已写，编译及运行待测 |
| T4 异 DPI 拖放 | 两块真实扩展屏设置不同缩放（如 100% / 150%），用实体鼠标双向拖出、跨屏、回停，再保存并重启 | 预览、落点、逻辑尺寸正确；换窗时可撤销，重启后恢复布局 | 待实测 |
| T4 拔屏与重连 | 浮窗在副屏静置、正拖往副屏时分别物理断开副屏，随后重连 | 拖动取消且无残留捕获；窗口在剩余屏可用或面板可回主窗；重连不重复建窗 | T1 模拟通过，实物待测 |

每次记录构建版本、系统与显示协议、实际 GPU / 驱动 / 后端、显示器排列及缩放、输入来源、操作、结果和证据位置。每步检查面板唯一归属、文档和撤销历史；关闭浮窗后核对窗口与订阅计数。系统输入、软件 GPU、模拟断屏或截图不能替代 T4 实物操作；T4 也不证明 T5 出光延迟。
