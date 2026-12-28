# S6 外部图像：资源与主机时间复验

[接入约定](external-images.md#独立生产队列) · [P0 测量口径](superpowers/plans/2026-12-18-makepad-performance-size.md#p0--建立可比较的测量环境与-m0b0-同时)

第 728 轮，2026-12-23。两个独立问题：反复创建 DX12 队列时进程句柄随轮数增长；保持同一渲染器绘制少量固定文本时，字形查询记录随帧数增长。前者用同一个程序切换策略，后者用修正前后两次构建比较。两项都不需要改应用的 UI 绘制顺序。

## 复验

按[外部图像构建说明](external-images.md#复验)准备 Release 程序。下例以 Windows 为例，`$out` 是 mcpp 平台输出目录，每次测量必须用新目录。先确认本机的适配器选择，示例的 Vulkan 索引不是通用值。

```powershell
$p = "$out/bin/tests-external-image/lab_external_pressure.exe"
$env:CGPUI_VULKAN_DEVICE = '1'
python -B scripts/dev/measure_external_pressure.py $p vulkan win32 pairs build/pressure-vk --runs 6
$env:CGPUI_VULKAN_DEVICE = $null
$env:CGPUI_DX12_ADAPTER = 'high_performance'
python -B scripts/dev/measure_external_pressure.py $p dx12 win32 pairs build/pressure-dx --runs 6
python -B scripts/dev/measure_external_pressure.py $p dx12 win32 queues build/pressure-queues --runs 6
python -B scripts/dev/check_dx12_queue_pressure.py build/pressure-queues queue --max-handles 16 --max-local-bytes 1048576
python -B scripts/dev/check_dx12_queue_pressure.py build/pressure-queues reuse --max-handles 16 --max-local-bytes 1048576
```

- [驱动](../scripts/dev/measure_external_pressure.py)按 AB、BA 交错启动，`--runs 6` 每种模式各 6 个新进程。也能指定单模式。保留每个进程的原始输出、状态、会话、电源和文件摘要。超时、非零退出、采样不全或适配器、LUID、尺寸、程序、会话变化都不出成功报告。Windows 会话在每次启动前和退出后检查，不是连续监测。
- [每轮](../tests/external_image/pressure_cycle.cpp)新建一个句柄，Dock 显示两个待定帧、一个 32×24 编号图像的 2 倍显示帧，再切到另一标签。按轮核对三次轮询、一次创建和录制、在途保活及隐藏后的释放。独立队列在第二帧时确实已提交但未放行，看门狗提前开闸即失败。框架普通图像上传须为零；不代表提供器没有写入。
- [一次进程](../tests/external_image/pressure_run.cpp)先后各验 4 帧共 11,904 个像素，中间预热 120 帧，再测 300 轮共 1,200 帧，预热和计时均不读回。预热后及每 25 轮采一次进程和 DXGI 水位，`drained` 指外部租约退役，不表示整个 GPU 空闲。销毁渲染器后的 `closed` 单列，窗口及进程尚在。
- [解析](../scripts/dev/external_pressure_samples.py)和[汇总](../scripts/dev/external_pressure_summary.py)保留每进程最近秩 P50/P95/P99、最大值及轮间范围。主机整轮包括四次 UI 调用、生产准备、提交、开闸等待和资源退役。UI 单帧从准入开始，包含 Dock 绘制及呈现；后端提交、呈现是子区间。生产准备不包括在第一帧查询中创建 GPU 资源的时间，后者已计入 UI。`ready_ns` 在独立队列模式包含探针主动等生产完成，在帧内模式只是发布 CPU 数据。不能把它解释成 GPU 时间或框架的阻塞等待。

## 锁屏硬件对照

Windows 11 26300 x64，MSVC 19.44 Release，Core Ultra 9 275HX，RTX 5070 Ti Laptop GPU 32.0.16.2140，LUID 74790，AC 性能模式，单屏 2560×1600 240 Hz，非远程锁屏。请求 440×300，实际 660×450 像素，探针固定渲染比例 1。自动选择曾在 Vulkan 两模式分别选到 Intel 和 NVIDIA，未用这两个进程配对。测试未启用调试层，验证层另跑。存在并行开发和部分构建负载；下面是本机诊断，不是正式跨平台性能排名。

`pairs` 比较不同工作量：帧内录制与独立生产。表中时间为各进程分位数的中位数（ms），长帧为所有计时 UI 调用中 **>16.667 ms** 的次数，不是实测丢帧数。两组均用 SHA-256 前缀 `9249c3a13f19` 的程序。

| 后端、模式 | 整轮 P50 / P95 / P99 | UI P50 / P95 / P99 | 提交 / 呈现 P95 | 长帧 / 7,200 |
| --- | ---: | ---: | ---: | ---: |
| Vulkan inline | 1.983 / 2.331 / 2.688 | 0.509 / 0.761 / 0.870 | 0.082 / 0.048 | 1 |
| Vulkan queue | 2.357 / 2.664 / 2.987 | 0.549 / 0.719 / 0.831 | 0.073 / 0.202 | 1 |
| DX12 inline | 62.181 / 65.050 / 72.253 | 15.508 / 19.030 / 22.649 | 0.104 / 2.590 | 1,290 |
| DX12 queue | 93.608 / 110.877 / 590.624 | 19.799 / 46.675 / 54.214 | 0.327 / 2.834 | 3,890 |

DX12 每次新建 DIRECT 队列，Vulkan 从同队列族取第 2 条队列。DX12 queue 的 21 次 ≥400 ms UI 调用都在第二帧；Vulkan 两种模式各一次。以上慢帧各自的提交和呈现均不足 3 ms。不能套用[双窗预览](preview-reload-latency.md)中原生提交调用的归因。

## DX12 队列复用

[无窗对照](../tests/renderer-dx12/dx12_queue_lifetime_probe.cpp)用 `-p tests/renderer-dx12` 构建，运行 `dx12_queue_lifetime_probe.exe <high_performance|minimum_power> <churn|signal|reuse>`。每次只启动一个新进程，不调用 CGPUI 的设备或窗口 API。300 次循环，`churn` 只创建并释放，`signal` 再加队列信号及完成检查，`reuse` 只借还同一队列的引用。

| 设备 | churn 基线→末次→释放设备后 2 s | signal | reuse |
| --- | --- | --- | --- |
| NVIDIA | 364→968→872 | 354→956→866 | 392→392→268 |
| Intel Graphics 32.0.101.8826 | 248→248→211 | 248→248→211 | 248→248→211 |

只计进程句柄，不能判断句柄类型、驱动内部归属或永久泄漏。CGPUI 新增[按设备代际按需创建](../src/renderer/dx12/dx12_producer.cpp)，**不默认创建**。在同一代通过队列私有数据验证跨隐藏复用；[受控移除](../tests/external_image/queue_dx12_recovery.cpp)后，旧标记不能出现在新队列上。Intel 和 NVIDIA 的 DX12 调试及 GPU 校验模式、NVIDIA Vulkan 同步验证分别通过。

`queues` 用同一新程序（`90d6511e244b`）比较两种独立生产路径，除了新建/借用队列和身份核对，其余工作一致。每模式 6 个进程，仍是修正字形历史**之前**的结果。

| DX12 模式 | 句柄峰值增量 | DXGI local 峰值增量 B | 关闭后句柄 | 整轮 P95 ms | UI P95 ms | 长帧 / 7,200 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| queue 每次新建 | 601–604 | 6,144,000 | 998–999 | 104.697 | 41.638 | 3,790 |
| reuse 同代复用 | 3–7 | 0 | 338 | 63.948 | 17.251 | 738 |

[复核程序](../scripts/dev/check_dx12_queue_pressure.py)重读全部日志、核对摘要和退出状态、重算报告。预算看每进程 13 个采样点的最大值减第一个，不用销毁后的值抵消。按本机诊断线 +16 句柄、+1 MiB local，原组退出 1、复用组退出 0；无效证据退出 2。两组关闭后 local 均为 0。逐对整轮 P95 变化中位数 −38.97%，6/6 对下降；UI P95 −58.64%，6/6 对下降。仍有长帧，未证实解锁桌面上会有同等收益。

## 同设备连续六批

另用 [`--retention`](../tests/external_image/pressure_retention.cpp) 重复六批，不重建设备、窗口或渲染器。每批仍有 8 个像素对照帧，120 个预热帧，1,200 个无读回工作帧，合计 7,968 帧。**另核对退出码**，再用[离线脚本](../scripts/dev/external_pressure_retention.py)完整复核六批、一次关闭和 Linux 堆采样。此模式不汇总耗时，不干预分配器。

```powershell
$env:CGPUI_RENDERER = 'dx12'
& $p dx12 reuse --retention > build/dx-retained.log
if ($LASTEXITCODE) { throw 'retention failed' }
python -B scripts/dev/external_pressure_retention.py build/dx-retained.log dx12 win32 reuse
```

```sh
export CGPUI_LINUX_BACKEND=x11 CGPUI_RENDERER=vulkan
p="$out/bin/tests-external-image/lab_external_pressure"
"$p" vulkan inline --allow-software --retention > build/x-retained.log &&
python3 -B scripts/dev/external_pressure_retention.py build/x-retained.log vulkan x11 inline --allow-software
```

原生文字绘制曾逐个保留所有字形查询键，包括每次命中。先在 Vulkan 预热后重复绘制时复现多余历史（测试退出 15）。现在 DX12 和 Vulkan 的[共享几何](../src/renderer/planning/glyph_geometry.cpp)以及 [Metal](../src/renderer/metal/metal_text.mm) 只查字形项；公开 `GlyphCache::lookup`、报表与兼容接口仍保留顺序历史。[固定文本回归](../tests/renderer-neutral/glyph_lookup_history_test.cpp)核对 1,200 帧、两次上传、位置、UV、先前记录及恢复公开查询后的结果。没有截断图集或清空恢复所需的上传记录。

下表为第 6 批最后一个无读回采样减第 1 批相应采样（B），每格一个进程。Windows 用私有提交，Linux 用 `/proc/self/status` 的匿名 RSS。这里只比较同一行的前后，不等价于全进程峰值。

| 路径 | 修正前 | 修正后 |
| --- | ---: | ---: |
| NVIDIA DX12 reuse | 36,552,704 | 610,304 |
| NVIDIA Vulkan inline | 36,978,688 | 802,816 |
| NVIDIA Vulkan queue | 37,826,560 | 2,019,328 |
| WSLg X11 llvmpipe inline | 34,189,312 | 667,648 |
| 私有 Weston llvmpipe inline | 34,230,272 | 180,224 |

Linux 两路径在每批末另读 `smaps_rollup` 与 `mallinfo2`。glibc 已用块增量分别由 8,469,856 / 8,485,040 B 变成 4,224 / 7,616 B，映射区增量均从 37,478,400 B 降为 0。文件描述符数量保持稳定。剩余增量未逐项归因，不据此宣称零泄漏。

Linux 为 Arch WSL2 软件 Vulkan llvmpipe（LLVM 22.1.8），不支持本试验需要的双队列。最初 3 个 X11 进程通过；WSLg Wayland 第 2 个进程在预热时 3 秒未取得图像，整组拒绝。私有 Weston 15.0.1 的 kiosk 默认给出 1024×640，尺寸检查拒绝；将 headless 输出显式设成 440×300 后 3 个进程通过，六批对照也使用此尺寸。不覆盖[原始 Wayland 失败](external-images.md#wayland-独立客户端对照)。Metal 尚未原生验证。实体输入、可见桌面、异 DPI 跨屏、拔屏与独立 Linux 仍须单独验收。
