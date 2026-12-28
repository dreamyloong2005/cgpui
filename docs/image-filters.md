# S2 · 两遍 GPU 图像滤镜（实验接口）

这是一个可选的、参数可调的三点可分离滤镜。它消费一张只读图像，使用一张中间纹理，最终像普通图片一样参与 UI 排序、裁剪、变换和透明度合成。**不是**对 [S1 效果包](custom-effects.md)开放任意绑定，不接收用户命令列表、回调或外部 GPU 句柄。也不需要创建 [G1 3D 场景](scene3d.md)。

## 接入

应用继续使用本平台渲染器和 UI，在工作区成员的 `[dependencies]` 增加 `cgpui.image-filter = { path = "../../packages/image-filter" }`。引入 [image_filter.hpp](../include/cgpui/renderer/image_filter.hpp) 和 [paint.hpp](../include/cgpui/ui/paint.hpp)。下例假定已有 `Renderer& renderer`、`PaintList& paint`、`Rect bounds`，以及解码后的 `width`、`height`、`rgba`。实际应用在源或权重变化时创建快照，跨帧保留成功的句柄，不要每帧复制输入。

```cpp
auto available = cgpui::ImageFilter::support(renderer.backend_info().backend);
if (!available) {
  // 记录 available.error().message。占位不是 GPU 成功。
  paint.fill_rect(bounds, {0.2F, 0.2F, 0.2F, 1.F});
} else {
  auto filter = cgpui::ImageFilter::create(width, height, rgba, .25F, .125F);
  if (!filter || !paint.draw_filter(bounds, {77}, *filter, cgpui::ImageSamplingMode::linear))
    paint.fill_rect(bounds, {1.F, 0.F, 0.F, 1.F});
}
```

- **输入**：紧密排列、左上原点、直通 Alpha、线性通道 RGBA8 UNORM，每边 1–4,096 像素；无自动色彩配置转换。创建时校验并复制，快照不借用调用方内存。权重必须有限且在 [0, 0.5]；各轴独立，默认均为 0.25。
- **两遍**：[共用 Slang](../src/renderer/vulkan/shaders/filter.slang) 的三点权重为 `[s, 1−2s, s]`。最近邻取样，越界夹到边缘。横向先预乘 Alpha，写入 RGBA8 中间纹理；纵向在预乘域卷积后恢复直通颜色，零 Alpha 避免除零。中间量有 8 位量化误差，即使两权重为 0 也不保证半透明图逐字节不变。最后的 UI 放大使用普通图像的最近邻或直通通道线性插值，不是预乘插值。
- **隔离**：各后端独立分配源、中间和结果三个单层资源；同一遍不能把目标绑定为源。UI 只能采样结果。直接构造 `ImageDraw` 时须设置非零 ID、与源相同的像素宽高、零 stride 和 byte_size；不可同时设 `scene`、[`mesh`](mesh-passes.md)、`compute` 或 `native_pass`。位图和滤镜共用 UI ID 不会共享存储，位图失效也不撤销滤镜。
- **预算**：每帧至多 4 个可见的不同句柄，总计不超过 4,194,304 个源像素。先排除空裁剪，再按句柄去重；不按 ID 或内容猜测相等。超额在普通位图失效或上传前拒绝，不发布读回。`support` 只检查内置后端和程序覆盖，不保证实际设备能完成分配；运行时错误仍通过 `present()` 返回。
- **寿命**：先保留同一快照，再用同尺寸空位换源，不依赖绘制顺序。确认上传完成后，同一快照免重传，但每帧仍执行两遍。空帧、换尺寸、销毁或设备重建会退役不再使用的资源。`renders()` 按提交到队列的滤镜对计数，不等于成功显示或 GPU 计时。专用上传不计入普通位图缓存的上传字节。未开启整帧命令重放。
- **限制**：仅为工作区候选。缺少对应程序或后端未知时 `support` 返回 `unsupported_platform`。Metal 是待原生验证的实现；独立 Linux、正式 SDK 和任意用户滤镜程序均未在此签收。`ImageDraw` 和 `ImagePaint` 布局已变，依赖者须与库一起重编。

## 跨帧换序和换源

[四槽规划](../src/renderer/planning/offscreen_slots_internal.hpp)只移动整套资源和描述符，不修改 UI 顺序。例：上帧 `[A,B]`，本帧 `[C,A]`，三者同尺寸。先为 A 留位置，再把原 B 的纹理给 C，不能先覆盖 A。DX12 排除未提交的槽，Vulkan 在图形栅栏后重排并保留布局，Metal 仅在对应上传完成后跳过暂存。槽位比较使用弱引用，不延长 CPU 快照存活期。

新版[探针](../tests/filters/sequence.cpp)先比较原混合图，再执行 12 帧无读回换序和同尺寸换色。新增 1,120 点，分别检查换色块与相邻未变块；总计应比 28,005 点。下表是**验收条件，不是实测报告**。每阶段累计统计 CPU 暂存的紧密 RGBA 字节，不含行对齐、GPU 总线流量和普通位图。

| 阶段 | 累计暂存次数 | 累计 RGBA 字节 |
|---|---:|---:|
| 1× 首帧、重复、反序 | 2 | 280 |
| 再执行 12 帧无读回 | 2 | 280 |
| 换色，保留相邻块 | 3 | 420 |
| 四张 1×1、重复、裁剪、两次超额拒绝 | 7 | 436 |
| 重画、空帧退役、2× 重画 | 11 | 996 |

[独立排列对照](../tests/filters/slot_order_test.cpp)检查 16 组可用槽位掩码与 517 组不重复请求的组合，每组比较 24 种可能排列。[Metal 缓存用例](../tests/filters/metal_reuse_test.cpp)另查末槽保留、旧提交迟到、尺寸转置和弱引用过期。两者均不需要 GPU。

## Metal 候选路径

[独立 Slang](../src/renderer/metal/shaders/cgpui_filter.slang)用整数像素坐标和边缘夹取，两个轴共用 RGBA8 管线。输入、横向中间和纵向输出为三张不同的私有纹理，只有输出进入普通图像采样。[上传](../src/renderer/metal/metal_filter_targets.mm)由同一队列的 blit 完成，CPU 不直接改写可能仍在读取的纹理。新上传有独立完成标记，失败或未完成时不跳过下一次暂存。Metal 背景模糊按裁剪起点设置 [MPS 源偏移](https://developer.apple.com/documentation/metalperformanceshaders/mpsunaryimagekernel/offset)，另用非周期色块核对两个方向和错误偏移处。

在装有项目所需版本 Slang 的机器上用 `python3 -B scripts/dev/compile_shaders.py --metal --filter --check` 检查两份生成源码；这一步并不验证 Apple 编译器或设备。macOS arm64 原生桌面另跑：

```bash
bash scripts/dev/test.sh --profile release -p tests/filters
bash scripts/dev/test.sh --profile release -p tests/renderer metal_
bash scripts/dev/build.sh --release -p tests/filters -p examples/hello_window -p examples/scene3d
python3 -B scripts/dev/check_filter_probe.py "$bin/tests-filters/lab_filter_probe" --backend metal --surface cocoa
python3 -B scripts/ci/check_scene_shader_payloads.py --platform macos \
  --plain "$bin/hello-window/hello_window" --scene "$bin/example-scene3d/lab_scene3d" \
  --filter "$bin/tests-filters/lab_filter_probe"
```

`bin` 指同一次构建输出。原生探针要求 Cocoa、Metal、设备不变、无软件许可和回退；三程序分包检查只接受单架构 arm64 macOS Mach-O。检查的是完整源码出现次数，不是函数名或 dSYM 字符串；它不能替代像素、实际链接对象和资源退役检查。

## 复测

使用仓库的 mcpp 脚本。`bin` 指本次 Release 输出的 `bin` 目录，不从其他构建复制探针。探针读回窗口渲染结果，不验证物理显示或输入。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/filters -p tests/scene3d -p tests/architecture -p tests/header_cleanliness
./scripts/dev/test.ps1 --profile release -p tests/renderer -p tests/renderer-dx12 filter_recovery
./scripts/dev/build.ps1 --release -p tests/filters -p examples/hello_window -p examples/scene3d
python -B scripts/dev/check_filter_probe.py "$bin/tests-filters/lab_filter_probe.exe" --backend dx12 --surface win32
python -B scripts/dev/check_filter_probe.py "$bin/tests-filters/lab_filter_probe.exe" --backend vulkan --surface win32
python -B scripts/dev/compile_shaders.py --filter --check
python -B scripts/ci/check_scene_shader_payloads.py --platform windows --plain "$bin/hello-window/hello_window.exe" --scene "$bin/example-scene3d/lab_scene3d.exe" --filter "$bin/tests-filters/lab_filter_probe.exe"
```

Linux 用 `bash scripts/dev/build.sh`、`bash scripts/dev/test.sh`，不选 DX12，路径去掉 `.exe`，产物检查用 `--platform linux`。原生硬件不加软件许可。仅在明确验证 WSLg 软件路径时：

```bash
for backend in x11 wayland; do
  CGPUI_LINUX_BACKEND="$backend" VK_LOADER_DRIVERS_DISABLE='*dzn*' \
    python3 -B scripts/dev/check_filter_probe.py "$bin/tests-filters/lab_filter_probe" --surface "$backend" --allow-software || exit 1
done
```

[验证脚本](../scripts/dev/check_filter_probe.py)默认运行 Vulkan，要求安装 Khronos 验证层，启用同步检查并核对加载器确实插入设备层。DX12 和 Metal 不调用 Vulkan 验证层。三个后端都要按顺序核对[完整日志](../scripts/dev/filter_evidence.py)，包括设备、比较点数、换源、拒绝、暂存和三类资源退役。`--surface` 用来核对实际窗口系统，不会替你选择 Linux 桌面后端。超时、后端不匹配、未许可的软件设备和 Vulkan 验证警告或错误均失败。Windows 若桌面被其他测试占用，探针退出 6；macOS 提前终止程序不能跳过检查。直接运行像素程序退出 0 **不足以**判定同步正确。

## 2026-12-22 本地记录

[探针](../tests/filters/sequence.cpp)使用两张不同的 7×5 非对称输入、透明且带隐藏颜色的角点，以及不同横纵权重。对比[独立 CPU 参考](../tests/filters/reference.cpp)在黑白背景上的合成，另验同 ID 位图、裁剪、遮挡、背景模糊、超额拒绝和同尺寸换源。四次 1× 各比 3,361 点，一次 2× 比 13,441 点；RGB 在线性字节域容差 4，合成后 Alpha 必须精确。这里的 1× / 2× 是同一窗口主动更改渲染比例，不是跨屏拖动。

| 路径 | 比较像素 | RGB 最大绝对误差 | 同步验证 | 空帧 / 关闭后三类资源各自累计退役 |
|---|---:|---:|---|---|
| Win32 Intel Graphics DX12 | 26,885 | 1 | 非 Vulkan | 8/8、10/10 |
| Win32 Intel Graphics Vulkan | 26,885 | 1 | 通过 | 8/8、10/10 |
| WSLg X11 llvmpipe | 26,885 | 2 | 通过 | 8/8、10/10 |
| WSLg Wayland llvmpipe | 26,885 | 2 | 通过 | 8/8、10/10 |

四条路径另各跑 12 帧无读回，24 对滤镜提交。同一组尺寸的三帧测试中，DX12 每类纹理由 6 次分配降到 2 次，加入无读回帧后仍为 2 次。只证明分配减少，不推断帧时收益。Windows 另验 [DX12 移除测试设备](../tests/renderer-dx12/dx12_filter_recovery_test.cpp) 和 [Vulkan 提交失败注入](../tests/renderer/vulkan_filter_recovery_test.cpp)，旧 CPU 快照能在新设备重画，失败帧不冒领。这不是物理拔卡测试。

验证层发现两处像素对照看不出的错误。滤镜和旧背景模糊的全屏三角形改用 Vulkan `VertexIndex`，不再依赖未启用的 `DrawParameters`；新增[嵌入程序检查](../tests/ci/shader_features_fixture_test.py)。背景模糊恢复上一段时 `LOAD` 要读取颜色，交换链与离屏通道现在[共用读写依赖](../src/renderer/vulkan/vulkan_ui_color_dependency_internal.hpp)。

## 按需打包

Metal 由 [image-filter 的构建入口](../packages/image-filter/build.mcpp)持有两段 MSL，不放进基础 UI 表。Slang `2026.1-52-gc8ddf20bb` 的顶点 / 片元生成源码（LF，含生成注释）分别为 **632 / 2,512 B**。顶点只需顶点序号，片元绑定 0 号纹理和 0 号常量缓冲，不需要采样器。两份源文件在 Windows 重新生成比对一致，不是 Apple 编译结果或 macOS 安装体积。

[独立生产包](../packages/image-filter/mcpp.toml)持有固定阶段，后端只消费快照。Windows 两段 DXIL（2,912 + 4,868 B）及两段 SPIR-V（664 + 2,936 B）共 11,380 B；Linux 仅后两段 3,600 B。以上是着色器原始字节，不是应用净增。[按完整阶段检查](../scripts/ci/check_scene_shader_payloads.py)在两平台均确认：`hello_window` 两套都没有，`lab_scene3d` 只有 G1，`lab_filter_probe` 只有 S2，各应有阶段恰好一份。普通后端仍有接入代码，不能从这些对照推出零成本。
