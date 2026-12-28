# 3D 视口：交叉网格与本地模型

[组件计划 C9](superpowers/plans/2026-12-18-makepad-components.md#c9--3d-视图scene3d) · [示例](../examples/scene3d/) · [着色器](shaders.md)

若已有外部引擎，只需合成其同设备 RGBA8 结果，参见独立的 [S6 外部图像与 Dock 示例](external-images.md)。普通 SceneView 不依赖外部提供器。

```powershell
./scripts/dev/build.ps1 --release -j 2 -p examples/scene3d -p tests/scene3d
mcpp run --release -p examples/scene3d lab_scene3d
```

蓝色立方体和橙色板在正面相交。按 Home 切到正视，左半边板被立方体挡住，右半边板挡住立方体；按 R 交换绘制顺序，两侧遮挡关系应保持不变。拖动或方向键旋转，滚轮缩放，单击拾取最近物体，双击或 Home 复位。M 打开菜单，V 调整透明度，C 裁掉右半边，I 改变视口大小。示例不依赖模型、网络或运行时着色器编译工具。

## 键盘浏览模型

3D 视图获得焦点后，按 **N / Shift+N** 按当前模型的网格顺序向后 / 向前循环，**Esc** 清除选择。旋转中按 Esc 优先取消拖动并恢复相机，松开鼠标前也能继续用方向键旋转。**PgUp / PgDn** 等比缩放，每四步将相机距离减半 / 加倍，距离限制为 0.25–100。Home 复位。示例中按 R 逆转两个网格的提交顺序后，选择清空，第一次 N 改选橙色板。

**浏览模型和单击拾取的范围不同**：按键可以选到被遮挡、视口之外或被宿主裁剪的网格；单击仍只沿指针射线取最近命中，命中后可用按键接续。两者共享一个选中索引，对外仍返回业务 ID。稳定的场景节点报告 ID、序号、总数和快捷键，不为每个三角形或网格创建节点。[键盘控制](../src/scene3d/controls.cpp)每次移动只更新索引，不扫描几何、不重建场景快照。相机变化仍会创建复用几何的新快照。

[视口测试](../tests/scene3d/keyboard_test.cpp)覆盖稀疏 ID、眼后物体、裁剪、焦点和预编辑、200% 布局和绘制命令；[Studio 组合测试](../tests/studio/groups_test.cpp)在地图和 3D 之间切换焦点，检查相同按键只改变当前面板。TestApp 中快照未变不代表硬件已经完成一次复用。

## 接入

应用依赖 `cgpui.scene3d`，包含 [view.hpp](../include/cgpui/scene3d/view.hpp)。在 UI 线程保存一个有独立图像 ID 的 `cgpui::scene3d::SceneView`，用 `set_meshes` 提供网格。每个网格需要唯一非零对象 ID、世界坐标、单位法线、RGB 及网格内的局部三角形索引。

网格较大时可在后台用 [PreparedModel::create](../include/cgpui/scene3d/model.hpp) 校验、合并几何并生成图集，再在 UI 线程调用 `set_model`。多个视口可共享同一个只读模型，各自独立设置相机和宽高比。成功替换清除旧选择，非法更新保留原场景和选择。

1. 在 render 传入逻辑矩形、窗口缩放给 `layout`；返回 true 才调用 `append_elements`。将事件交给 `handle_event`，菜单等覆盖层应先处理自己的事件和命中区域。
2. 在 paint 调用 `paint(list)`。变换、裁剪、透明度、顺序与普通图像相同。额外裁剪如果还要禁止交互，宿主需要像[示例](../examples/scene3d/scene.cpp)那样屏蔽对应命中区域。原始 `pick` 的输入是未额外变换的窗口坐标，按射线与三角形求交，不从显存下载深度。
3. 代码更换网格或相机后由宿主请求一次重绘；交互本身会请求重绘。选择、菜单和淡化不改变场景快照。相机以弧度绕原点转动，默认距离 4，垂直视场角 45°，近远裁剪面 0.05、200。

## G1 限制与资源寿命

只需要低层绘制时依赖 `cgpui.scene-pass`，使用 [ScenePass::create](../include/cgpui/renderer/scene_pass.hpp) 和 `PaintList::draw_scene`。这是固定的不透明双面通道，不接收任意 GPU 指令。矩阵按行排列，裁剪空间 Y 向上，Z 在 [0, w]，深度清为 1，比较为严格小于。等深处取先绘制的片元。顶点为位置、法线、RGB（各 float3）、UV（float2）和纹理编号（uint32），共 48 B；索引为 uint32。坐标或矩阵元素绝对值至多 1e8，法线长度平方与 1 相差至多 0.005，颜色和 UV 分量在 [0, 1]，背景不透明。

### 贴图与图集

- 用 [SceneTexture::create](../include/cgpui/renderer/scene_texture.hpp) 提供从顶行开始、紧密排列的 RGBA8 数据，alpha 必须全为 255。`SceneVertex::texture` 为 0 表示纯色，1 起对应 `Mesh::textures` 中的局部槽位；直接创建 pass 时对应传入的纹理表。同一三角形三个顶点必须使用同一槽位。UV 原点在左上角。
- `PreparedModel` 按句柄身份合并跨网格的同一张图。每场景最多 16 张源图、每边最多 2,048 像素、合计最多 4,194,304 像素。纯色用 1×1 白图；只有一张贴图且无纯色顶点时直接用原图。其他情况[合成图集](../src/renderer/scene/atlas.cpp)：保留白色行、每张图四边各复制 1 像素防止串色，重映射 UV。图集每边不超过 4,096，面积不超过 8,388,608 像素；加边后无法排下也会拒绝。
- [片元着色器](../src/renderer/vulkan/shaders/scene.slang)用透视校正 UV 做双线性夹边采样，将 RGB 与经漫反射光照的顶点颜色相乘。不做 sRGB 转换、mipmap 或透明混合。改相机可重用同一图集；换源即使尺寸不变也须上传新像素。`texture_uploads()` 只计该快照已提交的材质图集上传，白色占位图和普通 UI 图片不计入。
- [DX12](../src/renderer/dx12/dx12_scene_atlas.cpp) 在上一帧 GPU 工作结束、DIRECT 命令列表重置后，先保留本帧所有视口仍会用到的图集，再把已提交过、同尺寸的空闲纹理及 SRV 分配给新来源。首次绘制时从采样状态转入拷贝，再转回采样。同一帧多个相机共享同一来源时只上传一次。未成功发布的槽位在下次录制时丢弃。Vulkan 的图集随目标管理，支持同目标同尺寸换源时重用存储；不要假定不同目标间也共享上传。

### 几何与离屏目标

- 每份几何上限为 262,144 顶点、786,432 索引，包括输入向量保留的容量。`with_camera` 共享只读几何，不表示所有后端都常驻网格。DX12 在需要重绘时使用帧上传区。
- 物理尺寸取逻辑尺寸乘 DPI 后向上取整，每边 1–4096。同一帧至多 8 个不同的场景目标、合计 16,777,216 像素。相同快照和尺寸共用一个目标；完全裁掉的请求不消耗名额。图像 ID 不决定缓存命中，和普通位图相同也不会串图。超预算拒绝整帧，应减少目标数或分辨率后用新帧重试。
- DX12 使用 RGBA8 / D32，颜色从可采样状态转为渲染目标后再转回。Vulkan 使用 RGBA8 和 D32 或 D16，子通道依赖确保后续片元可读，上一帧栅栏完成后复用资源。Metal 实现为同队列的私有颜色及 Depth32Float 附件，提交时保留在途资源；异步错误使缓存失效。Metal 尚待原生验证。
- 命令保留快照，缓存以弱引用匹配。窗口、设备代次、快照或像素尺寸变化时不假定旧图有效。旧尺寸、未使用目标及失效设备的附件退役。静态画面不挂动画计时器，其他 UI 重绘时仍可复用。只在显式探针抓帧时读回图像。`renders()` / `reuses()` 按后端提交的目标计数，不是窗口 present 或屏幕扫描计数。

## 验证

```powershell
./scripts/dev/test.ps1 --profile release -p tests/scene3d -p tests/async
./scripts/dev/test.ps1 --profile release -p tests/renderer -p tests/renderer-dx12 scene_recovery
./scripts/dev/test.ps1 --profile release -p tests/renderer-dx12 dx12_scene_atlas_recovery
$env:CGPUI_RENDERER = 'dx12' # 再改为 vulkan，命令行参数同时核验实际后端
mcpp run --release -p tests/scene3d lab_scene3d_probe -- $env:CGPUI_RENDERER
mcpp run --release -p tests/scene3d lab_scene3d_probe -- $env:CGPUI_RENDERER --stress
mcpp run --release -p tests/scene3d lab_scene3d_targets -- $env:CGPUI_RENDERER
```

Windows Intel Graphics，150% 缩放，DX12 / Vulkan 均未回退到软件设备：

- `scene3d.orbit` 在正视时比较 8 个区域的颜色和拾取结果，交换两个网格顺序后重测；再检查单击、裁剪、淡化、菜单、视口变化、俯仰方向和复位。另有一次不抓帧的 UI 重绘，检查重用计数增加而离屏绘制计数不变。TestApp 另推进 60 秒虚拟时间，检查空闲呈现次数不增。
- `--stress` 先预热 120 帧，再跑 10 轮，每轮 60 次同场景重绘、30 次旋转、30 次视口替换。两后端各 1,200 帧都记录到 600 次场景绘制、600 次复用，旧快照释放、普通图片上传为 0。这一段不抓帧；末尾单独重跑像素探针。仅验证寿命及计数，不把图片上传为 0 当作顶点上传也为 0，更不是性能基线或零泄漏证明。
- `lab_scene3d_targets` 检查同 ID 位图和场景、异 ID 去重、不同相机/尺寸、八目标、裁剪剔除、超量拒绝、后续帧复用、淘汰和手动 1× → 2× 缩放。拒绝帧故意附带普通位图失效命令，下次不重传仍须读到绿色位图。
- 同一目标探针还用 [2×2 四色图](../tests/scene3d/atlas_probe.hpp)核对朝向、顶点着色、中心插值和非恒定裁剪 W 下的透视校正。超预算拒绝后原图可复用；同尺寸换图后左上角由红变蓝。无抓帧的 448 帧中，64 次换源各上传一次，192 次改相机未重传，另有 192 次复用。最后同时绘制两区：左侧换源不得覆盖右侧改相机后仍需使用的图集；再让两区共用一张新图，核对两侧像素及上传次数（DX12 1 次、Vulkan 2 次）。
- [DX12 图集失败测试](../tests/renderer-dx12/dx12_scene_atlas_recovery_test.cpp)在原生命令列表 `Close` 成功后、提交队列前注入失败。此时新像素、计数和诊断均不得发布；重新录制须释放未发布的纹理，仅为新图重建一次 SRV 并重传，另一区仍为绿色，再下一帧两区复用。这是底层录制测试，不重试失败的公开 `present()`。
- [DX12](../tests/renderer-dx12/dx12_scene_recovery_test.cpp) 移除测试进程自己的 D3D12 设备，[Vulkan](../tests/renderer/vulkan_scene_recovery_test.cpp) 注入提交失败。失败帧不增加计数；设备代次更新后用原快照重传一次图集并重绘，下一帧复用。近处红色贴图三角形仍挡住远处绿色三角形，普通位图上传为零。不是物理显卡拔插。

在 WSL2 Arch / GCC 16 的 dev-lines 构建中，X11（Xvfb）和 Wayland（WSLg）均通过首帧、`scene3d.orbit` 和 `lab_scene3d_targets`。实际设备是 Vulkan llvmpipe（`software=1`，100% 缩放），不计入 Linux 物理显卡或真实多屏验收。Linux ELF 检查中，空窗没有场景程序，交叉网格和轨道探针各有一份顶点和片元 SPIR-V，均无 DXIL。

### 离屏资源压力

```powershell
$env:CGPUI_RENDERER = 'dx12' # 或 vulkan
mcpp run --release -p tests/scene3d lab_scene3d_pressure -- $env:CGPUI_RENDERER 128
```

[压力探针](../tests/scene3d/pressure.cpp)接收后端名（`dx12`、`vulkan` 或 `metal`）和 1–1,024 批，另加一批预热。无需模型文件。每批重复 16 次[五帧序列](../tests/scene3d/pressure_view.hpp)：双目标（1024²、768² 像素）、改相机、复用、缩为单目标（512²）、同尺寸换源。逐帧核对绘制、复用、图集上传、普通图片上传为零、设备代次和后端；全程不抓帧。

先画一个无场景帧（`initial`）。每批末尾必须仍有活动资源（`live`）。除末批外，再画四个无场景帧，检查预热后（`warm`）或批次间（`empty`）三类资源是否全部退役；末批直接带活动资源退出，销毁渲染器后再检查（`destroyed`）。各退役检查点最多等待 2 秒；成功以退出码 0 和末行 `captured=0 retirement=ok` 为准。

[私有探针](../tests/scene3d/image_audit.cpp)按颜色、深度和图集核对创建数及释放数。DX12 在纹理上挂 COM 生命周期标记，Vulkan 按专用 `VkDeviceMemory` 句柄核对分配和释放调用（图集只登记创建成功的图像），Metal 用关联对象标记纹理，尚待原生验证。这些计数不覆盖几何、暂存缓冲或管线，也不表示驱动已归还每个字节。

Windows Intel Graphics（`software=0`）两后端各跑 128 批加预热，即 10,320 个场景帧和 513 个无场景帧。表中前三项为销毁时累计创建数，均与退役数相等；其余为 127 次 `empty` 进程采样范围，不是全程峰值。

| 后端 | 颜色 | 深度 | 图集 | 工作集（B） | 私有提交（B） | 句柄 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| DX12 | 6,192 | 6,192 | 2,193 | 116,760,576–129,257,472 | 124,391,424–137,039,872 | 327–337 |
| Vulkan | 6,192 | 6,192 | 6,192 | 186,109,952–194,342,912 | 191,692,800–199,909,376 | 444–447 |

- [DXGI 采样](../tests/scene3d/video_memory.cpp)按渲染器 LUID 查询节点 0 的本地、非本地进程用量和预算；不可用不等于零。本次本地用量从 `empty` 到最后一次 `live` 再到 `destroyed`：DX12 为 7,655,424 → 12,070,912 → 0 B，Vulkan 为 19,980,288 → 39,182,336 → 0 B。不是按单个场景归因的显存统计。
- 同机另用 16 批加预热对比 DX12 同尺寸复用前后，颜色和深度仍各创建 816 次，图集由 1,088 次降至 289 次（少 73.4%）。这是减少创建，不是减少换源上传或缩短帧时间；两次总耗时分别为 18.83 和 19.25 秒，不能当作性能基线。
- [Linux 进程采样](../tests/scene3d/process_sample.cpp)记录 RSS、匿名 RSS 和文件描述符。WSL2 上 X11 软件 Vulkan 首轮短测通过，延长至 128 批后约第 26 批崩溃，缩为 2 MiB 栈后约第 6 批复现。调用栈重复进入同步重绘。修正[连续帧调度](frame-readiness.md)后，2 MiB 栈完成 32 批；正常栈 X11 和 Wayland 各完成 128 批加预热，颜色、深度、图集各创建并退役 6,192 次。127 个 `empty` 样本的 RSS 分别为 96,768,000–97,824,768 B 和 87,797,760–97,161,216 B，文件描述符分别为 8 和 13。

### 重复开关

先按[本地静态模型](#本地静态模型)生成夹具，设置 `CGPUI_SCENE_FIXTURE` 与 `CGPUI_RENDERER`。运行 `mcpp run --release -p tests/scene3d lab_scene3d_cycles -- $env:CGPUI_RENDERER`。每个进程只保留一个原生窗口；[开关探针](../tests/scene3d/cycles.cpp)每轮重新读取嵌套船（两种编码交替）、创建查看器和渲染器，首帧绘制、第二帧复用，不抓帧。检查后直接销毁，在下次平台唤醒时查 CPU 弱引用和三类原生资源。每轮采样 `open`、`closed`，末次自然空闲至少 3 秒后采样 `idle`。与同一渲染器换源、原生窗口的反复创建销毁是不同负载。

Windows Intel Graphics 每次运行 100 次开关，200 帧。每种资源各创建并退役 100 个，100 次 `closed` 的 DXGI 本地用量均为 0。下表是第一次关闭 → 末次关闭 → 空闲，并非峰值。

| 后端 | 轮次 | 私有提交（B） | 句柄 |
| --- | ---: | --- | --- |
| DX12 | 428 | 32,481,280 → 42,180,608 → 31,621,120 | 291 → 293 → 293 |
| DX12 | 432 | 31,055,872 → 37,703,680 → 36,646,912 | 285 → 285 → 285 |
| Vulkan | 429 | 90,648,576 → 104,714,240 → 71,168,000 | 390 → 390 → 385 |
| Vulkan | 432 | 89,604,096 → 103,202,816 → 59,744,256 | 390 → 390 → 385 |

WSL2 llvmpipe 第 433 轮两种窗口系统也各完成 100 次。X11 的关闭后 RSS 从 88,514,560 增至 140,468,224 B，Wayland 从 84,328,448 增至 137,007,104 B，空闲 3 秒均未回落；关闭后的文件描述符分别保持 7、8。纹理审计通过不能解释这部分驻留内存。

第 436 轮在同一软件 GPU 上比较三组独立进程。下表每格为两次运行的 RSS 增量（第 100 次 `closed` 减第 1 次，B），每次增量均与匿名 RSS 增量相等。12 个进程均通过退役检查，关闭后的文件描述符仍分别为 7、8。

| 日志分组 | X11（两次） | Wayland（两次） |
| --- | ---: | ---: |
| `default` | 43,945,984 / 53,960,704 | 55,046,144 / 53,665,792 |
| `arenas2` | 27,918,336 / 28,250,112 | 26,255,360 / 27,144,192 |
| `threshold` | 31,596,544 / 31,645,696 | 31,592,448 / 32,407,552 |

3 秒空闲后，仅 Wayland 的第二个 `arenas2` 进程下降 32,768 B，其余不变。三组都存在增长；日志未记录具体分配器参数，不能由组名和进程计数判定是应用、分配器还是驱动持有，也不据此更改默认配置。

两种负载都先核对退出码，再用 `python -B scripts/dev/scene_watermarks.py pressure.log cycles.log` 分析每个进程单独保存的 UTF-8 标准输出（不含构建日志）。[工具](../scripts/dev/scene_watermarks.py)按当前分配规则核对完整阶段、批次、帧数、创建/退役计数和末行，按阶段报告每项首末值、最小值、最大值与有效样本数。预热与测量分开，DXGI 缺失保留为空值。工具不能从文本恢复退出码，也不替驱动或分配器判定泄漏。

### Linux 堆与驻留内存

在 Linux glibc ≥ 2.33 上可显式启用[堆探针](../tests/scene3d/heap_probe.cpp)。先按上节准备模型目录及后端，直接运行构建产物，避免构建器日志混入采样。每个进程保留一对文件，先检查退出码：

```sh
"$bin/tests-scene3d/lab_scene3d_cycles" vulkan --heap-probe > cycles.log 2> cycles.heap &&
python3 -B scripts/dev/scene_heap.py cycles.log cycles.heap
```

每次关闭后读 `/proc/self/smaps_rollup` 的 Rss、Anonymous 和 glibc `mallinfo2`。第 100 次关闭后先自然空闲 3 秒，完成原有水位采样，再单独对比一次进程级 `malloc_trim(0)` 前后。仅显式探针调用，**不改变应用分配器策略**。默认路径仍不做此干预。不支持的平台拒绝该开关。[离线核对](../scripts/dev/scene_heap.py)检查退役、100 条关闭记录及两条干预记录，另列与 `/proc/self/status` 的读数差异；两次采样不是原子快照，不能据此认证日志同源。

第 440 轮 Arch WSL2、Vulkan llvmpipe，每路径各三个独立进程，每次均通过纹理退役检查。下表为 **B**，首末差以第 1 次关闭为基准，干预释放量为干预前减干预后，所有 `trim_result` 均为 1。

| 路径 | 关闭后匿名 RSS 首末增量 | 3 秒自然下降 | 干预后匿名 RSS 下降 | glibc 已用块字节首末增量 |
| --- | ---: | ---: | ---: | ---: |
| X11 / Xvfb | 46,673,920–51,560,448 | 0 | 40,984,576–44,400,640 | 96,928–101,072 |
| Wayland / WSLg | 46,125,056–51,896,320 | 0 | 44,335,104–44,453,888 | 117,920–123,904 |

干预前后六次 `uordblks` 均不变。干预后匿名 RSS 仍比首次关闭多 1,671,168–7,897,088 B。说明这些进程的高点有相当部分可以回收，不等于已归因到 CGPUI、Mesa 或某类分配，也不能排除其他泄漏。

### 子窗口连续重绘

```powershell
./scripts/dev/build.ps1 --release -j 2 -p tests/scene3d
$env:CGPUI_RENDERER = 'vulkan' # Windows 也测 dx12
mcpp run --release -p tests/scene3d lab_scene3d_children -- $env:CGPUI_RENDERER
```

[子窗探针](../tests/scene3d/child_frames.cpp)在同一普通根窗口下依次创建三个独立原生子窗口。每轮先画一帧贴图，再由子窗自行请求 120 帧；根窗只画普通 UI，用一次性 2 ms 定时器接续。至少两个不同的子窗帧间隙中要看到根窗成功绘制新的计时值，不能只数定时器回调。关闭后检查窗口记录、原生子窗及模型和图集弱引用，再开下一窗。退出后核对三类资源分别创建并退役 3 个。无抓帧，也不模拟鼠标。

第 447–448 轮，Windows Intel Vulkan 五次均在首轮子窗达到 121 帧时只有计时器推进、根帧交错为零，DX12 三次均通过。第 449 轮[去掉 GPU](../tests/platform/win32_paint_fairness_test.cpp)也能复现：子窗 64 帧、根窗 0 帧，64 次均看到根窗有未处理更新区域。[Win32 修复](frame-readiness.md)后，第 450 轮双窗对照各 32 帧。下表是第 450–451 轮每个进程的三次开关，每个子窗均成功呈现 121 帧。不是跨设备性能对比。

| 路径 | 根窗成功交错次数 | 设备 |
| --- | --- | --- |
| Windows DX12 | 96 / 102 / 102 | Intel Graphics |
| Windows Vulkan | 91 / 89 / 89 | Intel Graphics |
| WSL2 X11 | 42 / 39 / 35 | llvmpipe |
| WSL2 Wayland | 47 / 116 / 107 | llvmpipe |

软件设备默认拒绝，X11 不带开关实测退出 3；WSL2 两次通过均明确传入 `vulkan --allow-software`。这验证了原生窗口调度与资源关闭，不验证实物异 DPI 拖放、拔屏或物理侧延迟。

### 失败记录与直接帧准入

独立的 `lab_scene3d_targets` 不走 WindowRuntime。旧版在 Wayland 偶发准入失败；添加诊断后第 423 轮连续 10 次均在换图段报 `Wayland image not ready`（3 秒，非 fence 等待），原程序第 426、427 轮各 6 次又通过。不能据此归因于同步重绘栈溢出或单一环境因素。[448 帧换图段](../tests/scene3d/atlas_sequence.cpp)已改用平台事件循环，待准入时 2 ms 后再试，不推进帧号或改相机；[每帧绝对期限](../tests/scene3d/target_frame.cpp)仍为 3 秒，只重试 begin 返回的 `frame_not_ready`，不重试抓帧和提交。失败时输出操作、次数、耗时及原始消息。

第 432–433 轮，Windows Intel DX12 / Vulkan 和 WSL2 llvmpipe X11 / Wayland 均通过目标探针。第 434 轮 Wayland 新旧版本各运行 10 次，20 次均通过，均记录 64 次上传、192 次改相机、192 次复用。旧版也没有复现，**不能确认间歇故障已消除**。独立的[准入测试](../tests/scene3d/target_frame_test.cpp)用受控时间验证重试边界，不依赖合成器恰好超时。

第 431–437 轮 Release 回归：Windows 和 Arch WSL2 各通过 15 项场景、56 项窗口运行时、306 项架构测试。Windows 另通过 2 项 DX12 和 1 项 Vulkan 受控恢复测试；WSL2 另通过 117 项单头、4 项失效、2 项抓帧、1 项异步时间测试。测试程序通过不等于所有平台分支均执行。

第 572 轮在 [S4](compute-passes.md) 联动回归中再次复现：WSLg Wayland llvmpipe 的独立 G1 目标探针完成 14 帧后，1,459 次准入尝试历时 3,001 ms，最后错误为 `Wayland image not ready`。同轮 S4 检查和 X11 对照通过。第 576 轮同一 G1 程序、相同 3 秒期限，Wayland 单独复跑 3 次均完成 448 帧。保留间歇失败，不因重跑通过就判为已修复。

## 按需打包

首次实验把四份程序直接嵌进 DX12 / Vulkan 后端，导致空窗也带入 9,444 B。现在由可选的 [scene-pass](../packages/scene-pass/mcpp.toml) 生产快照和固定程序包，后端通过只读引用取得程序，不反向链接组件。按同一工作区 Windows MSVC 19.44 x64 Release /MT 比较，均为未签名 EXE 文件字节，不含开发工具和随附 DLL：

| 消费者 | 分包前 | 分包后 | 减少 |
| --- | ---: | ---: | ---: |
| 空窗 | 1,840,128 | 1,830,912 | 9,216 |
| 文字按钮 | 1,900,544 | 1,890,816 | 9,728 |
| 账本工作台 | 2,356,224 | 2,346,496 | 9,728 |
| 交叉网格 | 1,921,024 | 1,921,024 | 0 |

本次差异在 .rdata，受 PE 段对齐影响。mcpp 的链接输入和[完整字节匹配](../scripts/ci/check_scene_shader_payloads.py)同时核对。三种非场景消费者无场景包和这四份着色器，3D 程序各有一份。通用渲染后端仍含接入代码；与引入 G1 前不同版本的空窗不能混作等功能对照。

```powershell
./scripts/dev/build.ps1 --release -j 2 -p examples/component_lab -p examples/scene3d -p examples/scene_gltf -p examples/ledger_workbench
# $bin 为本次 mcpp 构建的 bin 目录
python -B scripts/ci/check_scene_consumers.py --platform windows "$bin/.."
# 若只有移动后的二进制、没有本次构建图，只核对着色器：
python -B scripts/ci/check_scene_shader_payloads.py --platform windows `
  --scene "$bin/example-scene3d/lab_scene3d.exe" --scene "$bin/example-scene-gltf/lab_scene_model.exe" `
  --plain "$bin/component-lab/lab_empty.exe" `
  --plain "$bin/component-lab/lab_button.exe" --plain "$bin/example-ledger-workbench/lab_ledger_workbench.exe"
```

[五目标守卫](../scripts/ci/check_scene_consumers.py)读取同次 mcpp `build.ninja` 的显式链接对象并核对完整着色器，Linux 使用 `--platform linux`。须在下一次切换构建成员之前执行。缺目标、重复对象、普通示例混入场景包、交叉网格混入导入器、测试对象混入消费者均失败。不重放链接命令，不解析额外库内部、也不证明产物可独立发行。

后续 Windows Release 样本（EXE 文件字节）。第一列已含 DX12 超预算帧修复；各列功能不同，不计入上表的同功能分包收益。

| 消费者 | 纯色模型版 | 加入图集 | 加入异步切源 |
| --- | ---: | ---: | ---: |
| 空窗 | 1,830,400 | 1,838,592 | 1,838,592 |
| 文字按钮 | 1,890,304 | 1,899,008 | 1,899,008 |
| 账本工作台 | 2,345,984 | 2,354,688 | 2,354,688 |
| 交叉网格 | 1,920,000 | 1,942,016 | 1,944,576 |
| 模型查看器 | 1,980,928 | 2,066,432 | 2,110,976 |

加入图集后，三个普通应用仍无 G1 着色器，但 EXE 分别增长 8,192 / 8,704 / 8,704 B，不能把未链接程序包当作后端零成本。异步版五个目标中，只有查看器链接 `src/scene_gltf` 的 10 个对象；两个 3D 示例均只有一套 G1 程序，PE 直接导入 DLL 列表相同。示例 UI、文件读取和任务逻辑不同，体积差不是加载器净成本。

再加入私有任务完成记录回收后，模型查看器为 2,113,024 B（+2,048 B），其余四个目标文件大小不变。复查五个 EXE 的 PE 直接导入、模型加载器对象数量和完整着色器程序数量均未变。

加入节点变换、精度检查、续帧调度与 DX12 图集复用后，第 435 轮 Windows Release 的五个 EXE 大小与第 417–419 轮抽样一致。第 437 轮在 Arch WSL2 复查 Linux Release，用 GCC 16.2.1 和宿主 glibc 2.44。下表是构建目录中的文件字节，不能跨系统相减或按不同版本推算节点变换的净成本。

| 消费者 | Windows PE（B） | Linux ELF（B） | 显式链接对象数：scene-pass / scene3d / scene-gltf |
| --- | ---: | ---: | ---: |
| 空窗 | 1,865,728 | 10,065,912 | 0 / 0 / 0 |
| 文字按钮 | 1,929,216 | 10,065,528 | 0 / 0 / 0 |
| 账本工作台 | 2,394,624 | 10,597,408 | 0 / 0 / 0 |
| 交叉网格 | 1,967,104 | 10,120,000 | 4 / 4 / 0 |
| 模型查看器 | 2,147,328 | 10,312,496 | 4 / 4 / 13 |

两端均通过五目标守卫，三种包的对象计数一致，均未链接探针对象。仅交叉网格、模型查看器各含一套对应平台的场景着色器。Linux 构建未获得 mcpp SubOS 的运行时声明，不将本机检查当成可移植性验证。

## 本地静态模型

按需依赖 [cgpui.scene-gltf](../include/cgpui/scene3d/gltf.hpp)。适配器只读调用方提供的内存，复用现有 PNG 解码器，不访问文件、网络或系统插件。它只实现下表中的 glTF 子集。

```powershell
python -B scripts/dev/scene_fixture.py sailboat
./scripts/dev/build.ps1 --release -j 2 -p examples/scene_gltf -p tests/scene3d
mcpp run --release -p examples/scene_gltf lab_scene_model -- sailboat/boat.glb
mcpp run --release -p examples/scene_gltf lab_scene_model -- sailboat/regatta.glb
mcpp run --release -p examples/scene_gltf lab_scene_model -- sailboat/regatta.gltf sailboat/regatta.bin
mcpp run --release -p examples/scene_gltf lab_scene_model -- sailboat/nested.glb
mcpp run --release -p examples/scene_gltf lab_scene_model -- sailboat/nested.gltf sailboat/nested.bin
$env:CGPUI_SCENE_FIXTURE = (Resolve-Path sailboat).Path
$env:CGPUI_RENDERER = 'dx12' # 或 vulkan
mcpp run --release -p tests/scene3d lab_gltf_probe -- $env:CGPUI_RENDERER
mcpp run --release -p tests/scene3d lab_gltf_probe -- $env:CGPUI_RENDERER --textured
mcpp run --release -p tests/scene3d lab_gltf_probe -- $env:CGPUI_RENDERER --nested
mcpp run --release -p tests/scene3d lab_gltf_probe -- $env:CGPUI_RENDERER --stress
```

生成器只创建新目录。[三套离线样本](../tests/ci/scene_fixture_test.py)各有 5 个网格、138 个顶点、54 个三角形，不嵌入程序：

- `boat` 为纯色。`regatta` 两面帆各用一张 128×128 PNG，其余网格为纯色（本次生成的 GLB 9,332 B、JSON 7,805 B、BIN 4,992 B）。
- [`nested`](../scripts/dev/scene_nested.py)把同一艘贴图船改写成 2 个根、6 个节点、3 层的场景（GLB 9,552 B、JSON 8,457 B、BIN 4,992 B）。两面帆在父节点下分别使用带镜像的 TRS、列主序矩阵。[独立检查](../tests/ci/scene_nested_checks.py)从不同的局部位置和法线还原出与 `regatta` 一致的世界坐标、法线和绕序。两套模型切换后外观应相同，前帆仍为 ID 3。

### 静态节点变换

加载器返回世界空间的网格，不保留可编辑的节点树。[节点遍历](../src/scene_gltf/nodes.cpp)按父世界矩阵乘子局部矩阵合成；输出顺序和拾取 ID 仍由 `meshes` 数组决定。只有[预览副本](../examples/scene_gltf/prepare.cpp)去掉未引用顶点、重映射索引，将可见包围盒居中、最长边缩放至 2.2。

1. [局部变换](../src/scene_gltf/local_transform.cpp)可省略（恒等），或给出 `translation`、`rotation`、`scale` 的任意组合，顺序为 `T × R × S`，即先缩放再旋转再平移。旋转是 `[x,y,z,w]` 单位四元数，每分量在 [−1, 1]，长度平方与 1 相差至多 1e−5。也可单独给出 16 个数的**列主序**仿射 `matrix`，末行为 [0, 0, 0, 1]，不得与 TRS 混用。这和 G1 的行序矩阵不同。
2. 局部矩阵必须可分解为 TRS，各轴归一化后两两点积绝对值不超过 1e−5。父节点非均匀缩放与子节点旋转合成的世界剪切允许保留。局部与世界变换分量及变换后坐标绝对值至多 1e8，轴长不得小于最小正正规 `float`，行列式绝对值除以三轴长度乘积须大于 1e−12。
3. 先按局部数据校验 `POSITION` 的 min/max 和单位法线，再以双精度[烘焙变换](../src/scene_gltf/transform.cpp)，结果写回 float。非恒等变换对法线使用线性部分的逆转置并归一化；世界变换为镜像时交换每个三角形的后两个索引。UV、颜色和纹理编号不变。[节点测试](../tests/scene3d/gltf_nodes_test.cpp)覆盖嵌套、双重镜像、拾取、局部与世界剪切、非法图及深度和数量边界。
4. 四元数的分量范围按原十进制记号判定，越界值即使舍入到 ±1 也不接受。大平移可能使三角形在写回 float 时退化，即使包围盒仍有宽或高。非恒等变换[逐面核对](../tests/scene3d/gltf_budget_test.cpp)变换前后双精度叉积，拒绝原非零面积变为零的面；不额外拒绝原先退化的面，不设最小面积阈值。

### 首载、切源和取消

1. 查看器[启动时](../examples/scene_gltf/main.cpp)同步读取命令行指定的 GLB，或一对 glTF 和 BIN，预览准备成功才开窗。文件或解析失败返回 3，取景失败返回 4。
2. 开窗后按复制动作[拖入文件](../examples/scene_gltf/switch.cpp)触发后台加载：一次一份 GLB，或同时拖入 glTF 和 BIN（顺序不限）。R 重新加载最近请求的来源，Esc 取消正在加载的任务。旋转拖动时 Esc 优先结束手势。加载中继续显示旧模型；失败或取消保留旧选择，成功保留相机、清空选择。
3. [后台队列](../examples/scene_gltf/jobs.cpp)只允许一个运行任务和一个最新候选。文件按 64 KiB 分段读取，解析、取景、几何与图集准备在工作线程执行，UI 只安装当前代次的结果。读入预留 18 MiB + 28 B，结果预留 52 MiB，后者按几何、对象范围和图集的保留容量结算，不代表进程峰值或显存上限。
4. 查看器和任务组不跨运行时复用。同一运行时中，新请求可来自另一个窗口。完成由运行时派发，不因旧窗口关闭而丢失预约；只有最新请求所属的活动窗口会收到结果重画。[私有任务组](runtime-lifecycle.md#async-resource-retirement)在完成回调内回收直属记录，查看器销毁时退役。运行时关闭会在等待工作线程前通知停止。[跨窗测试](../tests/scene3d/jobs_owner_test.cpp)让第一个窗口在慢任务尚未返回时关闭，核对第二个窗口的实际结果、重画次数与预约归零，另测 32 次运行中或待派发时销毁。

`load_glb` / `load_gltf` 仍是同步函数，可通过末参 `std::stop_token` 协作取消。JSON、几何、索引和变换烘焙分段检查，遍历时每个节点也检查；单次系统读、PNG 解码和 `PreparedModel::create` 的图集打包不能抢占。加载器观察到取消时返回 `invalid_argument`（`scene model load cancelled`），不返回部分网格。调用方发布结果前仍须核对取消状态和请求代次。

[模型探针](../tests/scene3d/model_probe.cpp)先比较同一模型两种编码的几何、UV 和纹理像素，再在同窗从 GLB 异步切换到 glTF + BIN（先提交错误配对再立即替换为正确配对）。纯色检查 4 个颜色与拾取区域，`--textured` 和 `--nested` 增查主帆太阳与条纹，共 6 个。点击前帆应选中 ID 3 且复用快照。Windows Intel Graphics DX12 / Vulkan 与 WSL2 X11 / Wayland 软件 Vulkan 均通过三组模型探针。文件拖入与 Esc 另由 [TestApp 事件](../tests/scene3d/switch_test.cpp)覆盖，不算真实设备拖放。

### 连续切源

- 第 419 轮 X11 的 `--nested` 曾在阶段 4 失败，未留足够信息区分拾取、抓帧或复用。补充失败时的票据状态、选择与绘制计数后，三组独立进程复测（24、100、100 次）均通过；未证实原失败原因。
- [确定性任务测试](../tests/scene3d/jobs_test.cpp)阻塞一个已准备好旧模型的工作线程，连续替换 100 个候选再提交最终请求，验证中间候选均未启动、旧结果未发布且已释放。另跑 64 次逐个等待的请求，核对任务记录数回到基线；关停测试让加载器阻塞等待停止通知，不依赖真实文件加载速度。
- [`lab_gltf_probe --stress`](../tests/scene3d/model_churn.hpp) 要求同目录有 `boat` 和 `regatta`。Windows Intel Graphics DX12 / Vulkan 与 WSL2 X11 / Wayland 软件 Vulkan 各交替安装 256 次纯色 GLB 和贴图 glTF + BIN。每轮包含 Esc 取消、错误配对等待失败、连续 8 次错误请求被正确来源取代、正常替换四种情形，各 64 次。检查选中状态、旧快照及贴图图集的弱引用失效、128 次贴图上传、任务记录净增 0。切换段不抓帧，末尾再核对 6 个颜色与拾取区域。
- 另按[离屏资源压力](#离屏资源压力)中的方法核对原生资源。上述四次测试中，每次创建颜色、深度附件各 1 个，图集 257 个，关闭后全部退役。这里图集计数包括初始贴图和纯色白图；128 次仅计切换段实际提交的非占位贴图上传。CPU 弱引用失效本身不代表 GPU 资源已释放。

### 导入限制

| 范围 | 首批约束 |
| --- | --- |
| 容器 | `load_glb` 仅 GLB 2.0，恰好 JSON、BIN 两块，4 字节对齐，BIN 末尾最多 3 个零。 `load_gltf` 仅 JSON 加一份调用方明确提供的二进制缓冲，URI 必须与给定的简单 ASCII 文件名一致，不支持路径、网络、data URI 或自动发现。 |
| 上限 | JSON 2 MiB、32 层容器、65,536 个值；二进制 16 MiB；每类最多 4,096 个网格、材质、bufferView、accessor。按 primitive 展开后仍须符合 G1 总顶点和索引预算。错误不返回半个场景。 |
| 场景 | 单个非空场景，可有多个根，最多 4,096 个节点、64 层（根为第 1 层，与 JSON 嵌套深度分开计）。节点可同时有网格和子节点。每个节点及网格必须恰好访问一次，拒绝循环、多父、重复、越界和不可达引用。网格下标加一作为拾取 ID。支持[静态节点变换](#静态节点变换)，不支持实例复用、动画、蒙皮、变形、相机或扩展。 |
| 几何 | 仅 TRIANGLES。必需 FLOAT VEC3 POSITION 与单位 NORMAL，校验 POSITION 的 min/max；交错或分离布局。支持无索引、8/16/32 位无符号索引和同网格多个 primitive。拒绝越界、非法步长、重启索引、非有限数据、未使用的视图与访问器、稀疏访问器及不支持的属性。 |
| 材质 | 不透明 `baseColorFactor` 默认白色，可与 `baseColorTexture` 相乘。仅贴图图元须携带 `TEXCOORD_0`（FLOAT VEC2，范围 [0, 1]，与位置等长），`texCoord` 省略或为 0。没有单面剔除、金属度、粗糙度、透明混合或完整 PBR。 |
| 图片 | `images`、`textures`、`samplers` 各最多 16 项。仅 `image/png`，须在同一 BIN 的独立、不重叠、无 target / byteStride 的 bufferView 中；不接受图片 URI。解码后须完全不透明，尺寸和像素预算见[贴图与图集](#贴图与图集)。同一图片被多次引用只解码一次。 |
| 采样 | 显式指定 sampler；`magFilter` 和 `minFilter` 均为 LINEAR（9729），`wrapS` 和 `wrapT` 均为 CLAMP_TO_EDGE（33071）。不自动替换缺省或不支持的采样方式。 |

## 尚未验收

macOS 编译及 Metal 原生像素、恢复和资源退役，独立 Linux 硬件，长时间持续运行，真实异 DPI 双屏和拔屏仍待测。有限批次的资源配对不证明进程内存恒定或驱动完全无泄漏。程序输入、软件 GPU、显存读回、虚拟时间和故障注入都不等于物理端到端测量。G1 不是通用 3D 引擎，也不提供外部设备互操作。
