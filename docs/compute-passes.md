# S4 · GPU 分桶计算与 UI 显示（实验接口）

给一组 `uint32_t`，让 GPU 计算直方图或加权和，再由片段程序把桶画成 UI 图像。应用实现两个 Slang 函数，不管理队列、显存或屏障。这里不提供任意资源绑定、CPU 结果下载、跨任务共享或通用命令录制。

## 编写与打包

[柱状图](../tests/compute/bars.slang)使用输入值作为桶编号。每个合法值给对应桶加一，超出桶数的值由框架丢弃。参数 `user.x` 是满高所需的计数。

```slang
uint2 compute_item(uint value, uint index, ComputeParams p) {
    return uint2(value, 1);
}
float4 display_bin(uint bin, uint value, uint2 pixel, ComputeParams p) {
    float ratio = saturate(float(value) / float(max(p.user.x, 1u)));
    uint rows = uint(ratio * float(p.height));
    return pixel.y >= p.height - rows ? float4(0, 1, 0, 1) : float4(0, 0, 0, 1);
}
```

[框架入口](../scripts/dev/effects/compute.slang)先排除尾组多出的线程。每个输入只能提交一对 `(桶号, 增量)`，有效桶按无符号 32 位原子加，溢出按模 2³² 回绕。显示阶段按 `floor(pixel.x * output_count / width)` 选择桶，左上角是 (0,0)。常量依次为输入数、桶数、宽、高、四个自定义无符号整数，共 32 B。另见[移位计数](../tests/compute/count.slang)与[加权和](../tests/compute/weighted.slang)，后两者把每个桶拆成 32 行黑白位，便于精确核对而非观察柱高。

打包机需要 [Slang、DXC 与 SPIR-V Tools](shaders.md)。在仓库根目录：

```powershell
$count = 'build/effects/count.cgcompute'
$weighted = 'build/effects/weighted.cgcompute'
$bars = 'build/effects/bars.cgcompute'
python -B scripts/dev/pack_compute.py tests/compute/count.slang --group-size 64 -o $count
python -B scripts/dev/pack_compute.py tests/compute/weighted.slang --group-size 32 -o $weighted
python -B scripts/dev/pack_compute.py tests/compute/bars.slang --group-size 128 -o $bars
```

- [打包器](../scripts/dev/pack_compute.py)复用 S1 的本地 include 快照、编译和旁置清单。[反射与产物检查](../scripts/dev/compute_contract.py)限制入口、常量偏移、结构化缓冲区读写、目标能力和线程组。不要直接引用包装层的存储对象。
- `CGCP` v1 保存组宽及 DXIL、SPIR-V 1.3 各一组计算、顶点、片段程序，每段 ≤1 MiB。部署应用需要所用的包，不需要编译器或 JSON 清单。[加载器](../src/renderer/compute/compute_program.cpp)校验分段和阶段，并交叉核对 DXIL PSV0、SPIR-V LocalSize 与包头，复制到不可变程序对象。
- **只使用可信代码和产物。** 反射和校验和不能证明任意着色器安全，不是签名或沙箱；运行时不重新执行编译器的完整验证。不能互换 S1、S3 和 S4 包。

## C++ 接入

在应用的 `[dependencies]` 增加 `cgpui.compute = { path = "../../packages/compute" }`，保留 UI 和对应平台渲染器。下面的 `bytes` 来自上面的 `bars.cgcompute`。

```cpp
#include "cgpui/renderer/compute_pass.hpp"
#include "cgpui/ui/paint.hpp"

cgpui::Result<cgpui::ComputePass::Handle> make_chart(std::span<const std::byte> bytes) {
  auto program = cgpui::ComputeProgram::load(bytes);
  if (!program) return std::unexpected(program.error());
  constexpr std::uint32_t input[]{0,1,1,2,2,2,3,3,3,3,99};
  return cgpui::ComputePass::create({.width = 256, .height = 96, .program = *program,
      .input = input, .output_count = 4, .user = {4}});
}
```

画面得到四根高度为 1/4、1/2、3/4、满高的柱。保留成功返回的句柄 `chart`，不要在 paint 中反复编译或复制同一输入：

```cpp
if (!cgpui::ComputePass::support(renderer.backend_info().backend) ||
    !paint.draw_compute(bounds, {77}, chart, cgpui::ImageSamplingMode::nearest))
  paint.fill_rect(bounds, {1,0,1,1});
```

`support` 只报告平台路径，`draw_compute` 只表示命令被接受。仍要处理呈现时的限额和设备错误，不会默默改用 CPU。Windows 支持 DX12 和 Vulkan，Linux 使用 Vulkan；macOS 有 [Metal 候选路径](#metal-候选路径)，必须使用 Metal 专包。Vulkan 还要求所选图形队列能执行计算、设备满足工作组、缓冲区和目标上限。

| 范围 | 硬限制 |
| --- | --- |
| 一份[快照](../include/cgpui/renderer/compute_pass.hpp) | 复制 1–1,048,576 个输入；1–4,096 个桶且不超过像素宽；宽高各 1–4,096，面积 ≤4,194,304。 |
| 一次调度 | 组宽 32、64 或 128，Y/Z 均为 1；向上取整后 ≤16,384 组。组宽 32 时最多 524,288 个输入。 |
| 每帧 S4 | 剔除空裁剪并按快照句柄去重后 ≤4 份，共 ≤1,048,576 个输入、≤4,194,304 个输出像素。超限整帧拒绝，不应用这批位图失效或上传。 |

## 写入、读取和复用

- [DX12](../src/renderer/dx12/dx12_compute_record.cpp)从上传缓冲区尾部复制零值，转为 UAV 做原子累加，再转为像素阶段 SRV。结果颜色从可读转为渲染目标，清为透明黑、画全屏三角形后恢复可读。
- [Vulkan](../src/renderer/vulkan/vulkan_compute_recording.cpp)使用同一队列，填零后建立传输写到计算读写的屏障，再同时使填零和计算写入对片段读取可见。空桶也能读到本帧的零。绑定 1 和 2 指向同一缓冲区，分别仅供计算写和片段读。
- 只有 RGBA8 结果进入普通 UI 合成。共享图像 ID 不会与普通位图共享存储；同帧换 ID 重画同一句柄仍只调度一次。直接构造 `ImageDraw` 时，像素尺寸须与快照一致，stride、byte_size 为零，不得混入 scene、filter 或 mesh。
- 每次调度重新清零和计算。相同句柄能复用上传，等规格不同句柄复用分配但替换输入。`dispatches()` 是已提交的调度计数，不是完成、上屏或画面复用次数。没有可见工作时释放缓存，设备重建后从 CPU 快照重新准备。

## Metal 候选路径

第 807 轮。固定后端可从同一个 Slang 源加 `--target dx12|vulkan|metal` 直编 CGCP v2。组宽仍在包头偏移 8，目标在偏移 12。计算、顶点、片段记录按目标分别用 1/2/3、4/5/6、7/8/9。Metal 记录为 UTF-8 MSL，末尾用空格补齐到四字节，计入长度和校验和；不能从双目标 v1 裁出。默认命令仍生成 v1。加载 Metal 包时复用程序对象原有的三个槽，DXIL 和 SPIR-V 访问器均返回空。

[Metal 包装器](../scripts/dev/effects/compute_metal.slang)与 DX12/Vulkan 使用相同的 32 B 参数。计算阶段缓冲 0/1/2 对应输入、原子累加桶和参数；顶点阶段无缓冲；片段阶段 0/1 对应同一批桶和参数。不要在用户源及 include 中占用 `input_values`、`sums`、`results`、`compute_uniforms`、`CGPUI_COMPUTE_STAGE`、`CGPUI_GROUP_SIZE` 或 `compute_main_数字`。[打包器](../scripts/dev/compute_metal.py)核对反射组宽、参数、读写方向和 MSL 绑定，再将内核导出为 `compute_main_32`、`compute_main_64` 或 `compute_main_128`。Metal 在调度时指定组宽，加载器和[设备管线](../src/renderer/metal/metal_compute_pipeline.mm)都按包头找同名入口。

[帧准备](../src/renderer/metal/metal_offscreen_frame.mm)先检查所有可见任务（包括 [S5](render-graph.md#metal-候选路径) 的隐式输入）的目标、设备上限和预算，再动缓存及位图。整槽重排先保留相同快照，再按宽、高、输入数和桶数复用分配，不能只比较像素面积。[私有输入](../src/renderer/metal/metal_compute_targets.mm)由队列写入；只有已完成的同一快照能省去暂存，迟到的回调不替新内容确认。每次都清零桶，结束 blit 编码器，执行[分桶和全屏显示](../src/renderer/metal/metal_compute_record.mm)，最后在同一命令缓冲内由网格或 UI 采样 RGBA8。采用跟踪资源，不从 CPU 改写在途缓冲，也不下载桶。空帧清缓存。[可移植槽位测试](../tests/compute/metal_compute_reuse_test.cpp)不向 GPU 提交模拟程序。

下例先在安装 Slang 和 SPIR-V Tools 的构建机准备四包，再在原生 Apple Silicon Mac 运行。保留程序、回执、退出码和完整日志。`bin` 指向同一次 Release 构建的 bin 目录。

```bash
set -euo pipefail
dir=build/effects/s4
for spec in count:64 weighted:32 bars:128; do
  name=${spec%:*}
  python3 -B scripts/dev/pack_compute.py "tests/compute/$name.slang" --group-size "${spec#*:}" \
    --target metal -o "$dir/$name.cgcompute"
done
python3 -B scripts/dev/pack_compute.py tests/compute/count.slang --group-size 64 \
  --target vulkan -o "$dir/wrong.cgcompute"

bash scripts/dev/test.sh --profile release -p tests/compute -p tests/meshes -p tests/architecture
bash scripts/dev/build.sh --release -p tests/compute -p tests/meshes -p tests/filters -p examples/hello_window -p examples/scene3d
probe="$bin/tests-compute/lab_compute_probe"
python3 -B scripts/dev/check_compute_probe.py "$probe" "$dir/count.cgcompute" \
  "$dir/weighted.cgcompute" "$dir/bars.cgcompute" --backend metal --surface cocoa \
  --wrong-target "$dir/wrong.cgcompute" 2>&1 | tee "$dir/compute-metal.log"
python3 -B scripts/ci/check_scene_shader_payloads.py --platform macos \
  --plain "$bin/hello-window/hello_window" --plain "$bin/tests-meshes/lab_mesh_probe" --plain "$probe" \
  --scene "$bin/example-scene3d/lab_scene3d" --filter "$bin/tests-filters/lab_filter_probe" \
  --compute-program "$dir/count.cgcompute" --compute-program "$dir/weighted.cgcompute" --compute-program "$dir/bars.cgcompute"
```

[检查器](../scripts/dev/compute_evidence.py)要求 Cocoa 硬件、无回退、设备代次一致、三组预算拒绝、12 帧不读回及完整退役。Metal 必须另验错目标：带有效前缀的可见错误不提交、不失效同 ID 位图，保留像素和诊断。完全裁掉错误任务再换序，四个原任务各调度第 17 次且不重传。计 **137,088** 点（10×9,792 + 39,168），线性字节差 ≤1；累计输入仍为 17 次、4,213,472 B。Windows 和 Linux 也可用缺少所选后端的包加 `--wrong-target`；不加时仍为 127,296 点。Windows 桌面互斥不可用返回 6，不算设备成功。Mach-O 只查指定程序内没有外置 MSL，并核对 G1、S2 固定阶段；不等于链接图或发行归档。上述是验收要求，不是 Apple 设备通过记录。

Metal 另有[异步完成核对](../tests/compute/completion.cpp)。每个含调度的命令缓冲只登记一个独立回调；退出时集中等待，必须正好 23 批、89 次调度成功，含 12 个无读回帧的 48 次调度。拒绝帧和空帧不能计入。任何缺失、失败或重复完成都不通过。此核对仅在探针开启，不能把一般应用的 `dispatches()` 当作完成次数。

## 复验

`$out` 是这次 mcpp Release 输出中含 `build.ninja` 与 `bin` 的目录。`$tint`、`$swap` 由 [S3 打包步骤](mesh-passes.md#准备程序)生成，只用于下面的分包检查。先完成同一批消费者构建及检查，再执行可能替换构建图的其他命令。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/compute -p tests/architecture -p tests/header_cleanliness
./scripts/dev/build.ps1 --release -p tests/compute -p tests/meshes -p tests/filters -p examples/hello_window -p examples/scene3d
python -B scripts/ci/check_offscreen_consumers.py --platform windows $out $tint $swap --compute $count --compute $weighted --compute $bars
$probe = "$out/bin/tests-compute/lab_compute_probe.exe"
python -B scripts/dev/check_compute_probe.py $probe $count $weighted $bars --backend dx12 --surface win32
python -B scripts/dev/check_compute_probe.py $probe $count $weighted $bars
& $probe dx12 $count $weighted $bars --recovery
& $probe vulkan $count $weighted $bars --recovery
```

Linux 用 `bash scripts/dev/test.sh`、`bash scripts/dev/build.sh`，产物检查用 `--platform linux`。以下命令仅用于允许软件设备的开发环境，硬件验证去掉 `--allow-software` 并按实际驱动配置运行：

```bash
for backend in x11 wayland; do
  CGPUI_LINUX_BACKEND="$backend" VK_LOADER_DRIVERS_DISABLE='*dzn*' \
    python3 -B scripts/dev/check_compute_probe.py "$out/bin/tests-compute/lab_compute_probe" \
        "$count" "$weighted" "$bars" --allow-software || exit 1
done
```

## 本机结果

2026-12-22 第 568、572 轮。四条路径均运行同一批包和[校验序列](../tests/compute/sequence.cpp)。计数与加权和按每桶 32 位核对，柱状图按实际高度和颜色核对；[独立 CPU 参考](../tests/compute/comparison.cpp)还覆盖尾组、空桶、越界桶、溢出、33 列映射到 17 桶、同 ID 位图、重复绘制、裁剪和 1×/2× 缩放。

| 窗口和设备 | 后端 | 每条路径的像素对照 | 最大线性字节误差 |
| --- | --- | ---: | ---: |
| Win32，Intel Graphics 硬件 | DX12、Vulkan | 127,296 | 0 |
| Arch WSL2 / WSLg，llvmpipe 软件设备 | Vulkan X11、Wayland | 127,296 | 0 |

- 9 次 144×68、1 次 288×136。单次最大输入核对了 1,048,576 项、16,384 组。额外的第五份任务、像素超限、输入超限分别被拒绝，上一份像素和位图仍有效。三条 Vulkan 路径由[检查器](../scripts/dev/check_compute_probe.py)核实验证层和同步诊断。
- 同规格切程序和换输入时，输入、桶、结果各只分配 4 份。连续 12 个不读回的重排帧提交 48 次调度，未重新写入输入。全序列 CPU 写入输入载荷共 17 次、4,213,472 B；不含清零、结果读写和设备传输开销。空帧后三类各退役 5/5，关闭后各累计 9/9。不是性能提速或驱动内存占用结论。
- [Windows 恢复](../tests/compute/recovery.cpp)：先在 Vulkan 同设备替换输入后模拟图像获取超时，核对未提交快照可释放、原输入重画逐位正确。另在 DX12 移除测试进程设备、Vulkan 模拟提交丢失，两者均在同一适配器代际 1→2，未提交帧不计数，换位再还原与基线逐字节一致。
- 不代替原生 Linux 硬件、Metal、实际驱动故障、物理显示或物理输入验收。P0 还须分开测量完整提交和结果消费，不用抓帧时间推算性能。

## 按需打包

固定后端可另生成[单目标 v2](shader-targets.md)，保留同一组宽、计算和显示阶段。缺少当前后端时，在帧准备阶段拒绝可见调度。

[链接图和阶段检查](../scripts/ci/check_offscreen_consumers.py)覆盖 Win32 PE 与 Linux ELF。只有 `lab_compute_probe` 链入 `compute` 的两个生产对象；空窗、G1 场景、S2 滤镜、S3 网格均未链接。五个消费者均不嵌入 S4 的计算或片段程序。全屏顶点程序与 S2 逐字节相同，只允许滤镜消费者保留原有的对应阶段（Windows 双目标、Linux 仅 SPIR-V）。

本次外置包 count、weighted、bars 分别为 14,668、14,716、15,140 B，均包含双目标。按实际使用计入分发成本。分包检查不表示后端接入零成本，也不等价于正式 SDK 或同功能应用的体积净增。
