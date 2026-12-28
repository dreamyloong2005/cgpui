# DataGrid · 二维虚拟化与分页编辑预览

[组件计划](superpowers/plans/2026-12-18-makepad-components.md#c2--datagrid-数据表格data-grid)中的二维虚拟表格。`grid.billion` 有 **1,000,000 行 × 1,000 列**，按可见业务键生成内容，不分配十亿个单元格。`grid.ledger` 使用独立文件、后台分页和会话编辑。与 [CSS Grid 布局](grid-layout.md) 分属不同模块。当前从源码工作区消费，未验收 SDK 安装包。

## 运行与操作

```powershell
./scripts/dev/build.ps1 --release -p examples/data_grid
mcpp run --release -p examples/data_grid lab_data_grid
```

首行和第一列默认冻结。左侧是当前显示行号，Record ID 是稳定业务键。换列排序从升序开始，同一列再次排序切换升降序。排序保留筛选条件，活动格和选区锚点跟随业务键。列标题上的箭头标记排序方向；可见列头的无障碍名称保持原列名，排序列另用值报告 `ascending` 或 `descending`。

| 操作 | 输入 |
|---|---|
| 定位和选择 | 单击、方向键；拖动、Shift+单击或 Shift+方向键扩展单个矩形 |
| 排序 | 单击列头，或按 S 对活动格所在列排序。独立示例也可按 Ctrl+Enter 或 ⌘+Enter。不可排序列忽略排序操作 |
| 跳转 | PageUp / PageDown，Home / End 到行首尾，Ctrl+Home / Ctrl+End 到全表首尾 |
| 平移 | 滚轮纵向，Shift+滚轮横向；精确滚动使用逻辑像素 |
| 调整尺寸、列顺序 | 拖列头右侧 6 px 调宽，拖行号底部 6 px 调高；拖列头主体到另一列重排，Esc 取消重排 |
| 键盘调整尺寸 | W 将活动列加宽 8 个逻辑像素，H 将活动行增高 4 个逻辑像素。按住 Shift 再按 W 或 H 则减小，最小列宽 48、行高 20 |
| 键盘重排 | M 将活动列右移一位，Shift+M 左移一位，首尾不循环。冻结的是显示位置，活动格与选区端点跟随业务键 |
| 样例开关 | F 在全部与偶数 ID 间切换，P 开关冻结首行及首列 |

**键盘操作条件**：窗口和表格都获得焦点、存在活动格且没有拖动或捕获指针时，排序和行列调整命令每次按下执行一次。编辑器打开或输入法预编辑时，不把输入的字母当作表格命令。读屏软件在浏览模式下可能先使用这些字母；请让按键传给应用，或使用原有鼠标操作。

[表格的无障碍值](../src/data_grid/semantics.cpp)提供活动格的显示行列号（从 1 开始）、逻辑宽高、当前列的排序方向和快捷键。滚动移出视口时标注 `offscreen`；筛选移除活动记录后只报告总行列数。焦点始终属于表格，不重复读取离屏单元格或复制编辑草稿。见[键盘和语义回归](../tests/data_grid/keyboard_test.cpp)；事件和节点断言不代表已通过真实读屏验收。

在 [Studio](studio.md) 和[账本工作台](ledger-workbench.md)中，Ctrl+Enter 仍由 Dock 放大或还原当前组。表格聚焦时用 S 排序，不用 Ctrl+S（布局保存）。

### 文件账本 · grid.ledger

```powershell
# 首次创建并打开 4,096 行的示例文件，已存在时拒绝覆盖
mcpp run --release -p examples/data_grid lab_grid_ledger -- --create-ledger sample.ledger
# 以后直接打开，路径相对于运行目录
mcpp run --release -p examples/data_grid lab_grid_ledger -- sample.ledger
```

**原文件只读，关闭窗口后修改消失。** 账本是本例专用定宽格式，不是 Excel 或 CSV 文件。Record ID 默认冻结、只读，只有此列可排序。关闭编辑器后，按 Home 移到首列（默认是 Record ID），再按 S 切换排序方向。F 筛选偶数 ID，拖动列头或按 M、Shift+M 可以换序。Status 列以裁剪的自定义标签显示三种内置状态，其他内容回退到普通文字。

| 输入 | 行为 |
|---|---|
| F2 或双击 | 对已加载的活动格开启单行编辑，初始全选。编辑态快捷键仅操作草稿 |
| Enter / Esc | 提交 / 取消。组合输入期间 Enter 不提交单元格，Esc 先取消预编辑。滚轮、点击外部或失焦取消草稿 |
| Ctrl+C / Ctrl+V | 复制整个矩形 / 从活动格向右下粘贴 TSV。只允许可见且已加载的格。越界、含只读列、非法格式或含控制字符整批拒绝 |
| Ctrl+Z / Ctrl+Y | 编辑器关闭时撤销 / 重做整批修改。提交中不接受另一批，允许滚动或重排 |
| R | 读页失败后重试，不自动循环；损坏的文件需先修复 |

[账本任务](../examples/data_grid/ledger_tasks.cpp)的读页、写入和撤销共用一个私有组。完成后先回收记录再通知窗口；销毁面板时[退役整个组](runtime-lifecycle.md#async-resource-retirement)，不把已排队的旧回调派给新面板。主窗绑定不变，取消回调不保证撤销已实际执行的存储操作。[账本测试](../tests/data_grid/ledger_scene_test.cpp)分别检查稳定时的历史数量，以及在另一个面板同时有一次读取和一次撤销待派发时移除此面板。

### 接入分页、编辑与模板

- [GridPages](../include/cgpui/data_grid/pages.hpp) 是单表 UI 线程缓存，要求 `reuse_overlap=false`，接收完整可见块（可含不连续的冻结行）。按当前查询的显示索引分组，验证整页键映射。默认 32 行/页、最多 16 页；所需页数超过上限则拒绝本次布局。查询内容、版本或列投影变化清缓存；移出视口的未完成页请求停止，已完成页按最近使用顺序淘汰。
- [分派示例](../examples/data_grid/ledger_tasks.cpp)最多并行两个读页任务，后台只持有拥有数据的请求、独立流与结果。UI 线程凭唯一票据接收结果，旧请求即使比新请求晚返回也不能写入；当前请求错版或截断显示错误。完成时 `invalidate_visible()` 重新拼装可见快照，从缓存取值，不等于重读文件。布局的 stop token 只控制同步阶段；页任务另持有自己的 stop token。无可见格或销毁时释放请求。
- [GridEditor](../include/cgpui/data_grid/editor.hpp) 只挂载一个 `TextModel`，绑定非零业务键而非行号，安装表格节点后按可见格定位。预编辑不入历史。编辑、粘贴单格上限 65,536 个 UTF-8 字节。[TSV 编解码](../include/cgpui/data_grid/tsv.hpp)本身可处理带引号的换行、制表符和双引号，限制 4 MiB、65,536 格；示例另限单行和当前视口。
- [GridEdits](../include/cgpui/data_grid/edits.hpp) 接收不可变原始数据之上的稀疏修改；宿主保证行存在、初始文本准确。校验整批键、只读策略及每格修订号后原子提交，冲突则不覆盖获胜值。撤销重做同样递增修订号；默认保留 64 批历史，覆盖值按改过的键保存，不计入页缓存。这里的冲突是共享会话内并发写入，不检测其他进程改文件。
- 提交完成后按键调用 `DataGrid::patch`，仅修补驻留块。离屏格下次读取时合并最新覆盖值，迟到的原始页不会撤销修改。[GridCellPainter](../include/cgpui/data_grid/cell.hpp) 只负责格内绘制，返回 false 保留默认标签；不要在绘制回调中变更表格。语义树仍使用单元格文本。

### 剪贴板回调与编辑会话

[单格编辑器](../tests/data_grid/editor_clipboard_test.cpp)与日期、查找框共用[单行剪贴板检查](../src/ui/workbench/field_clipboard.cpp)。剪切只在成功写入后才删除；粘贴只接受非空输入，仍由控件决定长度和格式。若回调改变历史版本、已提交的文本、有向选区或焦点，或者开始输入法预编辑，旧指令不再修改草稿。读取同一草稿期间递归发起的传输不重复调用服务。

宿主必须让 `GridEditor` 活到本次 `handle_event` 返回。账本在分派期间持有当前编辑器；嵌套 Esc 仍可立即 `dismiss`，返回的粘贴内容不能写入已退出的草稿。对[多格 TSV](../examples/data_grid/ledger_clipboard.cpp)，还需在读取期间保留原查询、选择两端和目标列对应的业务键。即使起始格没移动，右侧列重排也会取消旧粘贴；换窗取消、新开编辑器或开始保存时同样不提交。参见[真实临时账本与回调测试](../tests/data_grid/ledger_clipboard_test.cpp)。这是应用内测试，不改动系统剪贴板。

## 模块和约束

- [V1 · AxisIndex](../include/cgpui/viewport/axis_index.hpp) 是独立的 [viewport 包](../packages/viewport/mcpp.toml)，不依赖 UI。逻辑尺寸范围 1/64 至 1,000,000，项数最多 2,147,483,647。坐标用 double，区间左闭右开；统一尺寸直接计算，例外尺寸以稀疏 Fenwick 树保存偏差。更新和定位平均 O(log n)，清掉最后一个覆盖值后恢复统一尺寸路径。视口锚点为索引加格内偏移，重排时可按键改写索引。
- [DataGrid](../include/cgpui/data_grid/grid.hpp) 来自 [data-grid 包](../packages/data_grid/mcpp.toml)。应用持有数据源，生命周期长于控件。按 `layout → append_elements → install → paint` 接入；事件交给 `handle_event`。示例工厂 [make_billion](../examples/data_grid/scene.cpp) 可独立使用。框架基础包、prelude 和普通 Component Lab 均不依赖它。
- [数据源](../include/cgpui/data_grid/source.hpp)提供一份列元数据，按查询做行 ID 与显示索引的双向映射。ID 必须非零且唯一。按紧凑的可见行键 × 列键同步、行优先返回文本。版本、键映射或数量不符、读取中切换查询或中止均不发布该块。数据变化须重新调用 `set_query` 并递增版本。UI 线程上不要进行阻塞网络读取。
- [坐标](../src/data_grid/track.cpp)在减去大滚动量后才变成局部 float。冻结区和滚动区共用同一组裁剪边界做绘制和命中。按可见行列生成语义节点；焦点及指针捕获属于稳定表格节点，不挂在被复用的格子上。选区只存两个端点，不遍历整块数据。空视口不取格；默认单次布局最多 65,536 格，超出时整个布局失败。
- [块复用](../src/data_grid/fetch.cpp)只保留当前可见块，键序列相同不重复取值。若单个轴变化，`reuse_overlap=true` 可按稳定键搬移旧值、只读取新行或新列；两轴同时变化或查询失效则重读可见块。该选项要求同版本值不可变，库默认关闭，生成式示例打开。没有为每个数据位置建立 Element；当前可见语义采用 label / list_item，不等于完整原生表格无障碍模式。

## 复测

```powershell
./scripts/dev/test.ps1 --profile release -p tests/viewport
./scripts/dev/test.ps1 --profile release -p tests/data_grid
./scripts/dev/test.ps1 --profile release -p tests/header_cleanliness viewport_axis
./scripts/dev/test.ps1 --profile release -p tests/header_cleanliness data_grid
./scripts/dev/test.ps1 --profile release -p tests/architecture
# 需要可用图形桌面。后端不匹配时探针失败。
foreach ($backend in 'dx12','vulkan') {
  $env:CGPUI_RENDERER = $backend
  mcpp run --release -p tests/data_grid lab_grid_probe -- $backend --whole-block
  mcpp run --release -p tests/data_grid lab_grid_probe -- $backend
  mcpp run --release -p tests/data_grid lab_ledger_probe -- $backend
}
```

Linux 用 `bash scripts/dev/test.sh -p tests/data_grid` 和 `bash scripts/dev/test.sh -p tests/viewport`。原生探针在各自桌面设置 `CGPUI_LINUX_BACKEND=x11` 或 `wayland`，用 `CGPUI_RENDERER=vulkan mcpp run -p tests/data_grid lab_grid_probe -- vulkan`；macOS 使用 `mcpp run -p tests/data_grid lab_grid_probe -- metal`。末尾追加 `--whole-block` 切换对照路径。

[轴测试](../tests/viewport/axis_test.cpp)对照线性扫描做 3,000 轮更新，另测十亿项轴与末端精度。[表格测试](../tests/data_grid/grid_test.cpp)固定视口对比千行和百万行，均只取 40 格，覆盖首尾、分数滚动、冻结区边界、改高改宽及排序过滤。[复用测试](../tests/data_grid/reuse_test.cpp)与全块方式对照 240 轮横纵滚动。[数据源](../tests/data_grid/source_test.cpp)和[交互测试](../tests/data_grid/interaction_test.cpp)另测取消、错版、重入换查询、重复键、截断、超限、焦点、拖动和模拟 200% 缩放。

## 2026-12-20 · 首批测量

[桌面探针](../tests/data_grid/native.cpp)用程序事件跳到末格、点击表头排序、返回首格，再纵向滚动 100 步，每步 3 行。核对后端、可见语义数、选中格描边和内容区选点、冻结格、业务键、滚动方向及实际读取量。1160 × 720 逻辑视口下首屏和峰值均为 **19 × 9 = 171 格**，观测节点峰值 182。两种模式各请求 104 块；整块共读 17,784 格，复用后 3,384 格（每步 27 格），减少 **81.0% 的取格量**，不是 81% 的帧时间收益。

Windows x64 Release，MSVC 19.44，Intel Graphics，150%，软件标记为 0。下表为同一探针每个模式单次运行，单位 ms，最后一列为字节。

| 后端 / 读取 | 首帧布局 | 首帧渲染器 | 滚动布局 P95 | 滚动渲染器 P95 | 峰值工作集 |
|---|---:|---:|---:|---:|---:|
| DX12 整块 | 0.0411 | 8.316 | 0.0212 | 3.241 | 169,431,040 |
| DX12 复用 | 0.0308 | 7.172 | 0.0180 | 3.797 | 168,763,392 |
| Vulkan 整块 | 0.0273 | 4.795 | 0.0187 | 3.761 | 223,707,136 |
| Vulkan 复用 | 0.0337 | 3.707 | 0.0261 | 3.872 | 222,720,000 |

布局只计 `DataGrid::layout`，包含同步取格，不含建立语义树。渲染器计时取 `FrameStatistics::frame_time_ms`，非启动到出光或全链路延迟。工作集由 psutil 约每 25 ms 读探针进程 `peak_wset`，含驱动、观测和读回。两后端本次滚动渲染器 P95 均未改善；不作为[正式性能门槛](superpowers/plans/2026-12-18-makepad-performance-size.md)的结论。

同一工作区 Release 目标 `lab_empty.exe` 1,796,608 B，`lab_data_grid.exe` 1,877,504 B，差 80,896 B（79 KiB）。含生成源、窗口及场景，不代表静态库体积或分发包大小。

另在 WSL2 Arch、GCC 16.2.1 的隔离工作副本验证 Linux，使用 Xvfb / X11 和 WSLg / Wayland，均为 llvmpipe 软件 Vulkan、100%。每条路径的整块与复用两次探针均通过，取格数和节点峰值与 Windows 相同。不是实体 Linux 桌面或硬件 GPU 成绩。Windows 和 Linux 均通过 1 个 V1 与 4 个表格测试程序；Windows 另通过 3 个独立头检查和 272 个架构测试。探针本地日志：`build/devtools/grid/{dx12,vulkan}-{whole,probe}.log`、`build/devtools/grid/linux-{x11,wayland}[-whole].log`。

## 2026-12-21 · C2 B 文件与会话编辑

[页缓存测试](../tests/data_grid/pages_test.cpp)手动倒序交付、离开又返回同页、同版本换排序、不同列投影、取消、截断与错版。另用[真实文件测试](../tests/data_grid/ledger_test.cpp)校验局部损坏、乱序、按列取值和禁止覆盖。[会话测试](../tests/data_grid/ledger_scene_test.cpp)在 TestApp 虚拟剪贴板上走批量复制粘贴，检查冲突、编辑器切换、迟到预编辑结果、提交中的排序和列重排后的撤销。[修改层测试](../tests/data_grid/edits_test.cpp)让两个写入方竞争同一个修订号，验证只有一批生效、撤销到原值后旧修订号仍不可用。

[账本桌面探针](../tests/data_grid/ledger_native.cpp)独占创建临时文件，加载首屏、F2 注入中文组合输入并提交、Record ID 降序后撤销、跳首尾并滚动 100 步。Windows x64 Release，Intel Graphics，150%，1160 × 720，非软件适配器。下列为每后端一次运行，计时单位 ms，峰值工作集单位 B。

| 后端 | 进入 run 到首批数据帧 | 首批数据帧布局 / 渲染 | 滚动布局 / 渲染 P95 | 滚动到数据帧 P95 | 峰值工作集 |
|---|---:|---:|---:|---:|---:|
| DX12 | 275.815 | 0.0335 / 7.2857 | 0.0195 / 2.9963 | 21.2235 | 151,609,344 |
| Vulkan | 368.897 | 0.0310 / 2.6937 | 0.0221 / 3.8702 | 8.2312 | 204,115,968 |

两条路径首屏及峰值均为 **95 个可见格**，首批派发 **160 个文件格**，峰值 102 个节点、1,760 个缓存原始格（与可见快照分开计数）。全程可见块请求累计 11,115 格，文件派发累计 1,920 格；**单格提交和跨排序后的撤销，分别新增 0 个可见块取格、0 个文件格**。首批数据帧不含建文件，滚动到数据帧从程序注入到无待读页和提交的帧回调，不是硬件输入延迟。布局、渲染取对应数据帧，不累加中间的加载帧。同期存在其他构建，不作性能门槛。

同工作区重新构建的生成式示例 1,878,016 B，账本示例 2,022,400 B，后者多 144,384 B；是两个独立 EXE 的差值，不是压缩包增量。两后端已分别运行创建、拒绝覆盖、重新打开及 `grid.billion` 整块与复用回归。日志在 `build/devtools/grid/b/`。非 Windows 后端可用上方相同的运行方式替换目标为 `lab_ledger_probe`，仅传后端名。

补充：[场景回归](../tests/data_grid/ledger_scene_test.cpp)还会破坏自建测试文件的文件头，确认失败页不能编辑、不会自动反复读取，修复后按 R 能重新载入。改为显式迭代淘汰缓存页后复跑两个 Windows 后端（日志 `b/recheck/`），取格、缓存峰值和零重读结果一致；在宿主内存压力下滚动到数据帧 P95 分别为 32.93 / 13.85 ms，不能用单次计时比较后端。

**Linux 补测（2026-12-21）**：宿主内存恢复后在 WSL2 Arch 隔离副本通过 V1 测试 1 个、DataGrid 测试 11 个。GCC 16.2.1，Xvfb / X11 和 WSLg / Wayland 均为 llvmpipe 软件 Vulkan、100%。两端均跑过账本与生成式复用探针。账本首屏 95 格，文件首批 160 格、全程 1,920 格，缓存峰值 1,760，提交与撤销各新增 0 格。生成式复用取格 3,384。日志在 `build/devtools/grid/b/linux-{x11,wayland}[-ledger].log`。

**仍待验收**：系统中文输入法、真实剪贴板互通、读屏和触控、macOS / Metal、独立安装消费。程序输入、TestApp 和软件 GPU 不替代实机 T3/T4。
