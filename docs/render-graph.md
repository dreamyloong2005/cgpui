# S5 · 受控渲染图（实验接口）

让 [S4 分桶](compute-passes.md)先生成柱状图，再让网格读取这张图、调色，最后由 UI 合成。应用只声明输入、输出和绘制命令，框架负责依赖排序、附件、屏障和回收。**传给网格的是上游的 RGBA8 图像，不是计算缓冲区**。不开放原生命令列表、任意绑定、队列所有权或跨帧反馈。

需要在框架提供的离屏目标上直接使用 DX12、Vulkan 或 Metal 候选入口时，另见 [S6 原生录制](native-passes.md)。这个接口不是 S5 的图节点。

## 准备程序

与 [S3 网格](mesh-passes.md)相比，顶点函数和 64 B 的 `MeshParams` 不变。片段函数多一个参数 `source`。下面是 [copy.slang](../tests/render_graph/copy.slang)；[swap.slang](../tests/render_graph/swap.slang) 将最后一行的 `source` 换成 `source.bgra`，即交换红蓝通道。

```slang
MeshVaryings mesh_vertex(MeshVertex input, MeshParams params) {
    MeshVaryings output;
    output.position = float4(input.position, 1);
    output.color = input.color;
    return output;
}
float4 mesh_fragment(float4 color, float4 source, MeshParams params) {
    return source * color * params.v[0];
}
```

[包装层](../scripts/dev/effects/graph_mesh.slang)按当前目标的像素坐标执行 `graph_source.Load(int3(uint2(input.position.xy), 0))`。上游与目标必须同宽同高，读取第 0 级对应像素，不用采样器，也不随网格顶点移动纹理坐标。DX12 仅像素阶段可读 `t0, space0`；Vulkan 仅片段阶段可读 set 0、binding 0 的 `VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE`。用户代码只接收颜色，不直接访问 `graph_source`。输出仍按 S3 处理：直通 Alpha 限制在 [0,1]，按所选模式写 RGB，目标保持不透明。

在仓库根目录用 [Slang、DXC 和 SPIR-V Tools](shaders.md) 离线打包：

```powershell
$copyGraph = 'build/effects/copy.cggraph'
$swapGraph = 'build/effects/swap.cggraph'
python -B scripts/dev/pack_graph_mesh.py tests/render_graph/copy.slang -o $copyGraph
python -B scripts/dev/pack_graph_mesh.py tests/render_graph/swap.slang -o $swapGraph
```

- [打包器](../scripts/dev/pack_graph_mesh.py)复用 S3 的顶点、阶段接口和常量布局检查，另查只读 `Texture2D<float4>` 的类型、槽位与阶段用途、DXIL PSV0 资源表和 SPIR-V 图像读取。仅允许保守的设备特性集合。源文件及受限的本地 include 取同一份快照。
- `.cggraph` **只保存一套采样网格程序，不保存图、输入数据或几何**。`CGGM` v1 依次含 DXIL 顶点/片段、SPIR-V 1.3 顶点/片段，每段 ≤1 MiB。用 `RenderGraph::load_mesh` 加载；普通 `MeshProgram::load` 接收的是 `CGMP`，两者不能互换。
- **仅使用可信源码和可信包。** [运行时加载器](../src/renderer/mesh/mesh_program.cpp)复制并检查包结构、校验和与阶段，不重跑离线工具的完整验证。校验和不是签名，反射和资源限制也不是 GPU 沙箱。部署需要实际用到的包，不需要编译器和旁置 JSON。

## C++ 接入

在工作区应用的 `[dependencies]` 增加 `cgpui.render-graph = { path = "../../packages/render-graph" }`，保留 UI 和平台渲染器。[图包](../packages/render-graph/mcpp.toml)依赖 `mesh-pass`；本例另加 `cgpui.compute = { path = "../../packages/compute" }`。使用 [S2 滤镜](image-filters.md)时再加 `cgpui.image-filter`。完整组合见[探针依赖](../tests/render_graph/mcpp.toml)。

下面的 `bars` 是 [S4 接入示例](compute-passes.md#c-接入)得到的计算快照，`bytes` 是 `copy.cggraph`。顶点覆盖整个目标；`params.v[0]` 只把绿色减半。示例先声明网格消费者，再声明计算生产者，执行顺序则相反。

```cpp
#include "cgpui/renderer/compute_pass.hpp"
#include "cgpui/renderer/render_graph.hpp"
#include "cgpui/ui/paint.hpp"

cgpui::Result<cgpui::MeshPass::Handle> dim_bars(
    cgpui::ComputePass::Handle bars, std::span<const std::byte> bytes) {
  using namespace cgpui;
  auto program = RenderGraph::load_mesh(bytes);
  if (!program) return std::unexpected(program.error());
  RenderGraph graph;
  auto src = graph.image(), dst = graph.image();
  if (!src) return std::unexpected(src.error());
  if (!dst) return std::unexpected(dst.error());
  auto mesh = graph.declare_pass({*dst, *src});
  if (!mesh) return std::unexpected(mesh.error());
  auto compute = graph.declare_pass({*src});
  if (!compute) return std::unexpected(compute.error());
  if (auto ok = compute->dispatch(*src, bars); !ok) return std::unexpected(ok.error());

  constexpr float vertices[]{
      -1,-1,.5F, 1,1,1,1,   1,-1,.5F, 1,1,1,1,
       1, 1,.5F, 1,1,1,1,  -1, 1,.5F, 1,1,1,1};
  constexpr std::uint32_t indices[]{0,1,2, 0,2,3};
  MeshDescriptor desc{.width = bars->width, .height = bars->height, .program = *program,
      .vertices = vertices, .indices = indices, .clear = {0,0,0,1}, .params = {1,.5F,1,1}};
  if (auto ok = mesh->draw(*dst, *src, desc); !ok) return std::unexpected(ok.error());
  return graph.compile(*dst);
}
```

在内容发生变化时构建图，保存成功返回的 `MeshPass::Handle`，不要每次 paint 都重新加载包。绘制时只提交最终网格即可，不用为隐藏的生产者额外发出 UI 绘制：

```cpp
const auto backend = renderer.backend_info().backend;
if (!cgpui::ComputePass::support(backend) || !cgpui::MeshPass::support(backend) ||
    !paint.draw_mesh(bounds, {77}, mesh, cgpui::ImageSamplingMode::nearest))
  paint.fill_rect(bounds, {1,0,1,1});
```

`nearest` 只控制 UI 对最终图像的采样。Windows 可选 DX12 或 Vulkan，Linux 使用 Vulkan；macOS 有 [Metal 候选路径](#metal-候选路径)，需要专用包。支持查询只检查平台，仍须处理 `present()` 的设备能力、分配或预算错误。占位矩形不代表图执行成功。

## 声明、编译和寿命

[RenderGraph](../include/cgpui/renderer/render_graph.hpp) 是单线程录制器。`image()` 创建本轮的逻辑名称，不分配 GPU 纹理。`declare_pass` 指定读写关系，随后[编码器](../src/renderer/graph/graph_encoder.cpp)上的一条命令必须与声明完全一致。

| 声明 | 命令 | 结果 |
| --- | --- | --- |
| `{out}` | `dispatch(out, compute)` | S4 的可视化结果 |
| `{out}` | `filter(out, filter)` | S2 两遍滤镜的最终颜色，不含中间图 |
| `{out}` | `draw(out, standalone)` | 普通 S3 快照，不能传入另一张图的采样网格 |
| `{out, in}` | `draw(out, in, desc)` | S5 网格读取一个同尺寸的上游结果；可继续供其他网格读取 |

- **名称与访问**：每轮 ≤8 个图像名。每个输出只能声明一个写入者、录一条命令；禁止读写同一个目标、遗漏或更换已声明的输入、写入未声明的目标、使用过期或属于其他图的名称。可让多个网格读同一结果，不支持一个网格读多个输入。
- **导出与次序**：`compile(out)` 或 `compile(outputs)` 接收 1–4 个不重复的网格输出；可同时导出中间网格，返回顺序与请求一致。不能直接导出滤镜或计算结果。[依赖检查](../src/renderer/graph/graph_order.cpp)拒绝环、缺命令、尺寸不一致和任一未被导出链引用的图像。共享节点只遍历一次。
- **预算**：图编译按可达图像名计数；每帧还会合并直接绘制、其他图和隐式依赖，剔除空裁剪后按快照句柄去重。网格（S3 和 S5 合计）、滤镜、计算三类各 ≤4 个目标、各合计 ≤4,194,304 像素；计算输入合计 ≤1,048,576 项。单个快照还受原有几何、工作组等限制。即使图能单独编译，合并绘制时仍可能超限。
- **寿命**：录制采样网格时复制顶点、索引、绘制区间和参数；生产者使用不可变快照。[成功编译](../src/renderer/graph/render_graph.cpp)后图自动重置，旧名和编码器过期；手动 `reset()` 或销毁也会使其过期。编译校验失败不消耗录制，可补齐缺失的命令后再试，无法修正的声明则重置重录。导出的句柄保有自身依赖，录制器销毁后仍可使用。

## 提交与复用

[DX12](../src/renderer/dx12/dx12_offscreen_frame.cpp) 和 [Vulkan](../src/renderer/vulkan/vulkan_pass_plan.cpp) 从可见网格追溯依赖，先准备滤镜与计算结果，再按生产者在前的顺序绘制网格，最后按原 UI 顺序合成。共享输入不因导出顺序、重复绘制、相同位图 ID 或不同缓存槽位而重复执行。

- [DX12 的采样网格](../src/renderer/dx12/dx12_mesh_record.cpp)绑定上游颜色的 SRV，渲染目标写完后转回像素着色器可读状态。[Vulkan](../src/renderer/vulkan/vulkan_mesh_samples.cpp)刷新本帧的图像描述符，只能绑定更早的网格或相应的滤镜、计算输出；颜色写到片段读的外部依赖与只读布局保证后续读取。
- 相同的普通 S3 快照可以复用已提交颜色；S5 采样网格可复用附件，**不能沿用上一帧的像素**。S4 仍逐帧清零和计算。`compile` 本身不提交 GPU 工作；`dispatches()`、`renders()` 和 `reuses()` 统计已提交工作，不等于呈现成功或物理出光。

## Metal 候选路径

第 809 轮。固定后端可在原命令加 `--target dx12|vulkan|metal` 直编 CGGM v2，目标号分别为 1/2/3，顶点和片段标签分别为 1/2、3/4、5/6。默认仍是 DXIL + SPIR-V 的 v1。[Metal 包装器](../scripts/dev/effects/graph_mesh_metal.slang)沿用 S3 的顶点布局和参数缓冲；片段除了缓冲 0 还要在纹理 0 读取同尺寸 RGBA8，不设采样器。[打包器](../scripts/dev/graph_mesh_metal.py)核对反射和生成的读取坐标、mip 与绑定。加载器只核对外层与入口、纹理和读取标记，不能证明任意 MSL 安全。

第 811 轮，Slang 2026.1-52-gc8ddf20bb 即使在 `mesh_fragment` 忽略上游时也保留包装器的读取和 `used=1`。因此还要检查生成的 MSL：接受直接返回该读取，或将它作为第二实参传入生成的辅助函数，并在该函数体内找到对应形参的引用。注释、同名前缀和其他函数里的引用不算。[回归测试](../tests/ci/graph_mesh_target_fixture_test.py)要求失败时保留原包和回执。这是当前编译器输出形状的检查，不证明任意程序的结果一定依赖采样值。

[帧计划](../src/renderer/metal/metal_pass_plan.cpp)把同一快照的显式绘制、隐式输入和多次导出合并。[录制入口](../src/renderer/metal/metal_offscreen_frame.mm)先检查所有可见依赖的目标、预算和计算限制，再准备网格管线，最后在同一条命令缓冲内依次编码计算、滤镜、网格和 UI。使用受 Metal 跟踪的资源，不做 CPU 中转。采样网格只能读本帧相应生产者的输出；[上游网格必须排在当前槽之前](../src/renderer/metal/metal_graph_input_internal.hpp)，禁止同纹理读写。只有普通 S3 能用已完成的颜色跳过绘制。未提交帧不登记计算完成回调。

**复验要求，尚非原生结果。** 在有 Slang 和 SPIR-V Tools 的构建机从同一版源生成四个 Metal 包和三个 Vulkan 反例，再将程序和回执一并交给原生 Apple Silicon Mac。使用未占用的输出目录，保留命令、退出码和日志。

~~~bash
set -euo pipefail
d=build/effects/s5
for target in metal vulkan; do
  python3 -B scripts/dev/pack_compute.py tests/compute/bars.slang --group-size 128 --target "$target" -o "$d/$target/bars.cgcompute"
  python3 -B scripts/dev/pack_mesh.py tests/meshes/tint.slang --target "$target" -o "$d/$target/tint.cgmesh"
  python3 -B scripts/dev/pack_graph_mesh.py tests/render_graph/copy.slang --target "$target" -o "$d/$target/copy.cggraph"
done
python3 -B scripts/dev/pack_graph_mesh.py tests/render_graph/swap.slang --target metal -o "$d/metal/swap.cggraph"
~~~

在 Mac 上先跑[不依赖 Slang 的像素用例](macos-validation.md#s5-independent-graph-test-native-results-pending)，再用以下命令。令 `bin` 指向这次 Release 构建的 bin 目录；四次探针必须各自启动新进程。

~~~bash
set -euo pipefail
bash scripts/dev/test.sh --profile release -p tests/render_graph -p tests/architecture
bash scripts/dev/build.sh --release -p tests/render_graph -p tests/compute -p tests/meshes -p tests/filters -p examples/hello_window -p examples/scene3d
probe="$bin/tests-render-graph/lab_graph_probe"
d=build/effects/s5
bars="$d/metal/bars.cgcompute"; tint="$d/metal/tint.cgmesh"
copy="$d/metal/copy.cggraph"; swap="$d/metal/swap.cggraph"
graph() {
  python3 -B scripts/dev/check_graph_probe.py "$probe" "$@" --backend metal --surface cocoa
}
graph "$bars" "$tint" "$copy" "$swap" 2>&1 | tee "$d/normal.log"
graph "$bars" "$d/vulkan/tint.cgmesh" "$copy" "$swap" --reject-target S3 2>&1 | tee "$d/reject-s3.log"
graph "$d/vulkan/bars.cgcompute" "$tint" "$copy" "$swap" --reject-target S4 2>&1 | tee "$d/reject-s4.log"
graph "$bars" "$tint" "$d/vulkan/copy.cggraph" "$swap" --reject-target S5 2>&1 | tee "$d/reject-s5.log"
python3 -B scripts/ci/check_scene_shader_payloads.py --platform macos \
  --scene "$bin/example-scene3d/lab_scene3d" --plain "$bin/hello-window/hello_window" \
  --plain "$bin/tests-meshes/lab_mesh_probe" --plain "$bin/tests-compute/lab_compute_probe" \
  --filter "$bin/tests-filters/lab_filter_probe" --filter "$probe" \
  --mesh-program "$tint" --compute-program "$bars" --graph-program "$copy" --graph-program "$swap"
~~~

[检查器](../scripts/dev/graph_evidence.py)要求 Cocoa 硬件、不回退、同代设备、107,712 个像素对照、两类预算拒绝、4 次输入暂存（2,064 B）、两次退役检查和 20 个成功完成的计算批次，其中 12 帧不读回。每个反例只换一个隐式上游：完全裁剪时不执行，可见时整帧拒绝，不消耗同 ID 位图失效，不产生分配或计算完成事件。六个 Mach-O 中图探针和滤镜探针都应保留 S2 固定阶段，任何消费者都不能嵌入四个外置程序的完整 MSL。此检查不取代链接图、正式 SDK 或物理输入验收。

图像诊断保留完整计划，实际提交扣除完全裁掉的图像及对应批次。混合用例应从计划 8 张、4 批变为实际 6 张、3 批；四张图全部裁掉时只提交清屏。只统计 UI 图像，不把隐藏依赖另算成绘制。

## 复验

先按 [S3](mesh-passes.md#准备程序) 和 [S4](compute-passes.md#编写与打包) 生成 `$tint`、`$swap`、`$count`、`$weighted`、`$bars`，再生成上面的两份 S5 包。图探针实际只用 bars（128 线程）、tint、copyGraph、swapGraph；其余供同批消费者检查。`$out` 指向本次 mcpp Release 的 `build.ninja` 和 `bin` 所在目录。切换构建成员前先检查链接图。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/architecture -p tests/header_cleanliness -p tests/filters -p tests/meshes -p tests/compute -p tests/render_graph
./scripts/dev/build.ps1 --release -p tests/render_graph -p tests/compute -p tests/meshes -p tests/filters -p examples/hello_window -p examples/scene3d
python -B scripts/ci/check_offscreen_consumers.py --platform windows $out $tint $swap --compute $count --compute $weighted --compute $bars --graph $copyGraph --graph $swapGraph
$probe = "$out/bin/tests-render-graph/lab_graph_probe.exe"
$env:CGPUI_RENDERER = 'dx12'
& $probe dx12 $bars $tint $copyGraph $swapGraph
python -B scripts/dev/check_graph_probe.py $probe $bars $tint $copyGraph $swapGraph
& $probe dx12 $bars $tint $copyGraph $swapGraph --recovery
& $probe vulkan $bars $tint $copyGraph $swapGraph --recovery
```

Linux 改用 `bash scripts/dev/test.sh`、`bash scripts/dev/build.sh` 和 `--platform linux`。下例仅用于允许软件设备的 WSLg 环境，使用对应的 Linux 路径变量；硬件复验应去掉 `--allow-software` 并按实际驱动配置选择设备。`--recovery` 仅用于独立的 Windows 测试进程。

```bash
for backend in x11 wayland; do
  CGPUI_LINUX_BACKEND="$backend" VK_LOADER_DRIVERS_DISABLE='*dzn*' \
    python3 -B scripts/dev/check_graph_probe.py "$out/bin/tests-render-graph/lab_graph_probe" \
      "$bars" "$tint" "$copyGraph" "$swapGraph" --allow-software || exit 1
done
```

## 本机结果与测量边界

2026-12-22，第 585 轮 Windows、第 587 轮 Arch WSL2 / WSLg。[探针](../tests/render_graph/sequence.cpp)核对了两组[逆序录制和分支共享](../tests/render_graph/cases.cpp)：129 项输入的最后一项独占尾组，滤镜处理阶跃边缘与孤立脉冲，另有普通网格供采样网格读取。[独立 CPU 参考](../tests/render_graph/comparison.cpp)覆盖中间结果量化、红蓝互换、重排、裁剪、同 ID 位图和 1×/2× 手动缩放。

| 窗口 / 设备 | 后端 | 每条路径的对照点数 | 最大线性字节误差 |
| --- | --- | ---: | ---: |
| Win32 / Intel(R) Graphics 硬件 | DX12、Vulkan | 107,712 | 0 |
| WSLg / llvmpipe 软件设备 | Vulkan X11、Wayland | 107,712 | 0 |

- 每条路径 7 × 9,792 + 39,168 = **107,712** 点。允许 RGB 线性字节误差 ≤2，Alpha 必须相同。三条 Vulkan 路径由[检查器](../scripts/dev/check_graph_probe.py)启用同步检查并核对 Khronos 设备验证层、后端、窗口和诊断。
- 增加可见网格、增加计算输入分别触发一次合并预算拒绝；空裁剪不计。拒绝时不计提交，不消费同批位图失效，保留上次像素。另有 12 帧不读回，提交 12 次调度、36 次采样网格绘制，普通网格复用 12 次。
- 空帧后，网格颜色/深度各退役 4/4，滤镜源/中间/输出各 2/2，计算输入/累加/输出各 1/1。缩放后再绘制并关闭窗口，各角色累计分别为 8/8、3/3、2/2。计数针对被观察到的资源，不等于驱动内存占用。
- [Windows 恢复](../tests/render_graph/recovery.cpp)：DX12 移除测试进程的设备，Vulkan 模拟提交时设备丢失。均在同一适配器从代际 1 重建到 2，中断帧不计提交，切换组合后恢复原图与基线逐字节一致。Vulkan 另在同设备替换输入后模拟获取超时，重画旧图验证没有误用新输入。
- 第 586、588 轮上述六个测试成员在 Windows 和 Arch WSL2 各通过 450 项，含[访问约束](../tests/render_graph/graph_contract_test.cpp)、[排序与预算](../tests/render_graph/graph_order_test.cpp)和[寿命](../tests/render_graph/graph_lifetime_test.cpp)。这些结果不代替独立 Linux 硬件、Metal、真实驱动故障、异 DPI 双屏拖放/拔屏或物理输入至屏幕出光验证。

上述为正确性和资源计数，不是性能提升。[P0 对照](superpowers/plans/2026-12-18-makepad-performance-size.md)应使用相同数据和结果，分开进行抓帧核验与无读回计时，覆盖输入上传、计算、同步、网格读取和 UI 合成，不用单个 kernel 时间推算整帧收益。

## 按需打包

只部署一个后端时，可以把 S3、S4、S5 的可信双目标包[裁剪为单目标 v2](shader-targets.md)。导出的网格与全部可见上游都必须包含当前后端，不能只检查最终图像。

[分包检查](../scripts/ci/check_offscreen_consumers.py)在本轮 Windows PE、Linux ELF 各核对 6 个消费者。只有 `lab_graph_probe` 链入 `render-graph` 的 3 个生产对象，另含 `mesh-pass`、`compute`、`image-filter` 各 2 个，不含 `scene-pass`。空窗、G1 场景及单独的 S2/S3/S4 探针均未链接图包。

两份 S5 包的顶点阶段字节相同，片段阶段不同；六个消费者都未嵌入任一完整 S5 阶段。S4 全屏顶点程序与 S2 固定阶段相同，仅两个使用 S2 的消费者按平台保留固定副本（Windows 双目标、Linux 仅 SPIR-V）。本轮 `copy.cggraph` 9,612 B、`swap.cggraph` 9,648 B，均含双目标；部署时按实际使用另计。这是显式链接输入和完整阶段字节检查，不证明后端接入零成本、同功能应用的体积净增或正式 SDK 已验收。
