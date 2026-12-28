# S3 · 自定义网格图形管线（实验接口）

应用提供 Slang 顶点与片段函数、顶点布局、索引区间和深度/混合状态。框架在单独的 RGBA8 颜色与深度附件上执行绘制，最后把颜色作为 UI 图像合成。与 [G1](scene3d.md) 共用后端附件实现，**不**需要 G1 的场景、模型加载器、光照程序或 [S2](image-filters.md) 滤镜包。这里不是通用引擎、任意命令录制、用户纹理或存储资源绑定。

## 准备程序

在受信的项目目录中写两个函数，完整示例：[tint.slang](../tests/meshes/tint.slang)、[swap.slang](../tests/meshes/swap.slang)。第一套在顶点阶段平移，片段阶段调色；第二套另将 X 镜像并交换红蓝。

```slang
MeshVaryings mesh_vertex(MeshVertex input, MeshParams params) {
    MeshVaryings output;
    output.position = float4(input.position.xy + params.v[0].xy, input.position.z, 1);
    output.color = input.color;
    return output;
}
float4 mesh_fragment(float4 color, MeshParams params) {
    return color * params.v[1];
}
```

[框架入口](../scripts/dev/effects/mesh.slang)接收 `POSITION0: float3`、`COLOR0: float4`，在两个阶段共享 `float4 v[4]`。应用返回 Y 向上、Z 在 [0,w] 的裁剪坐标；包装层处理 Vulkan 正高度视口的 Y 方向。顶点阶段输出的颜色经透视插值传给片段阶段。返回线性直通 RGBA，Alpha 限制在 [0,1]。

打包机需要 Python、Slang、DXC 与 SPIR-V Tools（[工具发现](shaders.md)）。在仓库根目录：

```powershell
$tint = 'build/effects/tint.cgmesh'
$swap = 'build/effects/swap.cgmesh'
python -B scripts/dev/pack_mesh.py tests/meshes/tint.slang -o $tint
python -B scripts/dev/pack_mesh.py tests/meshes/swap.slang -o $swap
```

- [打包器](../scripts/dev/pack_mesh.py)与 [S1](custom-effects.md)共用受限本地 include 快照、双目标编译、分段校验与旁置清单。S3 独立魔数 `CGMP`，不接收 `CGEF`。v1 依次携带 DXIL 顶点、片段与 SPIR-V 1.3 顶点、片段，每段最多 1 MiB。部署时需要所用的 `.cgmesh`，无需编译器或旁置清单。
- 反射检查两个入口、属性、插值接口、常量偏移/步长及额外绑定。仅允许 SPIR-V `Shader` 能力且不接受 `OpExtension`，DXIL 可选 `SFI0` 存在时须为零。当前有意比部分设备保守，双精度、64 位整数、wave 运算和细粒度导数等不在首批契约内。不能仅凭 `spirv-val` 成功推断设备已开启某项特性。
- [加载器](../src/renderer/mesh/mesh_program.cpp)复制包数据，检查版本、顺序、长度、校验、阶段、SPIR-V 入口和能力约束；不重复编译器的完整反射与验证。**必须只加载受信程序**，校验既不是签名，也不是 GPU 沙箱。

## 接入

在工作区应用的 `[dependencies]` 增加 `cgpui.mesh-pass = { path = "../../packages/mesh-pass" }`，保留平台渲染器和 UI 依赖。引入 [mesh_pass.hpp](../include/cgpui/renderer/mesh_pass.hpp) 和 [paint.hpp](../include/cgpui/ui/paint.hpp)。下例在创建或变更内容时运行一次，`bytes` 是 `tint.cgmesh` 的 `std::span<const std::byte>`：

```cpp
cgpui::Result<cgpui::MeshPass::Handle> make_triangle(std::span<const std::byte> bytes) {
  auto program = cgpui::MeshProgram::load(bytes);
  if (!program) return std::unexpected(program.error());
  constexpr float vertices[]{
     0, 1,.25F, 1,0,0,1,
    -1,-1,.25F, 0,1,0,1,
     1,-1,.25F, 0,0,1,1};
  constexpr std::uint32_t indices[]{0,1,2};
  return cgpui::MeshPass::create({
      .width = 256, .height = 256, .program = *program,
      .layout = {28,0,12}, .vertices = vertices, .indices = indices,
      .depth = cgpui::MeshDepth::less, .depth_write = true,
      .blend = cgpui::MeshBlend::opaque,
      .params = {0,0,0,0, 1,1,1,1}});
}
```

绘制时保留同一个成功句柄 `mesh`，不要在每次 paint 中重新加载包：

```cpp
auto support = cgpui::MeshPass::support(renderer.backend_info().backend);
if (!support || !paint.draw_mesh(bounds, {77}, mesh))
  paint.fill_rect(bounds, {1,0,1,1}); // 记录失败；占位不计 GPU 成功
```

- **几何**：单交错浮点流；布局字段是字节步长、位置偏移、颜色偏移。步长 28–256，全部 4 字节对齐，属性不得重叠或越过记录，可重排并填充，例如 `{40,24,4}`。顶点总计 ≤16 MiB，含填充的全部浮点和参数均须有限。`create` 复制传入的所有 span。
- **顺序**：32 位三角形列表；`ranges` 为空时一次绘制全部索引，否则依次执行 ≤256 次索引绘制，共享深度缓冲。起点、长度均按索引数计且须为 3 的倍数，长度非零。存储及实际绘制各 ≤262,144 个三角形，重叠区间重复计费；连未选区间的索引也校验。见[两张交叠网格](../tests/meshes/geometry.cpp)。
- **状态**：深度清为 1；支持 `less`、`less_equal`、`always` 及独立的写入开关。混合为覆盖或直通 `source_over`；颜色只写 RGB，清屏必须不透明，避免 UI 二次混合。半透明不自动排序，是否写深度由应用决定。
- **预算**：每边 1–4,096，按非空裁剪中不同快照计，每帧至多 4 个目标，共 ≤4,194,304 像素。超限在应用普通位图失效/上传前拒绝。直接提交 `ImageDraw` 需要非零 ID、同像素尺寸、零 stride/byte_size，不能同时设 `scene` 或 `filter`。不同来源可在不同命令上共用 ID。
- **寿命**：设备内按活程序、布局、深度和混合状态选择管线。绘制顺序变化时先保留同句柄的已提交颜色，再复用兼容的同尺寸附件；DX12 还要匹配优化清屏色。未成功提交的重绘不能命中缓存。`renders()` 和 `reuses()` 是队列提交统计，不是物理呈现或计时。空帧、设备更换及退出会回收资源。
- **支持**：Windows DX12 / Vulkan、Linux Vulkan 及 macOS Metal 候选；`support` 仅检查平台，不检查当前包或设备，仍需检查 `present()`。可见网格缺少当前后端时返回 `unsupported_platform`，不能用占位或切换设备代替。`ImageDraw`、`ImagePaint` 布局发生变化，依赖者须重编。本次不冻结 ABI，不签收独立 Linux、Metal 或发行 SDK。

## Metal 候选路径

第 805 轮。用同一组可信源直接指定 `--target dx12|vulkan|metal` 生成 CGMP v2，仅运行所选后端的工具。DXIL 和 SPIR-V 仍用标签 1/2 和 3/4。Metal 用 5/6，载荷为独立的 MSL 源，空格补齐到 4 字节并计入校验。默认仍为 v1，没有 Metal；不能把 v1 改标签当作 MSL。加载时验证 UTF-8、阶段及入口，实际管线在目标设备按需创建。第 809 轮的 [S5](render-graph.md#metal-候选路径)另有 CGGM 直编路径；CGMP 不接受它的片段纹理绑定。

[Metal 包装器](../scripts/dev/effects/mesh_metal.slang)按索引和三个以 float 为单位的布局值读交错流，不把紧排 float3 当成 16 字节向量。顶点缓冲 0 为数据，1 为参数，2 为布局；片段缓冲 0 为同一份参数。用户源和 include 不得占用 `mesh_vertices`、`mesh_uniforms`、`mesh_layout` 或 `CGPUI_MESH_VERTEX`。[管线](../src/renderer/metal/metal_mesh_pipeline.mm)按当前可见程序和混合方式复用；深度状态和顶点布局不触发重编。颜色只写 RGB，深度与 G1 共用[附件及清屏规则](../src/renderer/metal/metal_depth.mm)。

[帧准备](../src/renderer/metal/metal_offscreen_frame.mm)在位图失效和上传前完成裁剪、去重、预算和目标核对。错误目标或超限不发布已收集的前缀。[槽位](../src/renderer/metal/metal_mesh_reuse_internal.hpp)与 S2 共用先精确后同尺寸的重排，只有本次写入已成功完成的普通 S3 才能复用颜色；未完成或失败会重绘，迟到的回调不能给新内容授权。空帧清空附件与管线。另有[不依赖 Metal 的缓存测试](../tests/meshes/metal_mesh_reuse_test.cpp)。

下例前三个包可在装有 Slang 和 SPIR-V Tools 的构建机准备，传递包及清单到原生 macOS arm64 核验。无需为打包运行 Apple 工具；这不代表 Apple 编译成功。

```bash
set -euo pipefail
dir=build/effects/s3
for name in tint swap; do
  python3 -B scripts/dev/pack_mesh.py "tests/meshes/$name.slang" --target metal -o "$dir/$name.cgmesh"
done
python3 -B scripts/dev/pack_mesh.py tests/meshes/tint.slang --target vulkan -o "$dir/wrong.cgmesh"

# 原生 macOS；bin 指向同一次 Release 构建的 bin 目录
bash scripts/dev/test.sh --profile release -p tests/meshes -p tests/filters -p tests/architecture
bash scripts/dev/build.sh --release -p tests/meshes -p tests/filters -p examples/hello_window -p examples/scene3d
probe="$bin/tests-meshes/lab_mesh_probe"
python3 -B scripts/dev/check_mesh_probe.py "$probe" "$dir/tint.cgmesh" "$dir/swap.cgmesh" \
  --backend metal --surface cocoa --wrong-target "$dir/wrong.cgmesh" 2>&1 | tee "$dir/mesh-metal.log"
python3 -B scripts/dev/check_mesh_metal.py "$dir/mesh-metal.log"
python3 -B scripts/ci/check_scene_shader_payloads.py --platform macos \
  --plain "$bin/hello-window/hello_window" --plain "$probe" --scene "$bin/example-scene3d/lab_scene3d" \
  --filter "$bin/tests-filters/lab_filter_probe" --mesh-program "$dir/tint.cgmesh" --mesh-program "$dir/swap.cgmesh"
```

Metal 探针强制要求错目标包，不允许软件或恢复开关。[日志核对](../scripts/dev/check_mesh_metal.py)要求 Cocoa 硬件、无回退、12 帧无读回、两次预算拒绝及一次错目标拒绝，恢复换序后 4 次渲染、64 次复用；9×9,520 + 38,080 = **123,760** 个像素，RGB 线性字节差 ≤4、Alpha 精确，颜色与深度各退役 4/4 再到 8/8。必须同时保留原生退出码、设备信息和完整日志。Mach-O 检查两套外部顶点和片段源码没有嵌进四个程序；不证明链接图或发行体积。以上是验收条件，不是 macOS 通过记录。

## 复测与证据

使用上述两包，`$out` 为本次 mcpp Release 包含 `build.ninja` 与 `bin` 的目录。检查链接输入时应先完成同批四目标构建，避免用之后测试生成的其他图。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/meshes -p tests/filters -p tests/scene3d -p tests/renderer-neutral -p tests/architecture -p tests/header_cleanliness
./scripts/dev/build.ps1 --release -p tests/meshes -p tests/filters -p examples/hello_window -p examples/scene3d
python -B scripts/ci/check_offscreen_consumers.py --platform windows $out $tint $swap
$probe = "$out/bin/tests-meshes/lab_mesh_probe.exe"
python -B scripts/dev/check_mesh_probe.py $probe $tint $swap --backend dx12 --surface win32
python -B scripts/dev/check_mesh_probe.py $probe $tint $swap --surface win32
& $probe dx12 $tint $swap --recovery
& $probe vulkan $tint $swap --recovery
```

第 806 轮，[统一入口](../scripts/dev/check_mesh_probe.py)默认仍是 Vulkan，要求验证层实际插入，开启同步检查。Metal 设置 `MTL_DEBUG_LAYER=1`，这不是验证层实际运行的独立证明。DX12 和 Vulkan 也可附加 `--wrong-target` 指向单独打包的另一目标。所有模式都核对退出码和[整组日志顺序](../scripts/dev/mesh_evidence.py)，不能用成功尾行或拼接日志代替。Windows 桌面已占用时原生程序退出 6；`--recovery` 是独立入口，不混入正常序列。

Linux 使用 `bash scripts/dev/build.sh` 和 `bash scripts/dev/test.sh`，不选 DX12，去掉 `.exe`，产物检查用 `--platform linux`。仅对允许的软件路径使用以下参数：

```bash
for backend in x11 wayland; do
  CGPUI_LINUX_BACKEND="$backend" VK_LOADER_DRIVERS_DISABLE='*dzn*' \
    python3 -B scripts/dev/check_mesh_probe.py "$out/bin/tests-meshes/lab_mesh_probe" "$tint" "$swap" --surface "$backend" --allow-software || exit 1
done
```

2026-12-22，[窗口探针](../tests/meshes/sequence.cpp)在 Win32 Intel Graphics DX12、Vulkan 和 Arch WSL2 / WSLg X11、Wayland llvmpipe 各通过 12 种排列。两套程序、近远顺序、等深、禁止写深度、混合、重排布局、参数、同 ID 位图、裁剪及手动 1×/2× 缩放均与[独立覆盖公式](../tests/meshes/comparison.cpp)核对。每条路径 8×9,520 + 38,080 = **114,240** 个像素，最大线性字节误差 1，Alpha 须完全一致。12 个无读回帧另有 48 次复用。颜色与深度附件空帧后各退役 4/4，关闭后各累计 8/8。三条 Vulkan 路径均由[脚本](../scripts/dev/check_mesh_probe.py)核对设备验证层已插入并启用同步检查。

[Windows 恢复](../tests/meshes/recovery.cpp)仅移除测试进程的 DX12 设备，Vulkan 在设备空闲后模拟 submit 丢失。各在同适配器从代际 1 恢复到 2，中断不计提交，移动后再复用的读回与基线逐字节相同。以上均不等于任意驱动故障、物理显示、真实多屏或真人输入。

## 按需打包

固定后端的应用可从双目标 v1 生成[单目标 v2](shader-targets.md)。要支持应用内切换或后端回退时保留 v1。

[链接与完整阶段检查](../scripts/ci/check_offscreen_consumers.py)核对 Windows PE 和 Linux ELF：`hello_window` 不带 G1/S2/S3 生产包，`lab_scene3d` 仅带 G1 场景，`lab_filter_probe` 仅带 S2，`lab_mesh_probe` 仅带 S3 的两个生产对象。四者都不内嵌两个用户包中的任何完整阶段。本次 `tint.cgmesh` 9,684 B、`swap.cgmesh` 9,768 B，均含两目标；按应用实际使用的包计入分发。此结果不代表普通后端接入成本为零，也不是 EXE 净增、正式归档或性能对照。
