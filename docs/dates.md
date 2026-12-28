# Dates · 单日与区间选择预览

[组件计划 C4](superpowers/plans/2026-12-18-makepad-components.md#c4--日期选择器dates) 的独立示例。左侧选一个日期，右侧选一段日期。**示例把今天固定在 2024 年 2 月 28 日**，便于复测闰日，不读取电脑日期。窗口小于 750 个逻辑像素宽时仅显示区间选择器。

```powershell
./scripts/dev/build.ps1 --release -p examples/dates
mcpp run --release -p examples/dates lab_dates
```

## 试用

启动时焦点在右侧月历。按 Enter 定起点，按 → 移至 2 月 29 日，再按 Enter 提交。重新点 2 月 28 日，再点 3 月 4 日，因跨过禁用的 3 月 3 日，组件会说明原因并保留上一次提交。按 Esc 撤销这次选择。左侧可输入 `1900-02-29` 和 `2000-02-29` 对比世纪闰年规则。

| 位置 | 操作 |
|---|---|
| 月历 | 单击或 Enter / 空格选择。区间模式的第一次选择只确定起点，悬停或移动光标预览，第二次选择提交；反向点选自动按日期先后排列 |
| 月历 | 方向键移动一天或一周；Home / End 移至当前周首尾；PageUp / PageDown 切月，加 Shift 切年 |
| 月历 | T 选今天，区间模式 L 选含今天的最近七天，Delete 清空；Esc 取消未提交选择并返回先前输入框 |
| 输入框 | 点击或 Tab / Shift+Tab 切换。输入两个端点后按 Enter 一并确认。无效日期、倒序、越界或禁用时保留原文与原值；两个字段均空时 Enter 清空 |
| 输入框 | ↓ 或 F4 转入月历，Esc 恢复已提交值。中文组合输入时 Enter 不提交日期，Esc 先取消预编辑。支持全选、复制剪切、粘贴与文本撤销重做 |

## 宿主接入

只在需要日期组件的成员声明 [cgpui.dates](../packages/dates/mcpp.toml)，不经 prelude 自动引入。样例工厂 [make_dates](../examples/dates/scene.cpp) 提供完整接线。

```cpp
#include "cgpui/dates/picker.hpp"

cgpui::DatePicker period({
    .today = {2024, 2, 28},
    .mode = cgpui::DateMode::range,
    .locale = cgpui::DateLocale::chinese,
    .week_start = 1,
    .rules = {{1900, 1, 1}, {2099, 12, 31}, {{2024, 3, 3}},
              cgpui::DisabledPolicy::reject_crossing},
});
```

- [CivilDate](../include/cgpui/dates/civil.hpp) 是公历年月日值，年份 1–9999，不代表时间点。加减月份在月末截短，超出支持范围返回空。英文使用严格 `YYYY-MM-DD`；中文另接受 `YYYY年M月D日`，月日可补零。单个字段最多 128 个 UTF-8 字节，拒绝控制字符、非法编码或超长粘贴。
- [DateSelection](../include/cgpui/dates/selection.hpp) 可以不创建窗口就使用。上下界均含，禁用表按值排序去重。默认 `reject_crossing` 不允许区间经过禁用日；`endpoints_only` 仅限制端点。手输区间不会替用户调换顺序。单日值也是 `DateRange`，两端相同。
- [DatePicker](../include/cgpui/dates/picker.hpp) 是内联月历，最小区域 300 × 380。每次渲染依次 `layout`、`append_elements`，宿主把所有组件放进同一 `WidgetTreeBuilder` 后只调用一次 `install`，再对各组件调用 `sync_focus`。绘制时调用 `paint`，事件转给 `handle_event`。按 6 × 7 生成单月日期，首尾年份不生成非法日；不变的布局可复用。
- 业务只读取 `value()`；`draft()`、`anchor()`、`preview()` 都不等于已提交值。周起始日 0 表示周日、1 表示周一。示例右侧按周一排，左侧按周日排。今天、规则、初值和地区策略由宿主指定。
- 字段与月历有稳定焦点。日期节点报告今天、禁用、选中、区间起点及可调用状态。无障碍调用与鼠标共享选择校验，不为每个可见日创建单独的 Tab 停靠点。

[剪贴板回调测试](../tests/dates/clipboard_reentry_test.cpp)覆盖同长度草稿替换、选区改变、IME 预编辑及读入期间 Tab 转到结束日期。回调可能触发重新布局；输入分派临时持有旧字段，失焦后仍立即退出编辑，但不会再把它的结果复制到当前草稿。与[表格编辑器](data-grid.md#剪贴板回调与编辑会话)共用单行检查，不改变日期校验或提交时机。

## 复测

```powershell
./scripts/dev/test.ps1 --profile release -p tests/dates
./scripts/dev/test.ps1 --profile release -p tests/ui window_record_tab_test
./scripts/dev/test.ps1 --profile release -p tests/ui window_runtime_focus_test
./scripts/dev/test.ps1 --profile release -p tests/header_cleanliness dates_
./scripts/dev/test.ps1 --profile release -p tests/architecture
foreach ($backend in 'dx12', 'vulkan') {
  $env:CGPUI_RENDERER = $backend
  mcpp run --release -p tests/dates lab_dates_probe -- $backend
}
```

Linux 用 `bash scripts/dev/test.sh -p tests/dates`，设置 `CGPUI_LINUX_BACKEND=x11` 或 `wayland` 后执行 `CGPUI_RENDERER=vulkan mcpp run -p tests/dates lab_dates_probe -- vulkan`。macOS 的目标是 `mcpp run -p tests/dates lab_dates_probe -- metal`。

[公历对照](../tests/dates/civil_test.cpp)逐日遍历 400 年共 146,097 天。[时区测试](../tests/dates/timezone_test.cpp)仅改变测试进程的 C 运行时时区，先确认同一个时刻在两地分属不同年份，再核对原有跨年选区未变化。[输入](../tests/dates/input_test.cpp)与[月历](../tests/dates/calendar_test.cpp)验证草稿、中文组合事件、失效提交、无障碍调用、焦点和模拟 200% 缩放。

[桌面探针](../tests/dates/native.cpp)使用程序按键和指针，在 940 × 640 逻辑视口核对实际后端、语义、禁用日、跨禁用失败、取消、闰日、快捷范围、悬停预览与两个端点。比较同一格选择前后的读回颜色，并对照旁格。程序输入和帧读回均不等同于系统输入法、读屏或实体设备验证。

## 2026-12-21 · 验收记录

| 环境 | 结果 |
|---|---|
| Windows x64 Release、MSVC 19.44 | 日期程序 6/6、根窗口与动态子窗口焦点测试 2/2、独立头 3/3、架构 273/273；DataGrid 11/11、Dock 6/6 回归通过 |
| Win32、Intel Graphics、150% | DX12 与 Vulkan 均以非软件适配器通过示例首帧与探针 |
| WSL2 Arch 隔离副本、GCC 16.2.1 | 日期程序 6/6、焦点测试 2/2。Xvfb / X11 与 WSLg / Wayland 均以 llvmpipe 软件 Vulkan、100% 通过首帧与探针 |
| macOS / Metal、系统输入法、读屏和实体触控 | 待测，当前示例仅为预览 |

四条桌面探针路径均观测到 105 个节点，16 帧走完脚本。日志位于 `build/devtools/dates/`。Windows 与 Linux 已验证[多窗口 Tab 路由](../tests/ui/window_record_tab_test.cpp)在动态控件树内遵循 tab_index、忽略禁用元素、支持正反向循环，焦点不跨窗泄漏。未据此推断静态树或系统级辅助技术表现。

同一次 Windows Release 构建中，`lab_empty.exe` 为 1,796,608 B，`lab_dates.exe` 为 1,925,632 B，相差 **126 KiB**。核对 mcpp 生成的链接输入：空窗无 Dates / Dock / DataGrid 对象，日期示例含 12 个 Dates 对象，不带 Dock / DataGrid。差值包含示例场景，不是安装包或日期库本身的大小。

## SDK 日历布局的链接边界

[独立消费者](../examples/sdk_consumer/widgets/dates.cpp)只做日期选择和布局，不编辑或绘制。
原本月份导航向 `labels.cpp` 查询语言，连带引用同一编译单元内的组合输入状态和 `Field`。
将语言选择放回 `picker.cpp`，提示和编辑仍由原模块负责，未裁剪公开 API。
[同功能外部对照](sdk-packaging.md#workspace-component-measurements)仅改变日期库：
Windows /MD 为 179,200 → 47,616 B，WSL2 host-coupled 为 3,517,096 → 69,984 B。
两端都从链接映射核验不引入编辑器和 UI 对象，不能据此宣称完整日期窗口也减少相同字节。
交互路径另跑日期六测、账本四测及四条桌面探针，仍为 105 节点、16 帧。
