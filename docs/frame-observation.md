# M1：帧观测与 TestApp 定位

[主计划](superpowers/plans/2026-12-18-makepad-devtools-alignment.md) · [R0 体积与性能口径](component-lab-baseline.md) · [M4 受控双窗会话](preview-session.md) · [I3 可选派发明细](frame-inspector.md#派发明细与刷新请求)

## 一个进度条用例

应用只需 `cgpui.ui` 就能读取帧。定位器和测试驱动由可选的 [cgpui.ui-testing](../packages/ui-testing/mcpp.toml) 提供。示例基于 [Component Lab](../examples/component_lab/progress.cpp)，完整用例见 [driver_progress_test.cpp](../tests/ui-testing/driver_progress_test.cpp)。

```cpp
using namespace cgpui;
using namespace cgpui::testing;
TestApp app;
FrameObserver observer(app);
auto window = app.open_window(WindowOptions{}.size(400, 240),
                              std::make_unique<lab::Progress>());
Driver driver(observer, window);
const Locator slider{.key_path = {"demo/slider"}, .role = AccessibilityRole::slider};
if (driver.wait_for_value(slider, "25%", 1) != Step::ok) return 1;
if (driver.focus(slider) != Step::ok) return 2;
if (driver.press(slider, KeyboardKey{.key_code = 39}) != Step::ok) return 3;
if (driver.wait_for_value(slider, "75%", 2) != Step::ok) return 4;
```

- [FrameObserver](../include/cgpui/ui/observation/observer.hpp)：在 UI 线程为一个 `WindowRuntime` 或 `TestApp` 创建一个会话，多位读者共用它。第二个观察器会抛出 `std::logic_error`；销毁观察器即可停止。驱动借用会话，不得比会话活得久。应用已有的渲染、帧后回调不被替换。
- [FrameSample](../include/cgpui/ui/observation/frame.hpp)：`latest(window)` 返回不可变副本，包含窗口尺寸、缩放、后端、输入状态、成功帧统计和节点。节点保存父索引、来源、角色、名称、文本、值、逻辑边界、层次、启用与交互状态。仅在本地显式启用；可能含文档或输入内容，不自动上报或导出。
- [Locator](../include/cgpui/testing/locator.hpp)：精确匹配，给出的条件取交集。键路径是显式键的数组，`{"left", "save"}` 与 `{"left/save"}` 不同。未标键的祖先不计入路径，未标键的叶子不会冒用祖先的键。返回零、一或多个候选；遇到歧义时用 `frame.key_path(handle.index)` 查各候选路径，不能默认选第一个。
- 动态元素优先按 `ElementKey` 定位。静态树在 `render_static` 内、工作台在 `WidgetTreeBuilder::install` 后，可调用 `FrameObserver::tag(context, id, "业务键")`；只在本次采集有效，需每帧声明。重复登记同一 ID 保留首个键，原生元素键优先。没有给所有节点增加常驻键字段，也没有改动平台无障碍树。
- [Driver](../include/cgpui/testing/driver.hpp)：每步先绘制新帧，再定位。按键要求已聚焦，点击要求中心在视口内且命中正确节点；被遮挡、禁用、关闭、非当前应用、无可路由 ID 均不会盲点。`action` 通过无障碍路由发出语义操作，重新填写当前 ID，并检查事件是否被消费或取消。点击和按键返回成功表示已派发并成功重绘；业务结果用值断言单独验证。`wait_for_value` 最多重绘指定帧数，不调用 sleep，不自动推进虚拟时钟。

## 定位虚拟列表

[`Driver::scroll_to`](../src/testing/driver_scroll.cpp)在 TestApp 内查找指定容器下的一项。它不调用组件的 `scroll_to` 或直接修改模型。例如：

```cpp
const Locator files{.role = AccessibilityRole::tree, .name = "Tree"};
const Locator row{.role = AccessibilityRole::tree_item, .name = "file 21"};
if (driver.scroll_to(files, row, {0, -1}, 6) != Step::ok) return 1;
if (driver.action(row, {.kind = AccessibilityActionKind::select}) != Step::ok) return 2;
```

- 每次先绘制新帧。容器必须唯一；只在其后代中查找目标，不以窗口其他区域的同名项充数。目标中心要同时落在窗口和容器内，且命中目标、其后代或沿途的处理控件。预加载到树里但尚未滚入的行不算成功。结果不保证整行可见或等价于像素无遮挡。后续 `action` 仍在新帧按全窗定位，重名时应使用键路径。
- 最后两个参数是每次滚轮增量与最大事件数。预算 0 只检查一次，不派发。每次在容器中心校验命中和指针捕获，发出一次非精确滚轮事件，检查目标路由、取消和消费结果，再重画并重新定位。最后一次事件后的帧仍会检查；耗尽预算返回 `timeout`。方向或步长不合适可能跳过目标，不代表数据不存在。
- [十万行 TreeView](../tests/ui-testing/driver_scroll_tree_test.cpp)覆盖正反向、过扫描、选中、收回旧句柄和末行；15 次滚轮后末帧共 12 个节点。[拒绝和重定位用例](../tests/ui-testing/driver_scroll_safety_test.cpp)覆盖外部同名、歧义、捕获、遮挡、禁用、无效增量和事件拒绝。这是 T1 程序输入，不是 OS 滚轮或物理设备测试。

## 采集边界

[主窗口](../src/ui/runtime_renderer_frame_results.cpp)和[附加窗口](../src/ui/runtime_window_frame_results.cpp)在布局后、绘制前复制实际安装的树。静态 span 和字符串在借用期内复制，显式安装的 WidgetTree 不依赖 `render()` 返回值。容器自有子项单独遍历，不伪造路由 ID。自定义绘制未声明的内部对象和未物化的虚拟行不会自动出现。

[帧事务](../src/ui/observation/observer.cpp)从下一次绘制尝试起撤下旧样本，只在成功 present 后发布；失败不会推进成功序号。一次成功呈现若超预算，状态为 `limit_exceeded`，不返回不完整的树。默认上限为 16,384 节点、256 层、节点字符串共 4 MiB。每窗口只保留最新样本，调用方另持的不可变副本可继续阅读。节点句柄由会话、窗口、窗口代际、成功序号和样本索引组成；跨帧、关闭、重新运行或更换会话后 `resolve` 拒绝旧句柄。关闭观测时不建事务、不遍历树、不读回像素。

### 同帧 Grid 轨道

创建观察器时指定 `FrameObserver observer(runtime, {.max_grid_tracks = 4096});`。默认值为 0，关闭时不会建立 Grid 采集器。查看[检查窗操作](frame-inspector.md#i2-grid-轨道检查)或在 UI 线程读取：

```cpp
if (auto frame = observer.latest(window_id)) {
  for (const auto& grid : frame->grids) {
    const auto& owner = frame->nodes.at(grid.node);
    for (const auto& column : grid.columns.tracks) {
      // owner.key、column.bounds 和 column.separation_after 来自同一次呈现。
    }
  }
}
```

- [GridSample](../include/cgpui/ui/observation/grid.hpp)按节点树顺序列出本帧采到的动态 Grid。`node` 是同一帧的索引，容器自有的子网格无需路由 ID。`content` 和各条 `bounds` 是放置后的窗口逻辑矩形，尚未应用绘制变换或裁剪。选择、读回和标注同一画面时使用 `ticket.frame()`，不拼接下一帧的 `latest`。
- `columns`、`rows` 按逻辑顺序保留轨道，`horizontal`、`reversed` 描述物理轴及方向。`explicit_start` 从 0 开始，和 `explicit_count` 一起区分显式与隐式轨道。`names` 是放置时的线名，包括区域生成名和继承名，不是 CSSOM 序列化结果。`inherited` 表示这一轴实际共享父轨道；Grid Lanes 的 `stacking` 轴只报告间距而不伪造轨道。
- `gap` 是该轴解析出的间距。`separation_after` 是下一条起点减本条终点，包含分布对齐和子网格边缘调整，可为负，末条记 0。`collapsed` 专指折叠轨道，不把尺寸为零的轨道一概当作折叠。
- [采集器](../src/ui/observation/grid_trace.cpp)借用正在执行的同步布局。对同一元素多次测量时只保留最后一次，在收集节点时按最终位置平移，再随成功帧发布。不调用 `layout_grid()`，不强制重算子项，不缓存元素指针到帧中。自定义容器若自行构造新的 `LayoutInput` 而不传递观察上下文，可能缺少子网格；静态树和自绘内部布局不在此接口范围。
- 同一帧共享轨道预算，重复测量释放旧记录占用。超过预算或检测到动态网格未采到时，`grid_samples_incomplete` 为真，不展示残缺网格或沿用旧测量。每个线名按字节长度加 1 计，`max_string_bytes` 优先保证节点内容；采集结束时余额不足则整帧舍弃 Grid 明细，不影响原有节点预算判断。布局线名只留在本地观察器，不进入 [I5](local-inspection.md)。

重排 Grid 时，先释放上次同步布局的整个采集区间，再测量子项。旧父级或后面的兄弟因此不会占住前面子项本次需要的轨道、线名和 Flex 配额。仅观察 Flex 时同样保留这条边界，不为 Grid 建立轨道样本。自定义宿主脱离父布局单独试排的记录不保证包含在这个区间内。

这是源码级扩展。`LayoutInput`、`ObservationLimits` 和 `FrameSample` 布局已变化，使用方和所有相关库必须用同一套头重新编译。测试：[重测与历史](../tests/ui/frame_observation_grid_test.cpp)、[主副窗与书写方向](../tests/ui/frame_observation_grid_axes_test.cpp)、[配额与特殊轨道](../tests/ui/frame_observation_grid_limits_test.cpp)。

### 同帧 CSS Flex 行与子项

`FrameObserver observer(runtime, {.max_flex_items = 4096});` 开启动态 CSS Flex 采集。默认值 0，不建采集器。可以与 `max_grid_tracks` 同时开启。读取 `frame->flexes` 时用每个 [FlexSample](../include/cgpui/ui/observation/flex.hpp) 的 `node` 访问同一帧的节点；配合目标图像时使用 `ticket.frame()`，不要从 `latest` 补取新坐标。

- `content`、`lines[].bounds` 和 `items[].bounds` 使用窗口逻辑坐标，未应用绘制变换和裁剪。行覆盖整个内容区的主轴，不是子项矩形的并集。Grid 内含外边距的 Flex 从实际边框起算。`horizontal` 表示主轴沿 X，`main_reversed`、`cross_reversed` 分别指示两轴是否从右端或底端开始。
- 按交叉轴起点依次列出各行。子项按 `order` 稳定排序后的放置顺序列出，记录最终边框和相对定位偏移，不等于源代码顺序。绝对与固定定位项不参与分配；折叠项不占子项名额，但保留它支撑的空行。`gap` 和 `line_gap` 是解析后的固定间距。
- `free_space` 是伸缩完成、扣除固定间距和非自动外边距后的主轴余量，负数表示溢出。`auto_margin` 为每个自动外边距分得的数值，不是总和。`margin_before/after` 按主轴起止报告已用值，`auto_before/after` 标明来源。`spacing` 是固定间距加分布对齐的额外间距，不含外边距；单项行没有实际相邻项。
- [布局端](../src/ui/element_flex_place.cpp)在实际放置时发送数据，既不重复布局也不从像素猜算。常规尺寸试排不发送；会在放置阶段直接复用的基线布局需保留。重复布局同一 CSS Flex 容器时，[按采样顺序清退旧子树](../src/ui/observation/placement_trace.cpp)，归还行、项、轨道和线名配额。已折叠的子树（含绝对和固定定位）保留普通节点，但不发布 Grid 或 Flex 试排；[跨次切换折叠项](../tests/ui/frame_observation_flex_replacement_test.cpp)不清退旁边已经放置的容器。
- [采集端](../src/ui/observation/flex_trace.cpp)在绑定节点时平移，成功呈现才发布。超限时省略整个容器并标记 `flex_samples_incomplete`，不能用试排数据补缺；帧内总子项数受 `max_flex_items` 限制，容器和行数还分别受 `max_nodes` 限制。普通节点预算和 Grid 轨道预算独立。
- 不覆盖旧式单行 `FlexDirection`、纯静态树或自绘内部布局。自定义容器要传递 `LayoutInput`，否则可能缺少后代样本。不向 I5 输出行或子项明细。此次 `LayoutInput`、`FrameSample`、`ObservationLimits` 均有字段追加，消费者和库须使用同版头文件重新构建。

入口：[检查窗](frame-inspector.md#i2-css-flex-检查)、[限额、重测与基线](../tests/ui/frame_observation_flex_test.cpp)、[双窗、轴向和 Grid 内偏移](../tests/ui/frame_observation_flex_axes_test.cpp)。

### 异步回调的刷新请求

在 UI 线程调用 `observer.set_async_limit(32)`，用 `while (auto r = observer.take_async_invalidation())` 取最早的[请求](../include/cgpui/ui/observation/invalidation.hpp)。这是独立的有界队列：默认关闭，最大 128 条，仅配置时分配。更改有效容量会清空这一队列并切断在途回调，重复设置同一有效值不影响录制。覆盖次数在下一条取出的 `dropped` 中报告一次。两种队列的 `order` 在同一观察会话内递增，可按[检查器的方式](../examples/inspector/session_trace.cpp)合并；不能把它当帧号或时间。

| 字段 | 含义 |
|---|---|
| `window`、`revision` | 请求时的存活目标窗、资源版。可与注册回调的窗口不同；排除工具窗不会排除该回调对其他窗的请求。 |
| `origin`、`source_id` | 定时器、任务完成、I/O 完成、动画 tick 取对应运行时 ID；延后回调与跨线程实体操作没有来源 ID，用 0。仅在 UI 线程执行回调时观测，不复制参数或后台结果。 |
| `invocation` | 区分同一来源的多次执行。同步子调用共享编号，嵌套调度回调另起编号；系统外观通知、事件、绘制回调不会把请求计入外层。 |
| `invalidation` | 合并前的原始 render、layout 或 paint 意图。子窗降为统一重绘时不多记一条 paint。帧就绪内部重试不算应用定时器。 |

记录保留到取走、覆盖或重设限额，不因窗口关闭而改写。更换观察器后，在途回调不能写入新会话，旧绘制也不会向新观察器发布。见[六类来源](../tests/ui/async_invalidation_sources_test.cpp)、[双窗嵌套](../tests/ui/async_invalidation_dispatch_test.cpp)、[会话顺序与容量](../tests/ui/async_invalidation_scope_test.cpp)及[重入与更换观察器](../tests/ui/async_invalidation_reentry_test.cpp)。

### 可选 UI 计时

`observer.set_ui_timing(true)` 让之后完整发布的 `FrameSample` 附带 [ui_timings](../include/cgpui/ui/observation/timing.hpp)，默认关闭。仅开启时读取单调时钟。关闭后再开启也会舍弃跨越切换点的在途计时，不影响正常发布或已持有的样本。未计时是空值，和时钟分辨率下的零不同。见[区间定义](frame-inspector.md#f9-ui-分段)和[事务回归](../tests/ui/ui_timing_runtime_test.cpp)。

### 未发布样本的绘制尝试

在 UI 线程调用 `observer.set_attempt_limit(32)` 后，通过 `while (auto item = observer.take_missed_attempt())` 按完成顺序取走记录。默认 0，最多 128 条，所有窗口共享。更改有效容量会清空历史，之前已开始的事务不会混入新一轮。仅配置时为[环形缓冲](../src/ui/observation/attempt_history.cpp)分配空间，事务析构时不扩容。首次取出的 `dropped` 是上次取出以来被覆盖的条数，达到计数上限则饱和。

[MissedAttempt](../include/cgpui/ui/observation/attempt.hpp) 仅含窗口、代际、本代绘制尝试号、开始时的资源版、最后检查点、丢失计数和会话内顺序。尝试号包括成功绘制，不是成功帧号。失败、恢复等待或观察超限都不提供可供取图的失败帧。记录在窗口关闭后仍可取出；关闭、重入、调整尺寸等使**正在进行**的事务失效时，不从过期事务补记。工具排除的窗口不开始新事务。

| 最后检查点 | 含义，不等于具体错误码 |
|---|---|
| `before_stage` / `render` | 还没开始采集 / 已开始采集，尚未到呈现前检查点 |
| `not_ready` | 获取帧暂未就绪，可重试；等待中的票据仍可在之后成功 |
| `present` / `after_present` | 已到呈现前 / 后的检查点，但事务没有发布样本 |
| `sample_limit` | 呈现成功，观测超限；成功序号照常前进，不发布残缺样本 |

见[运行时回归](../tests/ui/missed_attempt_runtime_test.cpp)、[作用域与截断](../tests/ui/missed_attempt_scope_test.cpp)和 [F7 浏览](frame-inspector.md#未采样绘制与等待区间)。这是运行时元数据，与[成功呈现后的像素断言失败](preview-session.md#失败记录与重试)不同。

## Windows 复测

```powershell
$env:MCPP_JOBS = '8'
./scripts/dev/test.ps1 --profile release -p tests/ui frame_observation
./scripts/dev/test.ps1 --profile release -p tests/ui-testing
./scripts/dev/test.ps1 --profile release -p tests/architecture

# 独立原生窗口：不在默认测试发现中。两个后端串行，各两帧后自动退出。
. ./scripts/dev/mcpp-env.ps1
$old = $env:CGPUI_RENDERER
try {
  foreach ($backend in 'dx12','vulkan') {
    $env:CGPUI_RENDERER = $backend
    & $Mcpp run --release -p tests/ui-testing lab_observation_probe -- $backend
    if ($LASTEXITCODE) { throw $backend }
  }
} finally { $env:CGPUI_RENDERER = $old }
```

[原生探针](../tests/ui-testing/native.cpp)在 DX12、Vulkan 均读到 3 个节点，成功帧 1 为 25%、帧 2 为 75%，验证实际后端、帧号、旧句柄与应用回调。原生过程直接改变示例数值，**不是** OS 键盘输入、GPU 像素校验或完整 T2；键盘、指针及语义事件在 TestApp 中验证。另有[工作台用例](../tests/ui-testing/workbench_locator_test.cpp)用同名文件树项和标签页验证角色消歧、选中事件和回收。

关闭观测后用 `python scripts/ci/size_report.py --measure --backend dx12 vulkan` 重测。运行 `20261218T172049.222378Z`，Windows x64 MSVC /MT，Intel(R) Graphics，400×240，缩放 1.5；每个后端 120 帧预热、1,200 帧稳态。相对 R0（`20261218T113754.483154Z`）：

| 消费者 | EXE 字节 | 与 R0 差值 |
|---|---:|---:|
| lab_empty | 1,650,688 | +2,560 |
| lab_button | 1,710,080 | +3,072 |
| component_lab | 1,691,648 | +3,072 |
| hello_window | 1,927,680 | +12,288 |
| example_workbench | 1,856,512 | +3,072 |

DX12 每帧普通分配 P50 为 615 次 / 202,511 B，Vulkan 为 558 次 / 248,201 B，均与 R0 相同；稳态字形与图片上传合计均为零。工作区并行变更，不能把 EXE 差值全部归因于本功能。单轮结果不能代替隔离 A/B 或开启观测时的 1,000 节点 CPU 开销测试。

后续已实现 [M2a 原生像素票据、可视化检查窗与 1,000 节点开销对照](frame-inspector.md)、[M2b 热更新与参数预览](live-reload.md)和 [M2c 自定义矩形 Shader](custom-effects.md)。`FrameSample::resource_revision` 在绘制尝试开始时固定，仅随成功帧发布。[Progress 原生回归](frame-inspector.md#progress-原生回归)已在 Win32 DX12 / Vulkan、WSL2 X11 / Wayland 软件 Vulkan 复核节点、帧号、效果提交和像素。macOS 原生窗口、系统级滚动、完整裁剪与变换仍待验证。

[M3 绘制归属](live-effects.md)按需采集。`ObservationLimits::max_paint_commands` 默认零；自绘 View 在画一组命令前保存 `first = list.commands().size()`，画完调用 `FrameObserver::mark_paint(list, id, first, origin)`。按命令顺序标记不重叠的区间。超出上限或提交重叠区间会设置 `paint_samples_incomplete`，不会丢弃布局树。样本不持有资源句柄；序号是 UI 绘制序号，不等于后端批次号。
