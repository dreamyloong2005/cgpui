# S6 · 在 Dock 内显示提供器自己的 GPU 图像

已有同设备 RGBA8 纹理时，使用这个可选接口。只想向 CGPUI 分配的离屏目标绘制时，使用[帧内原生录制](native-passes.md)；显示普通静态模型仍用 [SceneView](scene3d.md)。三者不要求互相链接。

## 接入

按目标选择包及头文件：[external-dx12](../include/cgpui/renderer/external_dx12.hpp) 仅 Windows，[external-vulkan](../include/cgpui/renderer/external_vulkan.hpp) 对应 Windows、Linux，[external-metal](../include/cgpui/renderer/external_metal.hpp) 是 [macOS 候选](#metal-候选路径)。除窗口、渲染器和 UI 等原有依赖外：

```toml
[target.'cfg(any(os = "windows", os = "linux"))'.dependencies]
cgpui.external-vulkan = { path = "../../packages/external-vulkan" }

[target.'cfg(os = "windows")'.dependencies]
cgpui.external-dx12 = { path = "../../packages/external-dx12" }

[target.'cfg(os = "macos")'.dependencies]
cgpui.external-metal = { path = "../../packages/external-metal" }
```

1. 核对实际后端与 `NativePass::support`。为每个视图调用一次 `make_dx12_external_image`、`make_vulkan_external_image` 或 `make_metal_external_image`，传入纹理宽高、提供器状态及非阻塞的 `noexcept` 获取函数。状态可为空；非空指针须有[共享所有权](native-passes.md#生命周期和限制)，不同于每帧发布的图像租约。[示例](../tests/external_image/provider.cpp)仅在状态中存来源的弱引用，来源退出后仍可安全绘制空内容。
2. 在 [Dock 的内容绘制回调](../tests/external_image/dock_scene.cpp)中使用 `list.draw_native(rect, {77}, pass, ImageSamplingMode::nearest)`。调整显示区域不必更换句柄。纹理尺寸或设备改变要创建新句柄；旧句柄不会跟随窗口跨渲染器迁移。提供器有新内容时由宿主请求重绘。
3. 后端按当帧可见句柄去重后调用获取函数。它能借用当前设备以及该句柄的缓存槽，不能持有槽地址、重入框架、排队等待或私自提交框架命令缓冲。每轴 1–4096 物理像素，与帧内原生录制共用每帧 4 个目标、4,194,304 像素的预算。不同可见句柄同帧不能提交同一图像，即使一个仍在等信号。

| [返回状态](../include/cgpui/renderer/external_image.hpp) | 约定 |
|---|---|
| `pending` / `closed` | 没有纹理、租约、完成信号或录制函数。本帧透明，不复用上一帧像素；仍显示的句柄下次可再次查询。 |
| `record` | 返回图像、拥有资源的 `shared_ptr` 租约和 `produce`，不带信号。提供器在本帧图形命令流中写入并完成屏障，回调第二个参数为 `lease.get()`。录制后仍可能提交失败。 |
| `ready` | 返回图像、租约及**恰好一种**信号，不带录制函数。可选一次性原子标志（确认写入和可见性转换完成后以 release 发布，框架以 acquire 读取）或下述原生完成点。尚未到达时画透明，不显示旧图。 |

### 独立生产队列

用同一 SDK 重编提供器和应用。两个按值返回的图像结构和两个后端的请求都新增了字段，不能与旧二进制混用。普通窗口仍可用 `record` 和 CPU 发布；不需要把所有窗口都改成双队列。

- **DX12**：已有同设备的独立 DIRECT 队列可继续使用；没有时，在获取回调内调用 [`dx12_producer_queue(request)`](../include/cgpui/renderer/dx12_producer.hpp)。返回借用指针，失败为 null，不回退到 UI 队列。每个渲染器设备代际首次请求时才创建，多个受信任提供器共享，帧间串行提交，不能用等待未来 UI 操作的任务堵住其他生产者。不要留存请求或把 COM 引用存进长寿命的应用对象。隐藏或更换面板仅退役本次图像、命令和租约，设备重建时连同队列一起退役。见[队列选择与代际复验](../tests/external_image/queue_dx12_selection.cpp)。
- 完成写入并转换到 `PIXEL_SHADER_RESOURCE` 后，由 DX12 生产队列 `Signal`。返回 `fence` 和 `value`，租约同时持有纹理和 fence。检查两者的设备身份；`GetCompletedValue()` 返回 `UINT64_MAX` 时不采样，复查设备移除原因，不因单个无效发布重建活设备。见[生产端](../tests/external_image/queue_dx12.cpp)。
- **Vulkan**：显式从 [vulkan_producer.hpp](../include/cgpui/renderer/vulkan_producer.hpp) 调用 `create_vulkan_renderer_with_producer(desc)`，只支持交换链窗口。要求同一图形队列族至少两条队列、`VK_KHR_timeline_semaphore` 扩展及特性。不覆盖 `CGPUI_VULKAN_DEVICE` 指定的设备；自动选择可与普通窗口不同。不满足时创建失败，不借用 UI 队列。普通创建路径的 `producer_family` 为 `UINT32_MAX`，不接受原生时间线。
- 在获取回调中按 `request.producer_family` 取索引 **1** 的队列，准备图像和命令；在帧间由宿主串行提交到该队列。最后一次屏障后由 GPU 发出时间线信号，返回 `timeline = std::bit_cast<std::uint64_t>(semaphore)` 和 `value`。跨队列不能用 CPU 标志代替可见性依赖。[后端](../src/renderer/vulkan/vulkan_external_image.cpp)先查计数；仅将已到达的点加入 UI 提交的片元阶段等待。[同一时间线取最大值](../src/renderer/vulkan/vulkan_producer_waits.cpp)，保留交换链的二值等待和完成信号。见[创建](../tests/external_image/queue_vulkan_resources.cpp)及[提交](../tests/external_image/queue_vulkan.cpp)。
- 原生完成值须递增，保留 0 和 `UINT64_MAX`。不得用 CPU 提前发完成信号、回退计数或在租约结束前覆写纹理。宿主必须保证写入能独立结束，在关闭前停止生产并排空。设备可能在 `present()` 内重建，禁止在应用中跨代持有旧设备的强引用。[测试用门闩](../tests/external_image/queue_cycle.cpp)只延迟**开始写入**；看门狗开闸视为失败。生产代码不要依靠未来一次 UI 回调才能结束写入。

### 资源与同步

- [DX12](../src/renderer/dx12/dx12_external_image.cpp)检查 COM 设备身份、资源描述、允许创建 SRV、非交换链或框架目标；采样时须处于 `PIXEL_SHADER_RESOURCE`。[Vulkan](../src/renderer/vulkan/vulkan_external_image.cpp)检查声明的 VkDevice、尺寸和格式，只创建自己的图像视图及描述符，**不接管 VkImage 和显存**。提供器保证元数据准确、具备 SAMPLED 用法、当前图形队列族拥有资源、布局为 `SHADER_READ_ONLY_OPTIMAL` 且片段可读。两端都要求 2D、单层、单级、单采样 RGBA8 UNORM。
- 缓存是可丢弃的优化。框架按设备代际和句柄保存缓存槽，成功提交才发布一次指针替换；批次验证失败或取图超时丢弃候选。隐藏、目标退役或设备更换都可能清空缓存。请使用不可变对象替换；框架不会撤销对象内部的修改或录制函数的外部副作用。
- **租约不是缓存。** 租约必须独立拥有图像和传输等关联资源。在途期间不得改写或回收。提供器自行保活尚未完成的外部工作，不能依赖本帧待定的引用。关闭窗口前先停止生产并清理外部工作；不要把设备子对象保存在会比设备更长寿的应用状态里。
- Vulkan 提交报告丢失时，保留可能已提交的引用但不发布候选，撤销旧设备句柄。销毁前[等待所有队列](../src/renderer/vulkan/vulkan_retirement.cpp)，仅内存不足补试一次。如果最终仍不能确认安全退役，输出诊断并保留整套设备状态至进程退出；这是异常资源滞留，不是正常回收或恢复成功。

这是受信任提供器的接口，不验证裸指针、实际图像布局或虚假的完成通知。只借用同一设备上的对象，不导入跨进程或跨设备资源。CPU 原子标志不是 GPU 屏障。

## Metal 候选路径

第 811 轮，仅限可信的同进程提供器。与 [Metal 帧内录制](native-passes.md#metal-候选路径)共用可见性、设备绑定和帧预算，但使用不同的工厂和纹理所有权。无需链接 `native-metal`。用 ARC 下的 `__bridge` 转换指针，不转移所有权。租约可能在 Metal 完成线程析构。

- [获取](../tests/external_metal/provider_metal.mm)：从 `MetalImageRequest::device` 借用设备，返回独立的、同设备、同尺寸、单层单采样单 mip 的 2D RGBA8 UNORM 纹理。要求显式 ShaderRead、private 或 shared 存储，不能关闭危险跟踪。拒绝仅供帧缓冲使用的纹理、视图及 buffer、heap、IOSurface 支撑的别名。不要交回框架持有的目标。所有非空候选都要参与[批次去重](../src/renderer/metal/metal_external_batch.cpp)，包括还没发布的图像。
- `record`：提供器在借用的命令缓冲上创建并结束自己的编码器，例如将逐行对齐的暂存数据复制到私有纹理。不得提交、等待、长期保存缓冲或引用其他框架目标。整批验证通过前不录制。失败帧丢弃候选缓存，不撤销提供器对可变对象的修改。
- `ready`：一次性原子标志只能在写入和可见性已经完成后发布。独立生产队列用[生产端示例](../tests/external_metal/queue_metal.mm)的 `MTLSharedEvent` 及递增值，不能同时带原子标志或录制函数。生产者自行持有队列和外部工作；GPU 在写入后发信号。若事件报告创建设备，必须匹配；[事件的设备属性可为空](https://developer.apple.com/documentation/metal/mtlevent/device)，不据此放宽纹理设备检查。
- [消费](../src/renderer/metal/metal_external_frame.mm)：只对已经到达的值编码 GPU 等待，绝不等待未来帧。未到达、`pending` 或 `closed` 时不提交该图像绘制，仍绘制 Dock 背景及覆盖层。成功提交后才发布缓存；每批独立保留实际采样的租约直至完成。隐藏、重新绑定或销毁时不能提前回收在途租约。

**无窗合约与原生入口分开检查。** [外部图像套件](../tests/external_metal/mcpp.toml)必须实际运行 4 项，[帧内套件](../tests/native_metal/mcpp.toml)必须运行 3 项；只看工作区退出码会漏掉 `no tests found`。mcpp 先声明程序，再按平台替换入口；非 macOS 运行外部图像探针会报不支持并退出 3。两个 Metal 适配器都是工作区候选，复制公开头不等于发行 SDK 带有对应库。

**原生复验，尚非通过记录。** 在 Apple Silicon 原生 Cocoa 会话中设置 `MACOSX_DEPLOYMENT_TARGET=26.0`。令 `bin` 指向同一次 Release 构建的 bin 目录，按[七包准备说明](native-passes.md#按需链接)指定外置 Metal 包。

~~~bash
set -euo pipefail
bash scripts/dev/test.sh --profile release -p tests/external_metal -p tests/native_metal -p tests/native_pass -p tests/architecture -p tests/header_cleanliness
bash scripts/dev/build.sh --release -p tests/external_metal -p tests/native_pass -p tests/render_graph -p tests/compute -p tests/meshes -p tests/filters -p examples/hello_window -p examples/scene3d
probe="$bin/tests-external-metal/lab_metal_external_probe"
python3 -B scripts/dev/check_metal_external_probe.py "$probe"
python3 -B scripts/dev/check_metal_external_probe.py "$probe" --queue
python3 -B scripts/ci/check_metal_consumers.py "$bin" "$tint" "$swap" \
  --compute "$count" "$weighted" "$bars" --graph "$copyGraph" "$swapGraph" --external
~~~

### 同一次 Release 的显式对象核对

已有 `bin` 的检查只看嵌入内容。要验证链接边界，在独立干净目录用下列命令代替上面的 build 和消费者检查；另用同一构建的探针执行两种窗口测试。命令不运行图形程序：

~~~bash
MACOSX_DEPLOYMENT_TARGET=26.0 python3 -B scripts/ci/metal_release.py -j 2 \
  --mesh "$tint" "$swap" --compute "$count" "$weighted" "$bars" \
  --graph "$copyGraph" "$swapGraph" > metal-release.json
~~~

[联合检查](../scripts/ci/metal_release.py)先验七个外置包，再通过[同次构建](../scripts/ci/size_tools/darwin_build.py)确定八个程序的路径，按每个程序的响应文件、编译命令、Ninja 历史和薄 arm64 macOS 对象逐一核对。按[来源和所属包](../scripts/ci/size_tools/metal_darwin.py)要求 S6 帧内和外部探针同时有 `native-pass`，但分别只带 `native-metal` 和 `external-metal`。通用 Metal 设备的批处理代码不算外部工厂。缺少链接输入不能用正确的 MSL 补足，反之亦然。只使用返回成功的完整报告。原机结果、链接后保留符号、成品体积和设备验收仍需实测。

| 进程 | 对照和拒绝 | 必须完成的 UI 采样批次 |
|---|---|---|
| [普通发布](../tests/external_metal/sequence.cpp) | 21,984 点，冷/热缓存回滚、错窗口、重复纹理、尺寸/格式/同步/租约、延迟发布、隐藏和关闭；主序列 23 份租约退役、18 次录制 | 20 批 20 图，含 14 批无读回 |
| [独立队列](../tests/external_metal/queue_cycle.cpp) | 10,080 点，生产已提交而写入尚未放行时 UI 仍刷新三帧并调整尺寸；放行后显示第 173 帧，交接后隐藏、1 份租约退役 | 2 批 2 图，含 1 批无读回 |

普通发布在第二个窗口先做冷缓存拒绝，从两窗提供器取得相同的非零 `registryID`，仍须拒绝跨渲染器借用。测试门闩只控制生产开始，8 秒看门狗开闸即失败。直接运行也有 55 秒进程时限，覆盖生产开始前的第一帧；Python 外层另设 60 秒。第八个 Mach-O 不应含 G1/S2 源、七个外置包的完整阶段或 S6 帧内示例源码。另存 Darwin 实际链接输入，核对仅外部程序引入 `external-metal`，仅帧内程序引入 `native-metal`，两者共用 `native-pass`。软件模拟、合成日志和头文件测试不能代替硬件、真实链接、驱动恢复或物理显示验证。

## 复验

在[帧内原生录制的构建、测试命令](native-passes.md#复验)中均追加 `-p tests/external_image`。下列 `$out` 是对应 mcpp Release 输出目录。恢复命令只用于 Windows 独立测试进程。

```powershell
$probe = "$out/bin/tests-external-image/lab_external_image.exe"
python -B scripts/dev/check_external_image_probe.py $probe --dx12
python -B scripts/dev/check_external_image_probe.py $probe --dx12 --recovery
python -B scripts/dev/check_external_image_probe.py $probe --dx12 --queue
python -B scripts/dev/check_external_image_probe.py $probe
python -B scripts/dev/check_external_image_probe.py $probe --recovery
python -B scripts/dev/check_external_image_probe.py $probe --queue
./scripts/dev/test.ps1 --profile release -p tests/renderer vulkan_device_recovery_retirement_test
./scripts/dev/test.ps1 --profile release -p tests/renderer vulkan_device_recovery_acquire_sync_test
./scripts/dev/test.ps1 --profile release -p tests/renderer vulkan_device_recovery_create_outputs_test
```

独立 Linux 硬件用同一个 Python 脚本加 `--queue`，分别指定 `CGPUI_LINUX_BACKEND=x11` 和 `wayland`。独立队列模式拒绝软件适配器，不能与 `--allow-software` 或 `--recovery` 合用。以下只做普通路径 WSLg **软件**对照：

```bash
for b in x11 wayland; do
  CGPUI_LINUX_BACKEND="$b" VK_LOADER_DRIVERS_DISABLE='*dzn*' \
    python3 -B scripts/dev/check_external_image_probe.py "$out/bin/tests-external-image/lab_external_image" --allow-software || exit 1
done
```

## 本机结果

2026-12-23，Windows x64 Release 独立生产队列，内容块和 UI 标记逐像素比对，最大线性字节误差均为 0：

| 设备 | 读回 | 受控异常与恢复 |
|---|---:|---|
| Intel(R) Graphics、NVIDIA GeForce RTX 5070 Ti Laptop GPU / DX12 | 各 11 帧、14,640 点 | 在已准入帧的[提供器轮询内移除测试设备](../tests/external_image/queue_dx12_recovery.cpp)，观察到 fence 哨兵值；同帧要求重试，旧句柄拒绝，新代际重建生产队列。两卡另开 `CGPUI_DX12_DEBUG=1`、`CGPUI_DX12_GPU_VALIDATION=1`，分别用 `CGPUI_DX12_ADAPTER=minimum_power` 和 `high_performance` 验证。 |
| NVIDIA GeForce RTX 5070 Ti Laptop GPU / Vulkan | 11 帧、19,248 点 | 两个代际各在门闩关闭时[模拟取图超时](../tests/external_image/queue_vulkan_hooks.cpp)，另在已排空后模拟一次计数查询丢失；新设备重新绑定函数。两次 Khronos 验证层激活，无同步或验证诊断。 |

实际提交生产命令后，门闩保持关闭，另一个句柄重复引用同一图像被拒，UI 仍完成三次读回和一次同尺寸 resize。放行后只由 GPU 发布帧号 173。最后一次可见提交不读回且移除缓存，图像仍由在途帧持有，隐藏后回收。Vulkan 的[窗口资源等待](../src/renderer/vulkan/vulkan_surface_idle.cpp)只等图形及呈现队列，不让取图失败或交换链重建等待生产队列；设备销毁仍需全设备退役。这证明挂起的生产任务不阻塞这些 UI 操作，不测两条队列是否同时占用执行单元。

显式选择本机只有一条图形队列的 Intel Vulkan 设备、WSLg llvmpipe 分别拒绝创建该渲染器。普通模式在 Win32 Intel 双后端和 WSLg 软件 X11 通过，Windows 另复验原有受控恢复。WSLg Wayland 有成功样本，也有下述准入超时。没有将软件或受控异常计作独立硬件或真实掉卡。

**恢复边界**：[受控连错测试](../tests/renderer/vulkan_device_recovery_acquire_sync_test.cpp)先复现提交失败后修复等待也失败、resize 错用已重置且无人触发的 fence；另复现取图失败、重建信号量失败后误销毁未定义的输出。现在仅在创建成功后发布句柄；已阻断呈现时，resize 等到安全退役后连同获取信号量和帧 fence 一起重建。两例在 Win32 Intel Vulkan 均恢复原像素，设备代际仍为 1。

**设备和交换链候选**：[九处创建失败测试](../tests/renderer/vulkan_device_recovery_create_outputs_test.cpp)模拟内存不足，并让失败函数写入不可使用的输出。修复前，命令池、纹理与字形的描述符布局及池、渲染通道、文字 / 图像 / 圆角矩形管线布局均曾将该输出传给销毁函数；[测试钩子](../tests/renderer/vulkan_failed_create_test_support.hpp)拦截假句柄，不交给驱动。现在[单句柄创建](../src/renderer/vulkan/vulkan_create_child_internal.hpp)只在成功后转移所有权。Win32 Intel Vulkan 九处均通过：前五处重建设备失败后清理候选、停止重试；后四处重建交换链失败后禁止提交，显式 resize 在原代际恢复逐字节相同的像素。只覆盖列出的路径，不将受控错误计为真实内存耗尽。

**按需链接**：加入独立队列和创建失败修复后，两端八个消费者复验，仅外部图像探针链接对应外部适配器。Windows PE / WSL2 ELF 的探针为 1,941,504 / 10,450,784 B，hello_window 为 2,654,720 / 10,240,296 B。较第 667、668 轮，探针增加 42,496 / 49,184 B，hello_window 增加 7,168 / 5,696 B；后者仍不链接外部适配器。这是跨轮变化，不是单功能净增。

### 长时资源与延迟

见[第 728 轮的复验方法与原始指标](external-image-pressure.md)。在本机 NVIDIA DX12 上，按设备代际复用生产队列代替每图新建，300 轮后采样到的进程句柄峰值增量由 601–604 降为 3–7，DXGI 本地增量由 6,144,000 B 降为 0。直接 D3D12 对照也复现句柄增长；Intel 未复现。另修正了原生绘制长期保留每次字形查询的行为。窗口复测与软件对照分列，不将计时视作 GPU 执行或屏幕出光。

### Wayland 独立客户端对照

**未结项**：同一 WSLg llvmpipe 环境、同一验证层，普通提供器在帧 67 再现 3 秒准入超时。随后 6 次中 3 次失败；开启客户端协议跟踪的另 6 次中 2 次失败，两次均在最后一次提交约 3 秒后才开始销毁，部分 `wl_buffer.release` 到销毁时才被丢弃。交替先后顺序对照原版与待准入时额外读显示套接字的实验版，两组各 10 次、各失败 5 次；实验版 5 次均为 `Wayland image not ready`，不是 `Wayland frame still in flight`。未保留实验读循环。[探针](../tests/external_image/probe_frame.cpp)增加了失败阶段、尝试次数和最后一条待定原因；期限不延长，不重试提交。

在待查桌面运行下列命令。做隔离对照时只切换到另一个 Wayland 合成器，保留探针、驱动、验证层和参数：

```bash
CGPUI_LINUX_BACKEND=wayland VK_LOADER_DRIVERS_DISABLE='*dzn*' \
  python3 -B scripts/dev/measure_wayland_admission.py \
  "$out/bin/tests-external-image/lab_external_image" --allow-software --runs 10
```

[监测进程](../scripts/dev/wayland_roundtrip.py)用独立连接预热，每次收到回复后间隔约 5 ms 再发一次 `wl_display_roundtrip`。拒绝继承 `WAYLAND_SOCKET`，不读取应用连接。每轮 JSON 的 `duration_ns` 是[原校验器](../scripts/dev/check_external_image_probe.py)的调用区间，包含子进程启动与退出，不是单帧耗时。`peak_ns` 是与区间相交的最长完整往返，`overlap_ns` 是单次往返与区间的最大交集。慢回复可能主要发生在程序退出后，不能只看峰值。[命令](../scripts/dev/measure_wayland_admission.py)保留每轮日志；任一探针失败总退出 1，监测失败退出 2，未就绪或结束后 5 秒仍无回复则回收监测进程。没有用往返结果豁免超时。

2026-12-23，Windows 本地会话锁定，Arch WSL2、llvmpipe 26.1.6、Khronos 验证层，普通模式。下表两组使用**同一个文件**，复核前后 SHA-256 为 `5b36c882c2000500b0b9b907b09b892e64daeaa2a9321fd7c8fef0c8ca942ceb`：

| 合成器 | 校验通过 | 同轮独立客户端的最大单次交集 |
|---|---:|---|
| WSLg 1.0.73.2 | 5/10，退出 1 | 失败轮 3.074–4.138 秒，通过轮 2.125–2.497 秒。5 次均为图像未就绪，非提交 fence。 |
| 私有 Weston 15.0.1，headless + pixman + kiosk | 10/10，退出 0 | 各轮均小于 1 ms。另过 [Wayland 准入生命周期](../tests/renderer/wayland_frame_admission_test.cpp)。 |

另一组 WSLg 10 次均通过，其中一次完整往返 4.114 秒，却仅与校验重叠 17.84 ms，说明不能凭慢回复推断应用帧超时。改用不经过 CGPUI 或 Vulkan 的 `weston-simple-shm`，每次显示 1.5 秒后主动停止，6 次中 4 次也观察到独立客户端完整往返超过 3 秒。已确认其他连接也会停顿，不能由此判定是 WSLg 转发、合成器还是主机调度。下一步应在解锁的同一桌面和独立 Linux 上复测，私有软件合成器不替代这两项，也不计作独立生产队列或物理输入验收。

### 早期普通模式基线

2026-12-23，第 668–670 轮。Win32 Intel(R) Graphics DX12 / Vulkan 和 Arch WSLg llvmpipe X11 / Wayland Vulkan 四条路径各对照 14 帧、**21,984 个像素**，最大线性字节误差 0。只检查内容区和独立 UI 标记。[Vulkan 校验](../scripts/dev/check_external_image_probe.py)要求两个设备的验证层确已启用、完整事件序列、无同步或验证诊断。

- [合成与拒绝](../tests/external_image/sequence.cpp)：帧号图案、1× / 2× 显示、覆盖层、切换标签、32×24 → 48×24、无读回更新 12 帧、生产端退出。拒绝跨渲染器、同帧别名、尺寸、格式、同步和租约错误；Vulkan 另以另一 VkDevice 验证。主序列创建和退役各 22 份，另有首次两项批次中第二项无效，二者均未录制并立即回收。
- 已知 GPU 完成后，故意延后 3 帧才由另一线程发布，期间只见背景。发布后同一纹理可在相邻帧转交不同句柄而不再上传。这只验证 CPU 发布判断，独立队列由上面的 `--queue` 另验。
- [受控重建](../tests/external_image/recovery.cpp)：测试进程 DX12 移除及 Vulkan 模拟提交丢失，设备代际 1→2，旧通道拒绝，新通道恢复。另验 Vulkan 取图超时和[退役等待注入](../tests/renderer/vulkan_device_recovery_retirement_test.cpp)。第 652 轮首帧失败和取图超时复现缓存滞留，修复后通过。第 663 轮 Wayland 在帧号 58 未通过；加入分阶段诊断后第 669 轮通过，未确定原失败原因。
- 扩展[分包检查](native-passes.md#按需链接)为 `--native --external`。第 667、668 轮两端各查 8 个程序，只有本探针链接外部提供器适配器。Windows PE / Linux ELF 的外部探针分别为 1,899,008 / 10,401,600 B，hello_window 为 2,647,552 / 10,234,600 B，较第 632、633 轮增加 22,016 / 28,120 B。包含后端与退役路径变化，不是单功能净成本。

仍需真实跨屏、异 DPI 和拔屏、独立 Linux、macOS / Metal、可见窗口长时复测、发行 SDK 验收。第 658、660 轮 Windows 弹窗恢复测试在创建渲染器前未读到预期绿色桌面背景，保留失败，不用图像读回替代。

第 700 轮给[桌面采样](../tests/renderer/win32_screen_sample_support.hpp)补了无桌面的单元测试：无 DC、读点无效和真白色分别记录；颜色每通道容差仍为 12。旧日志里的 `255 255 255` 不能区分白色与 `CLR_INVALID` 的低 24 位。第 701、716 轮 Windows 会话锁定，Vulkan 弹窗恢复与 DX12 孤立图像批次的背景采样均明确返回 `CLR_INVALID`，仍在渲染器创建前失败。应在解锁、两处背景点可见的真实桌面重跑；不能算通过，也未观察到渲染器输出错误。

第 731 轮解锁复测：在本地单屏先运行原有两个 Release 程序，再用 `scripts/dev/test.ps1 --profile release` 分别筛选 `tests/renderer vulkan_device_recovery_popup_test` 和 `tests/renderer-dx12 dx12_image_batch_orphan_test`。四次前后均为 WTS 本地解锁、交流供电，退出 0。原采样位置 (568,208)、(72,96) 均为绿色；Vulkan 另核对模拟丢失后的第二代设备、弹窗红色和黑色像素，DX12 核对绿色与蓝色变化。日志 `build/devtools/r5/q1-731/unlocked-*.log` 和对应测试名日志。未改变采样条件，不覆盖锁屏失败或代表真实设备掉线。
