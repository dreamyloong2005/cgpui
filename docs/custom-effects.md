# M2c：自定义矩形 Shader（S1 候选）

[对齐计划](superpowers/plans/2026-12-18-makepad-devtools-alignment.md) · [内置 Shader](shaders.md) · [检查窗](frame-inspector.md) · [参数预览](live-reload.md)

采样图像见 [S2 两遍滤镜](image-filters.md)，自定义顶点与片段函数见 [S3 网格](mesh-passes.md)，GPU 分桶后直接绘制见 [S4 计算管线](compute-passes.md)。把上游结果传给网格再合成到 UI 见 [S5 受控渲染图](render-graph.md)。这些可选包不放宽下文 S1 v1 的资源绑定规则。

## 从 Slang 文件运行

在仓库根目录打开 PowerShell。打包机需要 Python、Slang、DXC 和 SPIR-V Tools；沿用 [Vulkan SDK 工具发现方式](shaders.md)。运行程序只读取预打包字节，不需要运行时 Slang 或 DXC。

```powershell
. ./scripts/dev/mcpp-env.ps1
$pkg = Join-Path $PWD 'build/effects/progress.cgeffect'
python scripts/dev/pack_effect.py examples/component_lab/effects/progress.slang -o $pkg
if ($LASTEXITCODE) { throw "Effect compilation failed" }
& $Mcpp run --release -p examples/component_lab lab_effect -- $pkg
```

拖动滑块或聚焦后按右方向键。与普通 `component_lab` 的两条纯色矩形命令不同，`lab_effect` 使用一条自定义绘制命令，按局部 UV 决定每个像素的颜色。进度条为 100×20 逻辑像素，**洋红色代表不支持时的占位，不是成功**。

[示例源](../examples/component_lab/effects/progress.slang)只提供像素函数：

```hlsl
float4 effect(EffectInput input, EffectParams params) {
    return input.uv.x < saturate(params.v[0].x) ? params.v[1] : params.v[2];
}
```

### 同时打开检查窗和颜色热更新

```powershell
$file = Join-Path $env:TEMP ("progress-" + [guid]::NewGuid() + ".live.json")
Copy-Item ./examples/inspector/progress.live.json -Destination $file
Write-Host "Edit: $file"
& $Mcpp run --release -p examples/inspector lab_inspector -- --effect $pkg --live $file
```

在副本中修改 `parameters.fill`、`parameters.track`、背景或间距。两个窗口共用不可变程序，各自保留滑块值，F5 更新检查窗截图。仅传 `--effect` 不监听文件；仅传 `--live` 仍是普通矩形。**此处热更新的是参数，不是 Shader 源。** 要编辑源并保留最后有效版本，请用 [M3 源码热更新](live-effects.md)。

## 应用接口

```cpp
// 初始化：bytes 是完整 .cgeffect 内容，类型 std::span<const std::byte>。
auto program = cgpui::EffectProgram::load(bytes);
if (!program) return std::unexpected(program.error());
// 持有 *program，在 paint 中复用。每个命令保存独立的参数副本。
cgpui::ShaderParams params;
params.v[0][0] = 0.25f;
params.v[1] = {0, 1, 0, 1};
params.v[2] = {0, 0, 1, 1};
paint.draw_effect({{10, 10}, {100, 20}}, *program, params, {1, 0, 1, 1});
```

- [EffectProgram](../include/cgpui/renderer/effect_program.hpp) 拥有包内阶段，不借用输入缓冲。可参考 [Lab 文件加载](../examples/component_lab/effect_file.cpp)。`Renderer::effect_support()` 表示后端是否实现 S1，不保证任意包能成功创建管线。自定义 Renderer 未实现时可继续编译，默认以原裁剪、变换和透明度画占位矩形；新增虚函数和数据字段要求重新构建 SDK 与消费者。
- [包装层](../scripts/dev/effects/rectangle.slang)提供左上角为原点的 `uv`、逻辑尺寸 `logical_size`、`dpi` 和调用方给定的 `time`（默认零，不自动触发动画）。`ShaderParams` 为 8 组零初始化 float4，共 128 B，进度和两种颜色是本示例的槽位约定。返回线性、非预乘 RGBA，由框架施加组合透明度和目标混合。只接受可信、无自定义资源绑定的效果。M3 起可使用[本地 Slang include](live-effects.md)，打包清单增加依赖哈希。
- [绘制提交](../src/ui/paint_effect.cpp)记录共享程序、参数副本和矩形元数据。[几何规划](../src/renderer/planning/effect_geometry.cpp)复用普通矩形的设备缩放、组合变换与裁剪。每顶点携带参数，在像素阶段不插值；公共输入不占用额外 push constants，代价是每个四边形复制四份参数。这是首版传输方式，不是最终性能承诺。
- [DX12](../src/renderer/dx12/dx12_effect.cpp) 与 [Vulkan](../src/renderer/vulkan/vulkan_custom_effects.cpp)在各自设备上按不可变程序实例懒建管线。首版不按相同文件内容跨实例去重，请勿逐帧加载。效果作为批次边界，含效果的命令不走旧的整帧命令重用。原生管线错误按后端错误传播，不静默改画占位。设备资源释放或 Vulkan 渲染通道退役时清理对应缓存。

## 包格式和验证范围

[打包器](../scripts/dev/pack_effect.py)复用现有编译参数，检查 Slang 反射、`dxc -dumpbin` 和 `spirv-val --target-env vulkan1.1`。所有阶段编译与验证结束后才替换输出。旁置 `.cgeffect.json` 记录源、包装层、程序包及各阶段 SHA-256、编译器与目标参数，供构建核对，运行时无需该文件。

S1、S3、S4、S5 共用[发布步骤](../scripts/dev/shader_publication.py)。同一目标只允许一个打包器进入替换阶段。程序包最后替换；若被 Windows 读者占用，则恢复旧回执，没有旧回执时撤下新回执。两个文件不是一次原子替换，并发读取应核对 `package_sha256`，不匹配就重试。若回滚也失败，工具报错并保留 `.<包文件名>.publishing` 目录，阻止下一次覆盖；确认没有写入者后，用现存程序包摘要核对当前回执和目录内可能存在的 `previous.json`。不能确认时请在新目录重编，不要直接清理保留目录。进程中断或断电不在自动恢复保证内。

二进制以 `CGEF` 和小端 u32 版本 1 开头，随后按 DXIL 顶点、DXIL 像素、SPIR-V 顶点、SPIR-V 像素的顺序各放一条记录：小端 u32 编号（1–4）、字节数、FNV-1a 32 校验值及负载。每段按 4 字节对齐且不超过 1 MiB。[加载器](../src/renderer/effect_program.cpp)检查版本、段序、长度、校验值、容器标识和尾随数据；不负责证明任意原生字节码合法，也没有签名认证或执行沙箱。不要加载不可信来源的包。

### 固定后端与 Metal

默认仍是 v1 双目标。已确定只运行一个后端时，可从同一份可信源直接生成 v2。下列是三个独立命令，任选一条；Windows 需要在 DX12 和 Vulkan 之间回退时请继续使用双目标。

```sh
python -B scripts/dev/pack_effect.py examples/component_lab/effects/progress.slang --target dx12 -o build/effects/dx12.cgeffect
python -B scripts/dev/pack_effect.py examples/component_lab/effects/progress.slang --target vulkan -o build/effects/vulkan.cgeffect
python -B scripts/dev/pack_effect.py examples/component_lab/effects/progress.slang --target metal -o build/effects/metal.cgeffect
```

| 目标 | CGEF v2 目标值 | 顶点 / 片段编号 | 构建机工具 |
| --- | ---: | --- | --- |
| dx12 | 1 | 1 / 2 | Slang、DXC |
| vulkan | 2 | 3 / 4 | Slang、spirv-val |
| metal | 3 | 5 / 6 | Slang 的 Metal 目标 |

- 版本 2 后紧跟一个小端 u32 目标值，只有两条完整记录，不重编号。DXIL 和 SPIR-V 另查阶段与能力，不能把 v1 任意切片当作 v2。缺失后端返回空视图。请在绘制前对实际设备调用 `prepare_effect`；缺目标报 `unsupported_platform`，不会切设备或画占位。即使矩形被完全裁剪，给出非空但错目标的程序也会导致该帧失败。
- [Metal 包装层](../scripts/dev/effects/rectangle_metal.slang)按阶段分开编译。[离线检查](../scripts/dev/effect_metal.py)核对入口、资源、常量布局及生成的绑定。不要在效果及其 include 里引用 `effect_uniforms`、`effect_vertices`、`effect_viewport`、`CGPUI_EFFECT_VERTEX`。产物是无 NUL 的 UTF-8 MSL，补空格至 4 字节倍数，长度、校验和与哈希覆盖填充。它不是 metallib；目标设备仍需通过系统 Metal 编译器建立[两份函数与管线](../src/renderer/metal/metal_custom_effect_pipeline.mm)，不要求安装 Slang。
- [绘制端](../src/renderer/metal/metal_custom_effect_draw.mm)复用同一套逻辑矩形和设备像素几何，按索引展开 6 个位置与 UV，顶点槽 0 / 1 分别为 96 B 顶点和 8 B 视口。片段槽 0 的 160 B 包含 info、覆盖度和 128 B 参数。效果是独立批次。缓存归属设备，不保留过期程序的强引用；预建失败不提交新的热更新版本。
- [原生 Metal 冒烟](macos-validation.md#s1-rectangle-effects-native-results-pending)通过独立的测试 MSL 检查两端槽位、DPI、时间、混合与拒绝错误候选。另跑 [Cocoa 五项回归](frame-inspector.md#progress-原生回归)与[双窗保存](live-effects.md#macos-预览与双窗回归)才覆盖从 Slang 到像素的链路。离线生成源码、容器测试和合成报告均不证明 Metal 编译或像素正确。当前为候选，不冻结 ABI。

### 错目标原生验证

用 `scripts/dev/build.ps1 --release -p tests/renderer`（其他系统用 `bash scripts/dev/build.sh --release -p tests/renderer`）构建，从本次结果取 [lab_effect_target_probe](../tests/renderer/effect_target_probe.cpp) 路径作为下例的 `$probe`。第一个文件必须是当前后端单目标 Progress，第二个文件必须合法且不含当前后端。用上面的示例分别打包。按系统逐条执行，Windows 需要可用的独占桌面测试租约。

```powershell
& $probe dx12 build/effects/dx12.cgeffect build/effects/metal.cgeffect
& $probe vulkan build/effects/vulkan.cgeffect build/effects/dx12.cgeffect
```

```sh
# 独立 Linux 或 macOS，按平台选一条
"$probe" vulkan build/effects/vulkan.cgeffect build/effects/metal.cgeffect
"$probe" metal build/effects/metal.cgeffect build/effects/vulkan.cgeffect
```

核对退出码 0、原生 surface、实际后端、设备及无软件和回退。[序列](../tests/renderer/effect_target_sequence.cpp)要求预建拒绝一次、空裁剪和可见提交各拒绝一次，失败帧保留上次整图，两次失败前、中、后分别采样 25%、50%、75% 来排除旧帧。此程序不进无窗自动测试，不用伪造字节码跑 GPU。

## Windows 复测

先按上文生成 `$pkg`，然后执行：

```powershell
$env:CGPUI_TEST_EFFECT_TOOLS = '1'
python tests/ci/pack_effect_test.py
./scripts/dev/test.ps1 --profile release -p tests/renderer-neutral
./scripts/dev/test.ps1 --profile release -p tests/ui -p tests/architecture effect_submission custom_effect_structure
./scripts/dev/test.ps1 --profile release -p tests/renderer vulkan_frame_
./scripts/dev/test.ps1 --profile release -p tests/renderer -Renderer both renderer_box_shadow_pixel renderer_backdrop_blur_pixel
$old = $env:CGPUI_RENDERER
try {
  foreach ($backend in 'dx12','vulkan') {
    $env:CGPUI_RENDERER = $backend
    & $Mcpp run --release -p tests/devtools lab_effect_probe -- $backend $pkg
    if ($LASTEXITCODE) { throw "Effect probe: $backend" }
    & $Mcpp run --release -p tests/devtools lab_live_probe -- $backend --effect $pkg
    if ($LASTEXITCODE) { throw "Live parameters: $backend" }
  }
} finally { $env:CGPUI_RENDERER = $old }
```

[原生探针](../tests/devtools/native_effect.cpp)同时核对实际后端、成功帧、效果命令和 GPU 提交数。按实际视口转换采样坐标，每通道容差 2/255。进度条局部 (10,10) 应一直为绿，(60,10) 随 25% → 75% 从蓝变绿；另验裁剪、同帧多组参数、平移、半透明、旋转及后画的白色矩形覆盖。[双窗探针](../tests/devtools/native_live.cpp)检查两窗口独立提交、坏参数整批拒绝、恢复与删除。按键来自 TestContext，属于 T2，不是物理输入测试。

## Windows 首批结果

2026-12-19，Windows x64 Release、MSVC 19.44.35230、Slang `2026.1-52-gc8ddf20bb`、Intel(R) Graphics（`software=0`）、缩放 1.5。两后端加载同一份 13,868 B 的包，SHA-256 为 `9dec54d424b5980eb872cf1912d23fa56b507f0ccf6a85a1163240ce2f78a97f`。

| 后端 | 第 2 帧 → 第 3 帧，采样点 (60,10) | 合成与顺序 | H1 双窗 |
|---|---|---|---|
| DX12 | 25% 蓝 → 75% 绿，每帧 4 条效果提交 | 裁剪、平移、90° 旋转、半透明、遮挡通过 | r1 → r1（拒绝 r2）→ r3 → r4 通过 |
| Vulkan | 25% 蓝 → 75% 绿，每帧 4 条效果提交 | 裁剪、平移、90° 旋转、半透明、遮挡通过 | r2 → r2（拒绝 r3）→ r4 → r5 通过 |

版本号是本次记录，不要求从 r1 开始；检查的是坏配置不推进版本，以及修复、删除后两个窗口均呈现对应版本。主窗保持 75% 和焦点，第二窗口保留主题覆盖。破坏包末字节后，`lab_inspector` 返回 2 并报告 `Effect stage checksum mismatch`。[中立测试](../tests/renderer-neutral/effect_program_test.cpp)覆盖包截断和相邻效果的提交边界，[UI 测试](../tests/ui/effect_submission_test.cpp)检查参数快照与占位，[Vulkan 诊断测试](../tests/renderer/vulkan_frame_diagnostic_snapshot_test.cpp)检查绘制顺序和完全裁掉的效果不计为提交。

上述 Windows 批次未验证 DPI=1 的原生像素、Linux、Metal 或真实设备丢失。内置 Shader 的 `--dxil --check` 通过，完整 `--check` 仅报告 8 份内置 Metal 生成物不一致。与仓库记录的 macOS Slang 2026.1 相比，6 份只有版本注释不同，圆角和阴影片段还有正文差异。未覆盖这些产物，也未把 Windows 对照视为 Metal 验收。

2026-12-21 [Progress 原生回归](frame-inspector.md#progress-原生回归)在 Xvfb X11、WSLg Wayland（WSL2，100%，llvmpipe）以及 Win32 DX12 / Vulkan 上补测了 S1 和 H1 + S1。Windows 和 Linux 分别从同一份示例源打包，效果包 SHA-256 都与上述首批一致。四组都验证每帧 4 条效果提交与像素，不代表已验证 Metal。

## 关闭效果的消费者

按[体积对照流程](component-lab-baseline.md#比较两次发布体积)比较 `20261219T013604.669351Z`（M2b）与 `20261219T024314.193513Z`（本次）。两次构建配置一致；下表 ZIP 只有 EXE，不含调试符号、效果包或编译工具。五个程序分别用 DX12、Vulkan 启动通过。

| 消费者 | EXE / 暂存目录 B | 相对 M2b 增量 B | ZIP B |
|---|---:|---:|---:|
| lab_empty | 1,662,464 | +10,240 | 761,237 |
| lab_button | 1,721,344 | +10,240 | 788,078 |
| component_lab | 1,708,032 | +14,336 | 782,704 |
| hello_window | 2,055,168 | +11,264 | 958,559 |
| example_workbench | 1,867,776 | +10,752 | 856,877 |

直接导入 DLL 均未变。本次增量未超过 65,536 B 初始评审线；不消除 M2b 相对 M2a 的 `hello_window` 超限。两次工作区还包含并行布局等改动，未隔离模块归因，不能据此认定已瘦身。

普通 Progress 每后端预热 120 帧后取 1,200 帧。普通分配次数 / 字节数 P50：DX12 为 615 / 203,119 B（相对 M2b 持平 / +608 B），Vulkan 为 550 / 246,177 B（−8 次 / −2,024 B）。稳态字形和图像上传合计均为零；不统计效果顶点上传，也不代表开启效果后的成本。
