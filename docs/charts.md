# Charts · 百万点曲线与行情联动预览

[组件计划 C3](superpowers/plans/2026-12-18-makepad-components.md#c3--图表charts) 有两个独立示例：`lab_charts` 用百万点信号检查尖峰、断线和原始值拾取；`lab_market` 用同一份合成行情驱动 K 线、收盘价概览和五行明细。两者均不需要网络或行情服务。

```powershell
./scripts/dev/build.ps1 --release -p examples/charts
mcpp run --release -p examples/charts lab_charts
mcpp run --release -p examples/charts lab_market
```

## 试用

**百万点曲线。** 初始窗口 1160 × 660，100% 下绘图区为 1024 × 422 物理像素。[信号](../examples/charts/stream.cpp)按原始索引取 x，第 250,000 点（从 0 计）为单点尖峰 y = 8，区间 `[550000, 590000)` 缺失。把指针移到横轴约三分之一处看原始样本，再移到 57% 处，曲线不跨越空洞，提示消失。

| 操作 | 结果 |
|---|---|
| L / A / B / S | 主序列切换折线、面积、柱状、散点；不改变原始数据 |
| 点击图例或按 1 / 2 | 分别开关 Signal 与 129 点的 Reference，后者默认隐藏 |
| 滚轮、↑ / ↓ | 分别以指针、视口中心为锚点缩放。方向键每次放大两倍或缩小一半 |
| 横拖、← / → | 平移；方向键每次移动视口宽度的 20%。拖动时 Esc 取消；双击绘图区或 Home 复位 |
| Shift+← / → | 在当前序列逐个查看可见的原始有效点，无提示时分别从末点或首点开始，端点不绕回 |
| Shift+↑ / ↓ | 循环到上一条或下一条有可见有效点的序列，选择最接近当前 x 的点，等距取较早者 |
| 空格 | 追加 4,096 点。先在全景试一次，再放大到历史区间试一次，对比顶部总数、Queries、Builds 和 Uploads |

**行情联动。** [行情窗口](../examples/charts/market_scene.cpp)初始暂停，详情显示索引 943–1023 共 81 根，概览显示全部 1,024 个收盘价。按 M 在蜡烛图和 OHLC 线间切换；悬停回查原始开高低收，移开指针后用 J / K 逐行查看。底部五行明细也提供可访问性节点，不是 DataGrid。空格启停[每 500 ms 追加一根](../examples/charts/market_main.cpp)的定时器；未完成布局或指针被捕获时跳过该次追加。

在概览上从右向左拖出一段历史区间，详情随之更新；拖动中按 Esc 恢复原选区，双击概览回到全景。反过来，详情平移或缩放时，概览高亮也跟着移动。全景随数据扩展，紧贴右端的放大视口按原跨度跟随新数据；历史视口不自动跳到最新一根。

### 键盘调整行情选区

在详情图按 **Tab** 把焦点移到概览，出现焦点框后，用 **← / →** 移动选区，每次移动选区宽度的 20%；**↑ / ↓** 以选区中心为锚点，将宽度减半或加倍。靠近边缘时先整体平移，最大不超过概览范围。**Home** 恢复全景，再按 **↑** 从中间放大。按 **Shift+Tab** 返回详情图。两张图共用选区，但概览的坐标轴不随选区变化。

例如初始范围 943–1023，按 Tab、←、↑，详情依次显示 927–1007 和 947–987。概览的辅助功能节点会报告选区及按键提示。[键盘选区](../src/charts/keyboard_brush.cpp)使用宿主最近一次同步的范围，不另存光标；组合输入、拖动和指针捕获期间不接管方向键。[无窗用例](../tests/charts/keyboard_brush_test.cpp)检查双向联动、实时追加、焦点框及概览缓存，不能代替真实读屏或实物输入验证。

### 键盘查阅原始样本

让主图获得焦点后按 Shift+方向键。可以从鼠标提示继续，或按 Esc 清除后从头开始。提示、十字线和 Chart 节点使用同一原始点，行情明细跟随所选的实际开高低收，概览仍只负责选区。移入绘图区、取消、切走焦点、关闭当前序列或让样本离开视口都会结束本次键盘查阅。

[键盘拾取](../src/charts/keyboard_pick.cpp)先查相邻源下标，遇缺口时在已缓存的有序顶点或行情分桶中二分查找下一段首尾，按原始 x 排除视口外的裁剪邻点。不会把插值或合成行情当成原始数据。[百万点用例](../tests/charts/keyboard_pick_test.cpp)覆盖未绘制的 #333333、549999 与 590000 之间的长缺口，并比较查询、栅格化和上传计数。[行情用例](../tests/charts/market_scene_test.cpp)覆盖缺失价格和五行明细。

### 图例和悬停标题

[序列名](../src/charts/label.cpp)只画一行。遇到 CR 或 LF、超过行宽或超过 512 字节的绘制预算时，在完整字素后加省略号。两个截断位置都避开紧接着肤色修饰符的边界。单个字素就超过预算时只显示省略号。[辅助功能](../src/charts/semantics.cpp)仍保留完整原名。

悬停标题先为原始样本编号保留宽度。名称和编号分开整形，各有独立裁剪区。即使名称以从右到左的文字结尾，或含未闭合的方向覆盖符，右侧编号也按 `#12` 的次序从左到右显示。

[回归用例](../tests/charts/label_test.cpp)在最小图表宽度下同时放四条序列，检查编号字形的横坐标、U+0860、U+070F、换行、超长单字素和带肤色修饰符的表情。使用两套整形请求和三档逻辑缩放，检查绘制命令、指针拾取和辅助功能树，不把缺字时的布局当成真实字体的连写验证。

## 宿主接入

仅在需要图表的成员声明 [cgpui.charts](../packages/charts/mcpp.toml)，不经 prelude 自动引入。参见[单图场景](../examples/charts/scene.cpp)与[双图成员声明](../examples/charts/market_scene.hpp)。

**按需引入行情。** 绘制普通曲线用 `Chart::add`。即使传入 `Market`，这条路径也只取收盘价。需要蜡烛图或 OHLC 时用 `add_market`，它在[独立编译单元](../src/charts/chart_market.cpp)绑定分桶、原始蜡烛和绘制三个操作。多个序列共用同一份只读操作表，各自保留自己的数据源；切换样式不会修改相邻曲线。参见[同图四序列用例](../tests/charts/market_binding_test.cpp)。普通曲线不再直接引用行情实现，最终是否抽取相应对象须核对实际链接映射。

第 892 与 893 版 [Windows 静态链接对照](sdk-packaging.md#optional-market-linkage)中，普通图表和组合笔记 EXE 各减 5,120 B，使用两份行情的测试程序增 512 B，图表库增 19,400 B。两份普通程序不再抽取行情数据及绘制对象。没有改变采样算法、删除行情功能或缩小静态库本身。

### SDK 的布局与事件边界

[内容 SDK](sdk-packaging.md#optional-content-components)通过 `cgpui::charts` 传递引入 `cgpui::raster`。仅做布局仍须根据上次指针位置重新[拾取原始样本](../src/charts/pick.cpp)，不需要[窗口事件处理器](../src/charts/input.cpp)。同样，数值缩放不需要[刻度格式化](../src/charts/tick_label.cpp)。把这两对实现分到独立编译单元后，外部笔记示例不再抽取窗口输入、刻度文案和绘制代码；含绘制的示例仍有刻度。未移除交互或更改默认编译参数。[等功能链接映射与体积](sdk-packaging.md#content-component-measurements)不代表桌面示例减少了相同比例。

本轮两端 Release 各通过 9 项图表行为测试、4 项公开头检查。Win32 DX12 / Vulkan 和 WSL2 X11 / Wayland 软件 Vulkan 的 `charts.stream` 复测均保留尖峰、断开缺口，拾取原始索引 333333，缩放与平移后复位到 1,004,096 点，空闲帧无重复上传。见 `build/devtools/r5/m4-content-charts-{dx12,vulkan}-06.log`、`build/devtools/r5/m4-linux-05/content-charts-{x11,wayland}-07.log`。

```cpp
#include "cgpui/charts/chart.hpp"

using namespace cgpui::charts;
Series samples;
Chart chart{{0x43484731}};
const Sample batch[]{{0, 1}, {1, 5}, {2, 2}};
const bool attached = samples.append(batch) &&
    chart.add(samples, "Signal", {0.11F, 0.47F, 0.91F}, Kind::line);
```

- [SeriesSource / Series](../include/cgpui/charts/series.hpp) 只追加。x 有限且严格递增，非法批次整体拒绝；非有限 y 断线。自定义源内容变更须更新 `version()`，增长时旧索引和值必须不变；改写历史应更换源和绑定。数据源地址须稳定，生命周期长于图表。
- [Chart](../include/cgpui/charts/chart.hpp) 在 UI 线程使用，每张图分配不同的非零图像 ID，最多四条序列共用线性轴。每次渲染先 `layout(bounds, cx.scale)`，再 `append_elements`，所有组件共用一个 `WidgetTreeBuilder`，最后一次 `install`。绘制调用 `paint`，提交前保留位图；事件交给 `handle_event`。普通布局最小 340 × 200，紧凑概览最小 32 × 16 逻辑像素。物理绘图区单边不超过 8,192，总面积不超过 8,388,608 像素。
- [Market](../include/cgpui/charts/market.hpp) 可同时交给 `add_market` 画开高低收、交给 `add` 画收盘价。任一价格非有限则整根缺失；有效数据的高低价须包住开收盘。用 `set_overview(true)` 启用概览，宿主将 `selection()` 传给详情的 [Viewport::show](../include/cgpui/charts/scale.hpp)，反向用 `set_selection` 同步详情可见范围。联动由宿主控制。

## 分桶、绘制与缓存

参照 Makepad `15cf31c3` 的[图表类型](https://github.com/makepad/makepad/blob/15cf31c3a0f67f762acf7c382b8322554b6415d3/widgets/families/extras/src/chart.rs#L56-L90)与[数据访问及分桶](https://github.com/makepad/makepad/blob/15cf31c3a0f67f762acf7c382b8322554b6415d3/widgets/families/extras/src/chart.rs#L297-L379)。下列策略是 CGPUI 实现，不代表与上游的绘制管线或性能相同。

- **保留尖峰。** 二分定位闭区间，[普通序列](../src/charts/series_geometry.cpp)按物理像素列、按连续段保留首尾和最小最大值，去重后按时间排列。同列出现断线要分段计；折线和面积可各带一个左右邻点用于裁剪，柱状和散点不画区间外的邻点。[行情桶](../src/charts/market.cpp)取首开、最高、最低、末收。普通序列按 128 / 16 点、行情按 1024 / 128 / 16 根维护增量摘要；跨列或夹杂缺失时细分。`Sampling::full` 是对照路径。十字线查各可见序列的最近原始 x，平局取较早者，跳过缺失或越界候选，再按屏幕距离选序列。
- **复用范围。** [几何缓存](../src/charts/projection.cpp)比较可见范围、物理宽度、采样模式、源版本和长度。历史视口右侧已有原始样本时，尾部追加无需重新查询该视口。仅改高度或切换蜡烛 / OHLC 可沿用几何，但要重绘位图；跨越连线和非连线类型时重新裁剪。悬停和选区高亮是覆盖层，不单独触发曲线上传。
- **CPU 批绘。** [线段、点与三角形](../src/raster/batch_geometry.cpp)按四个子像素位置计算覆盖，边缘按需记录覆盖掩码和[四样本页](#边缘覆盖与分页存储)，在 CPU 合成为一张透明 RGBA8 位图。默认一条图像命令画数据层，刻度、图例和十字线另画。可见数据改变时仍会[重新栅格化](../src/charts/raster.cpp)，默认[整图上传](../src/charts/paint.cpp)，可选[分条上传](#全景曲线的分条上传)。两者都不是 GPU 几何批绘或纹理局部更新。渲染器重置或宿主长时间完全跳过布局和绘制后，用 `request_upload()` 重发已有位图。
- **计数口径。** `visible` 是启用序列在可见区内的原始点数，含缺失，不含裁剪邻点。`inspected` 是生成当前缓存时消费的样本或摘要数，普通序列另计边界探测，不计二分比较，不是每帧读数。`vertices` 统计普通顶点或行情桶。`queries / builds / uploads / bytes` 分别累计几何查询、位图构建、请求上传次数和请求字节，不是驱动实测带宽。

## 追加与重绘成本

从仓库根目录执行 `mcpp run --release -p tests/charts lab_charts_cost`。这个[无窗口测量](../tests/charts/cost.cpp)为每组新建 100 万点示例，1024 × 422 物理像素，预热 5 次、计时 30 次。分别测事件处理或模型更新、布局、PaintList 构建，以及同一次布局到绘制命令结束的墙钟时间。每步[检查](../tests/charts/cost_checks.hpp)视口、采样数、悬停原始值、图像命令、上传增量和位图中的尖峰。**不提交 GPU**，不能把这些数字当作上屏延迟。

- 静帧、悬停、已有右侧邻点的历史视口追加：30 步均没有新增查询、位图构建或上传请求。平移、跟随右沿追加、全景追加：各 30 次查询、构建和整图上传请求，共 51,855,360 B **每组**。每次追加 4,096 点，三种追加组从计时前 1,020,480 点增至 1,143,360 点。
- [四样本栅格](../src/raster/batch.cpp)早期版本在透明底首次被边缘部分覆盖时，按覆盖样本数直接计算 alpha，保留全部四个样本供后续叠色；瓦片只初始化实际触及的像素。已混合像素不能因输出 alpha 舍入为零就当成全空。[独立参考](../tests/charts/coverage_test.cpp)覆盖 256 档 alpha、单/双/三样本、近透明、异色重叠及覆盖重置。没有增加跨帧瓦片缓存或改变图像格式。

2026-12-21，同一台 Core Ultra 9 275HX，Release，分别在 Windows MSVC 19.44 和 WSL2 Arch GCC 16.2 上固定逻辑 CPU 6。每端旧版与新版先各启动一次，再交替先后顺序跑 12 对独立进程。下表为各进程 `redraw_p50_us`、`redraw_p95_us` 的中位数（微秒，旧 → 新），不混合样本，不含数据生成、输入和追加。工作量及检查结果逐组相同。

| 场景 | Windows P50 | Windows P95 | WSL2 P50 | WSL2 P95 |
|---|---:|---:|---:|---:|
| 静帧 | 27.2 → 27.9 | 28.6 → 28.4 | 10.6 → 10.5 | 11.5 → 11.1 |
| 悬停 | 33.9 → 34.5 | 36.4 → 36.3 | 14.5 → 14.3 | 16.2 → 16.5 |
| 平移 | 2,048 → 1,845 | 2,500 → 2,186 | 1,399 → 1,205 | 1,660 → 1,672 |
| 历史追加 | 30.5 → 31.3 | 33.1 → 35.2 | 13.0 → 12.9 | 16.7 → 17.4 |
| 跟随追加 | 2,427 → 2,237 | 3,219 → 2,887 | 1,691 → 1,406 | 2,252 → 1,970 |
| 全景追加 | 3,530 → 3,279 | 3,924 → 3,852 | 2,463 → 2,086 | 3,251 → 2,570 |

全景追加逐对计算 `新 / 旧 - 1` 后，P50 变化的中位数为 Windows −6.3%（10/12 对下降）、WSL2 −14.5%（11/12 对下降）。没有重建的历史追加 P95 反而略高，WSL2 平移 P95 也有波动；不能宣称所有场景都变快。实验未隔离系统负载，非正式 P0 基线。探针程序 Windows +512 B、WSL2 大小相同，不能推断 SDK 大小。原始配对结果在 `build/devtools/r5/m4-raster-pairs-03.json`、`build/devtools/r5/m4-linux-05/raster-pairs-03.json`。另跑下方四条窗口路径，尖峰与断线读回、拾取和空闲上传检查通过。

### 边缘覆盖与分页存储

图表和地图共用 [Batch](../src/raster/batch.cpp)。第 68 轮把两个相邻 8 × 8 区域合用一张 16 × 8 覆盖表。透明底上不透明的同色线只保留每像素四个采样点的位掩码，交接处取并集，不能直接相加已舍入的 alpha。首次叠加异色或半透明内容时，按原掩码恢复四个采样值。每 64 个需要独立混色的像素分配一页，每区最多两页。被不透明颜色完全盖住时更新原槽，不因后续反复覆盖继续申请。只在这次批绘内使用，`reset` 丢弃旧记录。

[逐像素参考测试](../tests/charts/line_coverage_test.cpp)以点积和叉积确定子像素是否在线段胶囊内，不依赖生产代码的主轴遍历或裁剪。15 种线段各测正反向、独立和叠加，共 60 次。另有[四样本测试](../tests/charts/coverage_test.cpp)覆盖近透明、同色重复和互补覆盖、不同颜色的分页索引、覆盖重写和重置。

从根目录运行 `mcpp run --release -p tests/charts lab_charts_storage`。[独立分配探针](../tests/charts/storage.cpp)只在本线程新建批次的 reset 和 256 条线段绘制期间统计普通 new / new[]，含 1024 × 422 的输出位图。它不计对齐分配、直接 malloc、分配器开销、GPU 或常驻峰值。按 8 × 8 **逻辑检查区**核对 6,784 处边缘、162,048 个非零 alpha 像素，不用实现中的物理页数作为正确性判据。

| 同几何两层线 | 分配次数（旧 → 新） | Windows MSVC 请求 B | Arch WSL2 GCC 请求 B |
|---|---:|---:|---:|
| 同色不透明 | 6,786 → 3,394 | 8,783,950 → 2,271,310 | 8,783,872 → 2,271,232 |
| 1/8 列异色 | 6,786 → 3,818 | 8,783,950 → 2,705,486 | 8,783,872 → 2,705,408 |
| 所有列异色 | 6,786 → 6,786 | 8,783,950 → 5,744,718 | 8,783,872 → 5,744,640 |
| 两层半透明 | 6,786 → 6,786 | 8,783,950 → 5,744,718 | 8,783,872 → 5,744,640 |

各组 RGBA 校验值在两端、改动前后相同。异色列遍布所有检查区不等于每个像素都混色。若每个 16 × 8 区域都超过 64 个像素需独立混色，仍会分配两张完整页，加上覆盖表，最坏开销高于原先两块 8 × 8；不把上表外推为所有地图和面积图的内存降幅。

#### 第 66 与 68 轮配对

沿用上述无窗六组（[如何复测](#无窗成本配对工具)）、固定逻辑 CPU 6、预热后交替先后、12 对独立进程，每组核对全部非计时字段。下表是重绘 P50 / P95 的进程中位数（µs）；百分比为逐对 P50 变化的中位数，非两列中位数之比。

| 场景 | Windows P50 / P95 | 配对 P50 | WSL2 P50 / P95 | 配对 P50 |
|---|---:|---:|---:|---:|
| 平移 | 1,788 → 1,442 / 2,090 → 1,605 | −19.0% | 1,169 → 1,025 / 1,450 → 1,288 | −11.8% |
| 跟随追加 | 2,098 → 1,766 / 2,731 → 2,180 | −18.5% | 1,327 → 1,174 / 1,655 → 1,407 | −11.8% |
| 全景追加 | 3,092 → 2,636 / 3,545 → 2,991 | −19.6% | 1,955 → 1,694 / 2,320 → 2,001 | −10.7% |

两端三组重建各 12/12 对 P50 下降。静帧、悬停、历史追加的 P50 配对中位变化均不足 1%，WSL2 历史追加 P95 上升 2.3%。全景追加 30 步仍请求 51,855,360 B，**没有减少整图上传**。成本探针文件本身 Windows +1,024 B、WSL2 +4,152 B。数据见 `build/devtools/r5/` 与其 `m4-linux-05/` 下 `c3-pairs-68.json` 和 `c3-storage-{before-66,after-68}.log`，不代表发布包或输入到呈现的耗时。

未采用第 65 轮按列跳过端帽计算的版本（全景 P50 配对变化 −0.08% / +0.92%），也未保留第 67 轮遇混色即分配整个 8 × 8 采样块的版本（所有列异色时分配次数翻倍、字节反增约 5%）。

第 69 轮 Windows Intel 150% DX12 / Vulkan 和 WSLg 100% X11 / Wayland 软件 Vulkan 的 [图表探针](../tests/charts/native.cpp)各走 10 帧，验证像素、原始索引 333333、缩放、平移及复位，每次 7 个上传请求，静帧为 0。另在四条路径检查离线地图、矢量日夜样式、Markdown 与 Studio 全景追加。最后一项含预热共 70 次上传，Windows / WSLg 各次请求 164,277,120 / 73,113,600 B。均为注入事件，不替代实体输入或独立 Linux 硬件。

#### 无窗成本配对工具

从两个可信、同工具链和构建配置的版本分别保留 `lab_charts_cost`，在同一安静主机上运行[配对脚本](../scripts/dev/compare_chart_cost.py)：

```powershell
python -B scripts/dev/compare_chart_cost.py ./before/lab_charts_cost.exe ./after/lab_charts_cost.exe --cpu 6 --pairs 12 --output ./build/chart-pairs.json
```

输出目录须已存在，不覆盖旧报告。Linux 替换为对应二进制路径。逻辑 CPU 编号按本机选择；可省略 `--cpu`，指定后若无法绑定则报错，只影响本次命令和子进程。两份文件的 SHA-256 必须不同且运行前后不变。各预热一次不计入统计，再按 AB、BA 交替运行正偶数对独立进程，默认 12 对。JSON 按旧、新顺序保留每对的进程读数，不混合各进程内部的 30 轮。

[校验器](../scripts/dev/chart_cost_samples.py)逐组检查六个负载、计数、输入和上传请求量、全部非时间字段，以及更新、布局、绘制和重绘的 P50/P95。每项输出两个进程组的中位数、逐对百分比变化的中位数与下降对数。只要任一对基线为零，该项百分比为 `null`，不丢弃该对。

第 77 轮两端各过 [7 个夹具](../tests/ci/chart_cost_fixture_test.py)。用旧报告复算第 65、67、68 轮共 72 对，所有重绘摘要一致；Windows 第 67、68 轮的静帧布局 P50 含零基线，不再只取非零对。另用第 66、68 轮程序各跑两对验证命令，期间有后台构建，`c3-replay-77.json` 不作为新基线。该工具不测 GPU、呈现或物理输入。

### 原生窗口的图像上传核对

[lab_charts_transfer](../tests/charts/transfer.cpp) 测 1160 × 660 逻辑窗口。每种模式单独启动，校验首图和初始视域，预热 5 步，再记 30 步。输入为宿主直接更新数据并请求帧，无截图、读回和物理输入。设置 `CGPUI_RENDERER` 和对应的 Linux 窗口后端后运行，例如 Windows：

```powershell
$previous = $env:CGPUI_RENDERER
try {
  $env:CGPUI_RENDERER = 'dx12'
  foreach ($mode in 'idle','replay','history','history_replay','full','compact') {
    mcpp run --release -p tests/charts lab_charts_transfer -- dx12 win32 $mode
    if ($LASTEXITCODE) { throw "transfer: $mode" }
  }
} finally { $env:CGPUI_RENDERER = $previous }
```

Windows Vulkan 改两处 `dx12`；Linux 选 `vulkan x11` 或 `vulkan wayland`；`metal cocoa` 待实机验证。[每帧检查](../tests/charts/transfer_checks.hpp)要求窗口、设备代际、DPI 和位图尺寸不变，成功呈现序号连续，计划与提交一致，无丢弃、饱和或漏画。此场景只画一张图，故可逐帧比较图表请求、渲染器图像计数，并另验总上传量包含字形。不能直接在多图应用中把总量归给一张图。[负例](../tests/charts/transfer_test.cpp)覆盖重传时误重绘、漏记上传、漏画、丢资源、字形混算和缺呈现。

| 模式 | 每步动作 | 查询 / 重绘 / 图像上传 |
|---|---|---|
| idle | 全景不追加 | 0 / 0 / 0 |
| replay | 不追加，显式重传同一位图 | 0 / 0 / 1 |
| history | 固定区间 125000–374999，追加 4096 点 | 0 / 0 / 0 |
| history_replay | 固定区间追加，并强制重传 | 0 / 0 / 1 |
| full | 全景追加，横轴随之变化 | 1 / 1 / 1 |
| compact | 与 full 同一信号，启用分条上传 | 1 / 1 / 1 |

第 81 轮四条路径各前五组共 600 个计时帧逐帧通过，追加组最后共 1,143,360 点。Win32 Intel 150% DX12 / Vulkan 位图 1536 × 633，三个有上传的负载各累计 **116,674,560 B**；WSLg 100% X11 / Wayland llvmpipe Vulkan 位图 1024 × 422，各 **51,855,360 B**。另两组均为 0 B，但历史追加仍可有数字字形上传。以上是有效图像载荷，不含行距填充、页容量、CPU 副本或实际总线流量。

| 路径 | history → history_replay 的 UI 提交 P50 | full 构建 / UI 提交 P50 | full 呈现阶段 P50 | full 更新至成功帧 P50 / P95 |
|---|---:|---:|---:|---:|
| Win32 DX12 | 0.518 → 1.136 | 5.282 / 1.279 | 1.326 | 10.572 / 13.469 |
| Win32 Vulkan | 0.067 → 0.692 | 5.388 / 0.733 | 0.013 | 8.616 / 9.789 |
| WSLg X11 | 0.044 → 0.265 | 2.310 / 0.220 | 2.384 | 6.843 / 8.680 |
| WSLg Wayland | 0.034 → 0.233 | 2.181 / 0.196 | 3.263 | 7.250 / 8.623 |

单位 ms，单进程短测。[原值](../tests/charts/transfer_report.hpp)以 ns 记录，阶段分位数不能相加。图表在视图构建中布局和栅格化；UI 提交指向帧转交图像和命令；呈现阶段是后端的 CPU 计时范围。计时从生成追加数据或发起重传前到 `after_frame` 入口，含调度和等待。帧节奏可能掩盖复制成本，不能以全景比静帧快推断计算越多越快。`gpu_time=0` 表示未测 GPU，不是 GPU 用时为零，Metal 未覆盖的分段不输出。原始记录在 `build/devtools/r5/` 和其 `m4-linux-05/` 的 `c3-transfer-*-81.log`。像素另跑 `lab_charts_probe`，不混入计时。

### 原生传输的前后版配对

在同一台机器、同一已解锁的交互桌面准备两个可信的 Release `lab_charts_transfer`。固定屏幕、缩放、驱动和电源模式，鼠标移出绘图区，停止其他构建。每次只比较一个后端、窗口系统和模式：

```powershell
python -B scripts/dev/compare_chart_transfer.py ./before/lab_charts_transfer.exe ./after/lab_charts_transfer.exe dx12 win32 full --pairs 12 --output ./build/chart-transfer-full.json
```

[命令](../scripts/dev/compare_chart_transfer.py)仅为子进程选择渲染器及 Linux 窗口后端。可改用 `vulkan win32`、`vulkan x11`、`vulkan wayland`，或另选上表对照模式。`metal cocoa` 仅有协议夹具，待真机验证。

Win32 使用 64 位 Python，在每次启动前和成功返回后[检查本地会话和电源](../scripts/ci/windows_session.py)，含两次预热。锁定、远程、状态不明或供电变化即中止，不写报告。12 对成功时，`win32_session.samples` 应为 52。采样并非连续监视，不能证明无遮挡、负载稳定，也不能识别两次采样之间短暂的锁屏。其他平台不声称检查了宿主会话。不要把不同会话的两份短测拼成一对。

[配对逻辑](../scripts/dev/chart_pairs.py)与无窗工具共用：先各启动一次预热进程，再按 AB、BA 交替运行正偶数对独立进程。要求两文件的 SHA-256 不同且测前测后不变。输出目录须已存在，成功后新建 JSON，不覆盖旧报告。[读取器](../scripts/dev/chart_transfer_samples.py)逐次核对设备名称、软件标记、DPI、绘图区、点数、30 帧顺序、请求与图像字节、字形总量及原始摘要；每帧命令、批次、绘制和上传计数必须与基准一致。这个约束适合检验减少 CPU 复制等同工作量修改，不用于比较主动改变传输量或批次的算法。

JSON 以旧、新顺序保留每个进程的 30 帧和摘要。单进程先分阶段取排序后第 15、29、30 个值，分别为 P50、P95、P99，再对各分位数报告两组中位数、逐对变化率中位数和下降对数；任一零基线令该项变化率为 `null`。保留纳秒单位，不能把多个阶段相加或视为 GPU 时间和物理端到端延迟。

Windows 与 Arch WSL2 各通过 [8 个传输夹具](../tests/ci/chart_transfer_fixture_test.py)、[4 个会话夹具](../tests/ci/chart_session_fixture_test.py)和 7 个无窗夹具。离线复核第 81 轮四条路径、五种模式共 600 帧原始记录，另复算旧的 72 对无窗重绘 P50/P95，摘要一致。第 100 轮真实 Win32 预检返回 `locked`，已在第一个窗口启动前拒绝，未生成配对 JSON。这里没有新跑原生前后版配对，不据此判断加速。

### DX12 快照所有权配对

第 166 轮尝试直接比较第 79、81 轮的原程序，首帧命令数 96 与 103 不同，被严格比较器拒绝。不能由这次失败断定命令差异的来源，也不删除帧或改阈值重算。

第 170 轮换用同一版不转发指针输入的探针，隔离[图像快照所有权](../src/renderer/dx12/dx12_texture.cpp)。以第 169 轮 mcpp Release 的 1,254 个链接输入为准，核对对象所属模块和系统库，保留顺序、编译选项与链接参数。只重编 `dx12_texture.cpp`：在独立临时源里把 RGBA 入口最后一个实参从 `&bitmap.pixels` 变为 `nullptr`，强制走原有逐行复制；另一组保留所有权转交。后者重链后除 COFF 和调试时间戳外与 mcpp 程序逐字节相同。**这是现版开关对照，不是两份历史程序的结果。**

Win32 DX12，Intel Graphics 150%，1536 × 633。每负载 12 对，分别 52 次采样为本地、解锁、接电。以下是进程分位数的中位数，顺序为强制复制 → 按条件转交；括号为逐对下降数。

| 负载 | 准备 P50 (µs) | 更新至成功帧 P50 (ms) | P95 (ms) | 每进程图像 B |
|---|---:|---:|---:|---:|
| 静帧 | 5.75 → 6.35（3/12） | 15.311 → 15.296（7/12） | 16.690 → 16.966（4/12） | 0 |
| 同图重发 | 359.90 → 312.35（12/12） | 15.539 → 15.185（8/12） | 22.699 → 17.185（12/12） | 116,674,560 |
| 全景追加 | 349.05 → 293.05（12/12） | 11.001 → 9.789（12/12） | 13.710 → 13.587（6/12） | 116,674,560 |

同图重发和全景追加的准备 P50 逐对变化中位数分别为 −14.05%、−16.64%，两版的上传字节相等。重发的录制 P50 反而 12/12 对增加，全景 P95 只改善一半，不能外推为各阶段都更快。材料在 `build/devtools/r5/dx12-snapshot-170/inputs.json`、`c3-ab-dx12-{idle,replay,full}-170.json`。不把帧的 CPU 等待计作 GPU 或面板延迟。

### 全景曲线的分条上传

全景追加会改变横轴，旧图上的峰值和空洞也会移动。不能只重传右端。对带大块透明背景、反复重画的曲线，可在第一次布局前调用 `chart.set_compact_uploads(true)`。也可在上次 PaintList 提交后切换，下一帧重传。不更改查询、拾取、栅格精度或刻度；`metrics().width/height` 仍为完整绘图区，`bytes` 按真正请求的纹理大小累计。此开关与 `set_overview` 无关。**默认关闭**。

[打包器](../src/charts/compact_upload.cpp)沿物理列分条。每条在左右各多看一列的范围内检查所有 RGBA 字节，跳过全零条；上下界保留过渡行，再复制一圈相邻像素供双线性采样，只有原图最外缘使用钳制。条带纵向放进同一张图集，使用原 ID，仅上传一次。含边缘和填充的宽度为 128、256 或 512，最高 4,096，最多 24 条。没有可画条带、超过限制、有效字节节省不足 25% 或相邻条带无法在设备坐标使用同一边时退回原图。首次构建多一次扫描和复制，完整 CPU 位图仍保留，图集另需最多 8 MiB 像素载荷，含已分配容量的进程内存另计。静帧或主动重传无需重新打包，移窗时重新计算逻辑位置。

[无窗还原](../tests/charts/compact_checks.hpp)从上传的位图和源、目标矩形逐字节还原原图，并检查边缘、对角采样、重叠与透明区域。[连续对照](../tests/charts/compact_upload_test.cpp)在 100% / 150% 各核对初始及 35 次追加；[回退](../tests/charts/compact_fallback_test.cpp)另测半透明混色、只有边缘散点、全零、数据为空、宽高极限、120% 移动和 175% 左右边舍入。第 152 轮发现两条相邻边分别变成 393.501953125 和 393.5019836425781，现按设备端点反算宽度，仍不相等则退回。这里验证坐标，不声称每种分数缩放、旋转或非整数平移下都能逐像素相同。

第 167 轮另复现 175% 下最后一条的右端与未切分整图相差一个浮点步长。第 169 轮起，贴到右边或下边的条带也必须匹配整图的设备端点；否则使用整图。两端都验证了 399 列样本仍能分条，且从左到右边界连续。

第 153 轮四条路径各跑六种负载，合计 720 个计时帧。下表为**每进程 30 帧的渲染器图像字节**，每帧均与请求相等，未混入字形。绘制和批次为首个计时帧的全窗口统计。

| 窗口与设备 | 整图 → 分条（B） | 减量 | 每帧图像命令 | 首帧总绘制 / 批次 |
|---|---:|---:|---:|---:|
| Intel Win32 150% DX12 | 116,674,560 → 46,420,480 | 60.2% | 1 → 13 | 96 / 96 → 108 / 108 |
| Intel Win32 150% Vulkan | 116,674,560 → 46,420,480 | 60.2% | 1 → 13 | 96 / 76 → 108 / 76 |
| WSLg X11 或 Wayland 100% 软件 Vulkan | 51,855,360 → 22,844,416 | 55.9% | 1 → 9 | 96 / 76 → 104 / 76 |

[读回探针](../tests/charts/compact_pixels.cpp)另跑 `lab_charts_compact_pixels BACKEND SYSTEM`，参数同传输探针。例如 `CGPUI_RENDERER=vulkan CGPUI_LINUX_BACKEND=x11 mcpp run --release -p tests/charts lab_charts_compact_pixels -- vulkan x11`。每条路径 256 个成功帧、6 张读回票据。整图和分条各连续 122 帧让布局无效，恢复原尺寸时各重传一次，均不重查、不重绘数据。切换和恢复时完整绘图区 RGBA 差异均为 **0**。追加 4,096 点的阳性对照分别改变 76,393 / 36,408 个像素（Win32 / WSLg）。未使用桌面截图，未测物理输入、GPU 时间或总线带宽。记录在 `build/devtools/r5/` 及其 `m4-linux-05/` 的 `c3-*-153.log`。

### 同一程序的分条与整图配对

```powershell
python -B scripts/dev/compare_chart_packing.py ./lab_charts_transfer.exe dx12 win32 --pairs 12 --output ./build/packing.json
```

[分条比较](../scripts/dev/compare_chart_packing.py)使用同一个可信二进制的 `full` 和 `compact` 两种模式。与[前后版比较](#原生传输的前后版配对)共用会话预检、预热、交替顺序、文件哈希和分位数计算。两种模式内逐帧工作量分别固定；两模式间仅允许图像载荷、批次和分条直接增加的绘制、命令数变化，字形上传须一致。不接受两份独立的短测拼对。

第 148 轮 X11 的单次短测曾从 7.77 ms 变为 13.73 ms。第 151 轮 Wayland 的进程间命令数不一致，比较器拒绝写报告。旧窗口响应移入时可多画提示，不能从那次错误记录确定原因。第 153 轮起用[无输入转发的传输视图](../tests/charts/transfer_view.hpp)隔离该变量；交互走原有 `lab_charts_probe`。未放宽计数校验。

第 154 轮 Arch WSL2、WSLg 100%、llvmpipe 软件 Vulkan，分别 12 对进程 × 30 帧。下表前两列为进程分位数的中位数（ms），括号中为逐对下降次数，后两列是 UI 侧阶段（µs）。计时不含读回。

| 路径 | 更新至成功帧 P50 | P95 | Paint P50 | 提交 P50 |
|---|---:|---:|---:|---:|
| X11 | 7.262 → 6.195（12/12） | 8.543 → 7.814（11/12） | 144 → 239 | 196 → 96 |
| Wayland | 6.936 → 6.314（11/12） | 7.835 → 7.772（6/12） | 155 → 261 | 206 → 104 |

两端图像字节和提交 P50 各 12/12 对下降，Paint P50 各 12/12 对增加。Wayland 的 P95 没有稳定改善。报告 `m4-linux-05/c3-packing-{x11,wayland}-154.json` 的原始帧、摘要与当前被测程序哈希已复核。Windows 会话预检为 `locked`，未启动配对；上表不代表 Windows 或独立 Linux 硬件。普通图表和 Studio 均未默认启用，见[链接复核](studio.md#分条上传的链接成本)。

第 166 轮在解锁的 Win32 本地会话重跑同一程序，Intel Graphics 150%，每个后端 12 对，预热及测量前后各 52 次 WTS 采样均为本地、解锁、交流供电。口径同上。

| 路径 | 更新至成功帧 P50 | P95 | Paint P50 | 提交 P50 |
|---|---:|---:|---:|---:|
| DX12 | 9.009 → 8.128（12/12） | 14.249 → 12.735（9/12） | 279 → 700 | 1,429 → 766 |
| Vulkan | 7.281 → 6.801（12/12） | 8.325 → 7.546（12/12） | 257 → 657 | 1,064 → 432 |

更新至成功帧 P50 的逐对变化中位数分别为 −10.10% 和 −7.99%。两后端提交阶段 P50 每对均下降，Paint 每对均增加。已复核 `build/devtools/r5/c3-packing-{dx12,vulkan}-166.json` 的帧摘要和 `c3-transfer-166.exe` 的 SHA-256。四条路径的[双栏笔记与图表](studio.md#分条上传与同帧校验)另测，不与此处合并。尚不以单一曲线场景决定默认开关。

## 复测

```powershell
./scripts/dev/test.ps1 --profile release -p tests/charts
./scripts/dev/test.ps1 --profile release -p tests/header_cleanliness charts_
./scripts/dev/test.ps1 --profile release -p tests/architecture charts_structure_test
$previous = $env:CGPUI_RENDERER
try {
  foreach ($backend in 'dx12', 'vulkan') {
    $env:CGPUI_RENDERER = $backend
    mcpp run --release -p tests/charts lab_charts_probe -- $backend
  }
} finally { $env:CGPUI_RENDERER = $previous }
```

Linux 用 `bash scripts/dev/test.sh -p tests/charts`；在对应桌面会话运行 `CGPUI_LINUX_BACKEND=x11 CGPUI_RENDERER=vulkan mcpp run --profile dev-lines -p tests/charts lab_charts_probe -- vulkan`，Wayland 将 `x11` 改为 `wayland`。macOS 的目标是 `mcpp run -p tests/charts lab_charts_probe -- metal`。单独验证两个示例的首帧时设置 `CGPUI_EXIT_AFTER_FIRST_FRAME=1`，交互试用前取消。

[百万点对照](../tests/charts/buckets_test.cpp)从全量几何独立选取每列代表点，与分桶结果逐点比较。[行情对照](../tests/charts/market_test.cpp)按 131,072 根原始数据核对极值、缺失和开收盘。[联动测试](../tests/charts/market_scene_test.cpp)用 TestApp 检查原始第 983 根、五行语义、样式切换、右端跟随、反向框选、取消及历史区间追加后不重传详情；这不是行情窗口的系统输入验证。

## 2026-12-21 · 验收记录

Windows x64 Release（MSVC 19.44）和 Linux x64 dev-lines（GCC 16.2.1）各通过 **9/9** 个测试程序。Windows 的 `lab_charts`、`lab_market` 在 DX12、Vulkan 上首帧均正常退出。下表只记录[百万点桌面探针](../tests/charts/native.cpp)，不是行情示例或物理设备全链路结果。

| 环境 / 后端 | 物理绘图区 | inspected / vertices | 首次上传请求 | 首帧渲染器计时 | 尖峰 / 空洞命中行 |
|---|---:|---:|---:|---:|---:|
| Win32 Intel Graphics 150% · DX12 | 1536 × 633 | 38,793 / 5,221 | 3,889,152 B | 15.18 ms | 75 / 0 |
| Win32 Intel Graphics 150% · Vulkan | 1536 × 633 | 38,793 / 5,221 | 3,889,152 B | 4.23 ms | 75 / 0 |
| Linux X11 100% · llvmpipe 软件 Vulkan | 1024 × 422 | 28,635 / 3,474 | 1,728,512 B | 49.67 ms | 50 / 0 |
| Linux Wayland 100% · llvmpipe 软件 Vulkan | 1024 × 422 | 28,635 / 3,474 | 1,728,512 B | 15.91 ms | 50 / 0 |

四条路径均以程序输入验证悬停原始索引 333,333、缩放、平移、复位和追加至 1,004,096 点。帧读回只在尖峰和空洞指定区域统计蓝色信号覆盖的像素行。每次脚本累计 7 次查询、7 次构建、7 次上传，Windows 共 27,224,064 B，Linux 共 12,099,584 B；空闲重绘新增上传为零。计时为单次观测，不是启动耗时、输入到呈现延迟或 P95，不能据此比较后端性能。macOS / Metal、Linux 硬件 GPU、真实键鼠、触控和系统读屏仍待验。

同批 Windows Release 的 `lab_empty.exe` 为 1,796,608 B，`lab_charts.exe` 为 1,945,600 B（+145.5 KiB），`lab_market.exe` 为 1,954,304 B（+154 KiB）。mcpp 链接输入中空窗无 Charts 对象，两个图表示例均有 14 个 Charts 对象，且共享两个场景的对象文件。差值包含示例代码，不是库或安装包净增，也不是同功能优化前后的体积收益。图表探针在 `build/devtools/charts/` 的 `*-probe.log`、`linux*.log`；两套件合并复测、最终 `sizes.txt` 与 `links.txt` 在 `build/devtools/markdown/`。
