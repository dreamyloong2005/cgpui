# S6 · 在 CGPUI 帧内录制原生离屏内容（实验接口）

适用于可信的本地绘制代码：DX12、Vulkan 或 [Metal 候选入口](#metal-候选路径)把内容画到 CGPUI 提供的一张透明纹理，普通 UI 按绘制顺序采样、裁剪、叠加。只需要计算、滤镜或网格时，优先使用[受控渲染图](render-graph.md)，不必编写后端代码。

帧内录制接口**不导入外部纹理**。已有离屏图像时，另选 [S6 外部提供器](external-images.md)，可带一次性完成信号或[独立生产队列的原生完成点](external-images.md#独立生产队列)。对应的 [Metal 外部提供器](external-images.md#metal-候选路径)是独立候选包，不依赖帧内适配器。两种接口都不允许回调阻塞等待外部工作，也不提供跨设备共享。

## 接入

在应用已有 UI 和渲染器依赖之外，只选需要的适配器。三个包均依赖 [native-pass](../packages/native-pass/mcpp.toml)，不依赖 G1、S2–S5。公共头不自动引入平台 SDK。

```toml
[target.'cfg(any(os = "windows", os = "linux"))'.dependencies]
cgpui.native-vulkan = { path = "../../packages/native-vulkan" }

[target.'cfg(os = "windows")'.dependencies]
cgpui.native-dx12 = { path = "../../packages/native-dx12" }

[target.'cfg(os = "macos")'.dependencies]
cgpui.native-metal = { path = "../../packages/native-metal" }
```

例如，Windows 下创建一个画红矩形的 [DX12 生产者](../include/cgpui/renderer/native_dx12.hpp)。先对实际的 `renderer.backend_info().backend` 调用 `NativePass::support`，再选择相应工厂。构造成功只代表参数有效，不代表设备已绑定。

```cpp
#include <d3d12.h>
#include "cgpui/renderer/native_dx12.hpp"
#include "cgpui/ui/paint.hpp"

cgpui::Result<cgpui::NativePass::Handle> tile() {
  return cgpui::make_dx12_native_pass({64,64}, {},
      [](const cgpui::Dx12NativeContext& ctx, void*) noexcept {
        const float red[4]{1,0,0,1};
        const D3D12_RECT rect{8,8,56,56};
        ctx.commands->ClearRenderTargetView({ctx.rtv}, red, 1, &rect);
      });
}

bool paint_tile(cgpui::PaintList& list, const cgpui::NativePass::Handle& pass) {
  return list.draw_native({{10,10},{128,128}}, {77}, pass, cgpui::ImageSamplingMode::nearest);
}
```

[Vulkan 入口](../include/cgpui/renderer/native_vulkan.hpp)为 `make_vulkan_native_pass`。回调已在子通道 0 内，颜色附件索引 0，无深度。若需要兼容的管线，用 `std::bit_cast<VkRenderPass>(ctx.render_pass)` 取当前渲染通道。Windows 下从已加载的 Vulkan 模块获取设备函数；[双后端示例](../tests/native_pass/probe_callbacks.cpp)用 `vkCmdClearAttachments` 写入随帧移动的矩形。

## 生命周期和限制

- 只接受 RGBA8 UNORM、单采样、`NativeSync::inline_graphics`。每轴 1–4096 物理像素。每帧去掉空裁剪、按句柄去重后至多 4 个原生目标，总计 ≤4,194,304 像素。逻辑显示大小、图像 ID 与离屏分配身份独立；不能同时指定另一种图像来源或位图存储。
- [首次准备](../src/renderer/native_submission.cpp)按整批验证并绑定到一个渲染器的设备代际。即使适配器及代际数字相同，也不能跨渲染器使用；批内其他句柄不合法时不占用新句柄。绑定发生在实际提交之前，后续帧失败不撤销绑定。调整窗口大小、空帧释放附件不解除绑定。销毁渲染器或更换设备使已绑定句柄的 `expired()` 为真，必须重新创建。仅关闭原生窗口而继续持有渲染器不是受支持的销毁次序。
- 每个可见句柄在一次录制中至多调用一次。复用同尺寸存储，**不复用像素或命令**。每次先透明清空，设置全附件视口和剪裁。[DX12](../src/renderer/dx12/dx12_native_pass_record.cpp)在两次状态转换之间借出 RTV；[Vulkan](../src/renderer/vulkan/vulkan_native_recording.cpp)在同一命令缓冲内完成颜色写入到片段读取的依赖。无需外部信号。回调执行不等于成功提交或呈现，重试可能再次录制。
- 回调为 `noexcept`，第二个参数是工厂所收 `shared_ptr<void>` 的 `get()`。无状态时可以传 `{}`，也可以用共享所有权的别名指向对象中的字段。若从空的 `shared_ptr` 构造非空别名，复制它不能延长对象寿命，工厂会拒绝。绘制和提交也要求持有句柄，不能把 `pass.get()` 包成这种借用别名。调用者须保证指针实际指向所持对象或其有效子对象，并自行同步并发访问。
- 后端持有在途工作所需的引用，直到下一次安全准备或设备退役。用户保留句柄时，状态可比设备更长寿；不要在其中长期保存借出的设备对象。
- 只借出当前录制范围。不得重入窗口或渲染器，结束或重置命令缓冲、切换目标状态、接管队列、提交、呈现、释放或保存框架对象。禁止等待外部工作。这是可信代码的调用约定，**不是隔离任意原生命令的沙箱**。设备代际检查不能使私自保存的裸指针安全。

## Metal 候选路径

第 810 轮，仅 macOS 帧内录制。用 [`make_metal_native_pass`](../include/cgpui/renderer/native_metal.hpp) 创建句柄；在启用 ARC 的 Objective-C++ 回调中，按[移动图案示例](../tests/native_pass/probe_metal.mm)将 `device`、`encoder`、`target` 用 `__bridge` 临时转为 `id<MTLDevice>`、`id<MTLRenderCommandEncoder>`、`id<MTLTexture>`。不要转移所有权、结束编码或保存这些指针。自行创建的管线须与设备和 RGBA8 UNORM 单采样附件匹配。

[帧计划](../src/renderer/metal/metal_pass_plan.cpp)按可见句柄去重，独立执行上述 4 个目标和 4,194,304 像素上限。[整批绑定和分配](../src/renderer/metal/metal_native_frame.mm)完成后才借出编码器；优先匹配同一句柄，再复用同尺寸分配。每个目标都从透明黑开始，使用独立编码器，之后由同一命令缓冲的 UI 采样。命令缓冲持有附件，[独立的强引用](../src/renderer/metal/metal_native_record.mm)保留每批回调状态至完成。成功提交后槽位仍可持有句柄，直到替换、空帧或关闭。**状态可能在 Metal 完成线程析构**，不能阻塞或直接操作主线程 UI。

渲染器销毁立即撤销绑定，已取得但未呈现的帧不能借此继续调用。即使同一块 GPU、同样的代际数字，第二个渲染器也必须新建句柄。当前不承诺 Metal 设备丢失后的自动重建或恢复。

**原生复验，尚无通过结论。** 在 Apple Silicon 原生 Cocoa 会话中，设置 `MACOSX_DEPLOYMENT_TARGET=26.0`，记录设备与系统信息、原始日志和退出码。令 `bin` 指向本次 Release 的 bin 目录。

~~~bash
set -euo pipefail
bash scripts/dev/test.sh --profile release -p tests/native_metal -p tests/native_pass -p tests/architecture -p tests/header_cleanliness
bash scripts/dev/build.sh --release -p tests/native_pass -p tests/render_graph -p tests/compute -p tests/meshes -p tests/filters -p examples/hello_window -p examples/scene3d
python3 -B scripts/dev/check_native_probe.py "$bin/tests-native-pass/lab_native_probe" --backend metal --surface cocoa
~~~

[检查器](../scripts/dev/native_evidence.py)要求两个渲染器回调报告相同且非零的设备 `registryID`，检查错设备、过期句柄、遗留帧、两项预算拒绝及 4/4、8/8、9/9 退役。五次读回对照 3 × 8,192 + 32,768 + 4,096 = **61,440** 个区域像素。18 个含回调的命令缓冲共 66 次录制，其中 13 帧、49 次不读回；必须逐批成功完成。空帧不计数。硬件环境另行确认，不能仅凭 `software=0`、设备名称、相同 ID 或模拟报告签收。手动变更比例不等于跨屏拖动。

## 复验

以下 `$out` 为本次 mcpp Release 含 `bin`、`build.ninja` 的目录。验证层检查需要 Khronos validation layer。受控设备移除仅在独立 Windows 测试进程中运行。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/architecture -p tests/header_cleanliness -p tests/filters -p tests/meshes -p tests/compute -p tests/render_graph -p tests/native_pass
./scripts/dev/build.ps1 --release -p tests/native_pass -p tests/render_graph -p tests/compute -p tests/meshes -p tests/filters -p tests/scene3d -p examples/hello_window -p examples/scene3d
$probe = "$out/bin/tests-native-pass/lab_native_probe.exe"
$env:CGPUI_RENDERER = 'dx12'
& $probe dx12
python -B scripts/dev/check_native_probe.py $probe
& $probe dx12 --recovery
& $probe vulkan --recovery
```

Linux 使用相同参数的 `bash scripts/dev/test.sh`、`bash scripts/dev/build.sh`。以下是 WSLg **软件**对照；硬件验证不要允许软件设备或强制排除驱动。

```bash
for b in x11 wayland; do
  CGPUI_LINUX_BACKEND="$b" VK_LOADER_DRIVERS_DISABLE='*dzn*' \
    python3 -B scripts/dev/check_native_probe.py "$out/bin/tests-native-pass/lab_native_probe" --allow-software || exit 1
done
```

## 本机结果

2026-12-23，Release，第 634、635 轮。[原生消费者](../tests/native_pass/native.cpp)在 Win32 Intel(R) Graphics DX12 / Vulkan、WSLg llvmpipe X11 / Wayland Vulkan 共四条路径通过。每条路径对照 3 × 8,192 + 32,768 + 4,096 = **61,440** 个像素，最大线性字节误差 0。对照范围是[指定区域](../tests/native_pass/probe_frame.cpp)，不是整窗或物理屏幕。三条 Vulkan 路径均经[同步验证](../scripts/dev/check_native_probe.py)。

- 先画背景，再绘制原生图案、裁剪副本、白色覆盖层和同 ID 位图。回调故意把视口与剪裁改为 1×1，后续 UI 仍与参考一致。手动切换 1× / 2×，不是跨屏拖动。
- [连续 12 帧](../tests/native_pass/probe_sequence.cpp)不读回，重排并改变内容，4 个生产者合计 48 次录制。第五个目标和超像素预算分别被拒，失效请求未破坏原位图。空帧、首个渲染器关闭和第二个渲染器退出后累计观察到离屏附件退役 4/4、8/8、9/9。另在不读回时释放调用方最后一个引用，验证在途状态保留到下一安全帧。
- 第二个渲染器拒绝仍活跃或已经过期的旧句柄。留存未呈现帧再销毁首个渲染器，旧句柄立即失效，遗留帧不再进入回调。Windows 另测 [DX12 测试设备移除、Vulkan 模拟提交丢失与获取超时](../tests/native_pass/probe_recovery.cpp)；两端设备代际均从 1 到 2，旧句柄不可复用，新句柄恢复基准图。
- 第 640–642 轮，Windows 和 Arch WSL2 各通过上述 7 个成员 459 项及 22 项相关 Python 测试，含[双线程逆序绑定](../tests/native_pass/native_binding_test.cpp)、[格式和同步拒绝](../tests/native_pass/native_contract_test.cpp)、[绘制转交](../tests/native_pass/native_paint_test.cpp)及[模块边界](../tests/architecture/ownership/native_pass_structure_test.cpp)。第 643、644 轮另在四条路径复跑 S5。均不代替独立 Linux、Metal、物理多屏或正式 SDK 验收。

## 按需链接

macOS：在上述同一次 Release 构建后，准备 [S3](mesh-passes.md#metal-候选路径) 的 tint、swap，[S4](compute-passes.md#metal-候选路径) 的 count、weighted、bars 和 [S5](render-graph.md#metal-候选路径) 的 copy、swap 七个 **Metal** 包。变量指向对应文件，`swap` 是 S3，`swapGraph` 是 S5：

~~~bash
python3 -B scripts/ci/check_metal_consumers.py "$bin" "$tint" "$swap" \
  --compute "$count" "$weighted" "$bars" --graph "$copyGraph" "$swapGraph"
~~~

对照空窗、G1 和 S2–S6 七个 arm64 Mach-O。G1 固定源码仅在场景程序，S2 固定源码仅在滤镜与图探针，S6 的内联示例仅在原生探针；七个外置包的完整阶段均不得嵌入。源码归属不证明链接对象隔离。须另存 Darwin 构建图、链接命令和响应文件，核对仅原生探针引入 `native-pass` 和 `native-metal`，七者均无 DX12、Vulkan 原生适配器。不可将 Linux 的链接规则当作 Darwin 证据。

Windows / Linux：在 [S5 分包命令](render-graph.md#复验)的 `check_offscreen_consumers.py` 参数末尾追加 `--native`，保留全部 7 个外部程序。请在切换构建图之前检查，Linux 把 `--platform` 改为 `linux`。

第 632、633 轮 Windows PE 和 Linux ELF 各查 7 个消费者。只有原生探针链接 `native-pass` 和 `native-vulkan` 的生产对象，只有 Windows 原生探针另含 `native-dx12`。原生探针不链接 G1、S2–S5 生产包，也没有其完整着色器阶段。普通应用仍有后端接入成本：

| Release 消费者 | Windows x64 | Arch WSL2 x64 |
|---|---:|---:|
| 原生探针 | 1,707,008 B | 10,246,528 B |
| hello_window | 2,625,536 B | 10,206,480 B |
| hello_window 较第 608 / 613 轮 | +21,504 B | +37,112 B |

这是同名程序的跨轮观测，不是单一功能归因。原生探针含窗口与验证代码，不能直接与 hello_window 相减作为适配器净增。正式分发、同功能隔离体积和性能基线仍需单测。
