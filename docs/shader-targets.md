# B3 · 按后端分发 Shader 程序

如果应用会切换后端，或需要从 DX12 回退到 Vulkan，保留双目标 v1。固定后端时，[S1 矩形](custom-effects.md#固定后端与-metal)从源文件用 `pack_effect.py --target` 直接生成 v2；不接受用裁剪器切片。下文裁剪器只处理 [S3 网格](mesh-passes.md)、[S4 计算](compute-passes.md)和 [S5 渲染图](render-graph.md)的**外置文件**，不改默认打包命令，也不从一次运行推断哪些效果可删。

[资源清单](resource-manifest.md)同时识别 `.cgeffect`，目标与字节要一致。S1、[S3](mesh-passes.md#metal-候选路径)、[S5](render-graph.md#metal-候选路径) 的 v2 允许目标 3（Metal），核验 5/6 两条 MSL 的 UTF-8、头和入口。S5 片段还须有唯一的纹理 0 和读取标记；S3 禁止纹理绑定，两者都不用采样器。[S4](compute-passes.md#metal-候选路径) 用 7/8/9，另核对内核名与包头组宽。清单不启动编译器。MSL 必须从源直编，不能从 v1 切出。DXIL 与 SPIR-V 的清单验证只检查外层容器，不能代替运行时对具体阶段与能力的检查。

## 生成与检查

先按以上三个文档离线编译可信的 v1 程序。下面用已有的 `build/effects` 输入，输出到新位置。对同一个目录重复运行会因文件已存在而失败。

```powershell
$names = 'tint.cgmesh','bars.cgcompute','copy.cggraph','swap.cggraph'
foreach ($name in $names) {
  python -B scripts/dev/trim_shader_package.py "build/effects/$name" --target vulkan -o "build/shipping/vulkan/$name"
  if ($LASTEXITCODE) { throw "裁剪失败：$name" }
}
```

- [裁剪器](../scripts/dev/trim_shader_package.py)从同一份有长度上限的输入读取所有阶段，包括将被删除的后端，检查顺序、校验和、DXBC 长度或 SPIR-V 1.3 文件头。只接受 v1 和相同扩展名的新路径。完整写入临时文件后再独占发布，不覆盖既有文件。每次输出一条 JSON，含包版本、后端、源和结果字节数与 SHA-256、保留的阶段摘要，以及 S4 组宽。
- [资源清单](resource-manifest.md)的 `path` 和 `source` 任一以这三个扩展名结尾（忽略大小写）就检查格式；两者声明不同格式则拒绝。对存在的文件，在**同一次读取**中校验包和计算摘要。即使声明为 `any`、仅本地盘点，也要求文件含清单指定的后端。Metal 不接受裁剪器的输出，只接受从源直编的对应 v2 程序。缺失的可选项仍是未观测状态，不据声明或固定哈希推断可运行。更换文件须同步更新既有长度和摘要。
- v2 沿用 `CGMP`、`CGCP`、`CGGM` 魔数。小端 32 位版本为 2；仅 CGCP 在版本之后保留组宽。随后是一个 32 位目标值：1 为 DXIL，2 为 SPIR-V。只保留该目标的完整阶段记录，不改变记录标签、长度、校验和或程序字节。例：S4 Vulkan 仍用 4、5、6，不能从 1 重新编号。附加第二目标、缺阶段、错标签、错组宽、坏校验或尾部数据均拒绝。
- [加载器](../src/renderer/shader_package.cpp)使用原入口和阶段检查，缺失后端的访问器返回空 span。单目标加载成功不代表可以在任意设备提交。可见的网格和计算在帧准备时核对实际后端，缺少程序返回 `unsupported_platform`，不切换设备；S5 也检查隐式依赖。只读容器检查不能替代离线反射、程序信任、授权或设备验证。

### 离线检查的读取上限

[外置包](../scripts/ci/offscreen_packages.py)和[阶段复用试验的构建回执](../scripts/ci/shader_trial_inputs.py)共用[分块读取器](../scripts/ci/offscreen_reader.py)。第一段最多 4 KiB，读满后每次最多 64 KiB。短读不是文件结束，继续到空读或原上限加一个字节；保留超限、尾字节、阶段大小、校验和、目标与回执校验。只打开一次，不按后缀为每个文件预留整个上限。返回的包快照与解析出的阶段仍占内存，64 KiB 是单次读请求上限，不是整个验证器内存上限。

运行 `python -B tests/ci/metal_envelope_fixture_test.py` 验证小包、大阶段、分片流、尾字节和超限回执。这里改的是离线工具的分配，不改 CGEF / CGMP / CGCP / CGGM 字节布局，不改变 GPU 执行、应用二进制或安装包体积。

## 复验与体积

固定后端使用对应 v2 文件，按 [S5 原生复验步骤](render-graph.md#复验)运行。也可分别对 S3、S4 单独重跑。反例：使用正确的最终网格，仅将一个隐式上游替换为另一后端的程序。下例在 Windows DX12 上使用仅能在 Vulkan 执行的 S4：

```powershell
$env:CGPUI_RENDERER = 'dx12'
$d = 'build/shipping/dx12'
& $probe dx12 build/shipping/vulkan/bars.cgcompute "$d/tint.cgmesh" "$d/copy.cggraph" "$d/swap.cggraph" --reject-target
```

2026-12-23，第 605、608、612、613 轮。用相同的 7 个 v1 文件各生成两种 v2。四包为示例的 tint、bars、copy 与 swap 网格；七包再加 S3 swap、S4 count 和 weighted。按实际使用选择，避免把 7 个当成单个应用的必需文件。单位为 B。

| 样本 | v1 双目标 | v2 仅 DX12 | v2 仅 Vulkan |
| --- | ---: | ---: | ---: |
| S5 探针四包 | 44,084 | 33,824 | 10,328 |
| 四包 ZIP | 20,005 | 16,105 | 4,270 |
| 全部七包 | 83,236 | 63,204 | 20,156 |
| 七包 ZIP | 36,637 | 29,321 | 7,947 |

仅对本地测试资源盘点，未授权发布。ZIP 仅含对应文件，不含程序、清单或编译器。按文件名排序，保留样本名前的构建批号 `532-` / `552-` / `578-`，ZIP 时间固定为 1980-01-01，DEFLATE 9，逐个解压比对。两个 v2 一起分发是 **83,360 B**，比 v1 多 124 B；裁剪只对单后端有利。未对重复的阶段做跨包去重。

**与程序大小分账。** 同批 S5 改动之后，以新增 v2 支持前后的本地 Release 空窗比较，Windows PE 从 2,603,008 到 2,604,032 B，Linux ELF 从 10,165,272 到 10,169,368 B。空窗没有链接图录制包或携带这些用户 Shader，但后端检查等仍有成本。文件增量包含链接布局变化，不能归因到单个函数；外置资源的节省不是 EXE 缩小，也不代表正式安装包净收益。

Win32 Intel DX12 / Vulkan 与 WSLg llvmpipe X11 / Wayland 均运行 S3、S4 的单目标探针及 S5 的单、双目标探针。后三条 Vulkan 路径核对验证层和同步诊断。每条路径另将 S3、S4、S5 上游逐一换错，[验证](../tests/render_graph/target_rejection.cpp)全裁剪不消耗、可见时拒绝、提交计数不变、既有位图仍可绘制。Windows 双后端另验受控设备重建。不是独立 Linux、macOS、正式签名包或物理显示验收。

第 614、615 轮用 [S5 复验](render-graph.md#复验)中的六个测试成员，Windows 和 Arch WSL2 各 452 项通过，包含[按目标装载及 v1 回归](../tests/render_graph/graph_target_test.cpp)。第 617 轮 Windows 运行以下命令，346 项通过（包括需真实工具链的 6 项），不将这些夹具算作设备样本：

```powershell
$env:CGPUI_TEST_EFFECT_TOOLS = '1'
python -B -m unittest discover -s tests/ci -p "*_fixture_test.py" -v
```

## 跨包阶段复用试验

第 806 轮，**不改变分发格式**。用第 532、552、578 轮原包与第 612 轮单目标文件复算。按程序名排序，固定 1980 时间、DEFLATE 9，Python 3.12.11 / zlib 1.3.1。基线逐个压缩原包。控制组在每个成员开头增加试验标识、阶段数及每段一字节的来源编号，仍全量写入。试验组使用相同开销，能复用时保留原标签、长度和校验值，只引用先前程序的同标签载荷。三组都从内存 ZIP 逐项还原并与原包逐字节比较；完整程序仍须在消费前恢复。

| 输入 | 目标 | 原包合计 B | 重复载荷 B | 允许复用 B | 基线 ZIP B | 控制 ZIP B | 试验 ZIP B | 比基线少 B |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| S3 两包 | 双 | 19,452 | 0 | 0 | 8,443 | 8,456 | 8,456 | −13 |
| S3 两包 | DX12 | 15,152 | 0 | 0 | 6,823 | 6,835 | 6,835 | −12 |
| S3 两包 | Vulkan | 4,332 | 0 | 0 | 1,844 | 1,858 | 1,858 | −14 |
| S5 四包 | 双 | 44,084 | 3,812 | 3,812 | 20,005 | 20,032 | 18,722 | 1,283 |
| S5 四包 | DX12 | 33,824 | 3,188 | 3,188 | 16,105 | 16,129 | 14,993 | 1,112 |
| S5 四包 | Vulkan | 10,328 | 624 | 624 | 4,270 | 4,299 | 4,135 | 135 |
| 七包 | 双 | 83,236 | 16,484 | 3,812 | 36,637 | 36,681 | 35,371 | 1,266 |
| 七包 | DX12 | 63,204 | 13,076 | 3,188 | 29,321 | 29,366 | 28,230 | 1,091 |
| 七包 | Vulkan | 20,156 | 3,408 | 624 | 7,947 | 7,998 | 7,834 | 113 |

**只有 S5 copy 与 swap 的顶点阶段满足复用条件。** 比较完整程序阶段字节，同时要求魔数、版本、目标及阶段、编译器、该目标的有序选项、包装器摘要、计算组宽相同。七包中另有 12,672 B 虽然相同，但来自不同计算组宽与编译选项，不共享。S3 两包没有复用收益。先按后端选择，保留原可独立加载的程序文件；这些数字不含解压器、索引维护、许可或签名成本，不是安装目录、EXE、GPU 缓存或正式 SDK 的收益。

[只读入口](../scripts/ci/shader_stage_trial.py)接受 1–32 个 v1 原包和相邻编译回执，所选程序合计不超过 16 MiB。单目标另给保留同名文件的目录。[核验](../scripts/ci/shader_trial_inputs.py)要求原包及各阶段摘要与回执一致，v2 阶段和组宽与 v1 相同；回执属于受信输入，不能替代对工具链来源的核实。[内存试验](../scripts/ci/shader_trial_zip.py)不写出试验归档，也不能接收外部试验归档。只有报告写到标准输出。

```powershell
$base = 'build/devtools/r5'
$files = '532-tint.cgmesh','552-bars.cgcompute','578-copy.cggraph','578-swap.cggraph'
$inputs = $files | ForEach-Object { Join-Path $base $_ }
python -B scripts/ci/shader_stage_trial.py @inputs
foreach ($target in 'dx12','vulkan') {
  python -B scripts/ci/shader_stage_trial.py --target $target --trimmed "$base/trim-612/$target" @inputs
  if ($LASTEXITCODE) { throw "复用核对失败：$target" }
}
```

### 从源直编的四组对照

第 811 轮，Windows 上的 Slang 2026.1-52-gc8ddf20bb。每列使用相同源输入，分别生成默认 v1、DX12 / Vulkan / Metal v2。七包为 `tint.cgmesh`、`swap.cgmesh`、`count.cgcompute`、`weighted.cgcompute`、`bars.cgcompute`、`graph-copy.cggraph`、`graph-swap.cggraph`。第八个文件是 `progress.cgeffect`。名称不带历史批号，因此 ZIP 不能直接与第 806 轮比较。下表只含外置程序，单位 B，格式为原始合计 / ZIP；每组 ZIP 单独构建，不包含回执或编译器。

| 输入 | 默认双目标 | DX12 | Vulkan | Metal |
| --- | ---: | ---: | ---: | ---: |
| S1 Progress | 13,868 / 6,149 | 11,044 / 5,121 | 2,840 / 1,146 | 3,144 / 1,055 |
| S3–S5 七包 | 83,236 / 36,605 | 63,204 / 29,289 | 20,156 / 7,915 | 22,236 / 7,017 |
| 八包 | 97,104 / 42,732 | 74,248 / 34,388 | 22,996 / 9,039 | 25,380 / 8,050 |

Metal 直接使用 v2 和相邻回执，不传 `--trimmed`。[逐阶段核对](../scripts/ci/shader_trial_metal.py)目标 3、入口、标签、编译选项和组宽；只把字节与约束都相同的阶段列为可复用。七包重复 3,960 B，排除跨组宽的 2,052 B，只有两个 CGGM 的顶点阶段 1,908 B 可复用。基线 ZIP 7,017 B、带索引未复用 7,066 B、复用 6,704 B，较基线少 313 B。三者都还原再逐字节比对。S1 不参与阶段复用。MSL 是文本，压缩后较小不能说明设备编译、更快启动或正式安装包收益。

```powershell
$files = Get-ChildItem -Path "$metal/*" -File -Include *.cgmesh,*.cgcompute,*.cggraph |
    Sort-Object Name | ForEach-Object FullName
if ($files.Count -ne 7) { throw '需要同版的七个 Metal 程序及其回执' }
python -B scripts/ci/shader_stage_trial.py --target metal @files
```
