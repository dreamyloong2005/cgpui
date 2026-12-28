# CGPUI：CSS Flexbox 完整对齐与 WPT 验证计划

2026-12-19 · 实施中。基线是 `f98762ff` 加本地 Grid 扩展，不是该提交的干净检出。目标是让 **CGPUI 自己计算布局**，完成 [CSS Flexible Box Layout Level 1（2025-10-14）][spec] 的逐条核验，并跑完[固定版本的 css/css-flexbox][wpt]。本文件里的新接口和命令是交付目标，实际完成以测试报告为准。

## 1. 先固定可复现的反例

[旧实现](../../../src/ui/element_flex_layout.cpp)按因子总和直接分配自由空间，只排一行。[旧测试](../../../tests/ui/element_test.cpp)有意保留了这种收缩行为。初查抽取 7 份 WPT 的 15 组布局，只有 3 组主轴尺寸与 Chrome 158 一致；其中 [flex-factor-less-than-one.html][fraction] 的 10 个原始尺寸断言全部不符。这个数字不代表整套 WPT。

| 首批回归（内容尺寸，px） | 兼容路径原结果 | CSS 路径验收值 |
|---|---:|---:|
| 容器 100，空项 grow=.5 | 100 | 50 |
| 容器 100，两空项 grow=.5/.25 | 66.67 / 33.33 | 50 / 25 |
| 容器 100，项宽 200，shrink=.5 | 100 | 150 |
| 列高 42，gap=2，高 30/20，shrink=1/3 | 27.5 / 12.5 | 26⅔ / 13⅓ |
| 宽 100，两项各宽 100，第一项未指定 shrink，第二项为 4 | 100 / 0 | 80 / 20 |
| 宽 100，两空项 grow=1，第一项 max-width:0，stretch | 0 / 50 | 0 / 100 |

## 2. 兼容和模块边界

- 保留 `h_flex()`、`v_flex()`、`ElementBuilder::row/column` 的旧默认和回归；明确选择 CSS 路径时才用 CSS 初值、盒模型和算法。未声明的 shrink 是 1，显式 0 仍是 0。容器本身也可以是其父级的 Flex 项，两套属性不能互相覆盖。嵌套、事件包装和动画要保留属性来源。
- 公共叶头放在 `include/cgpui/ui/flex_*.hpp`，分别负责样式值、原生布局输入输出及 CSS 声明。保留现有聚合头路径。私有计算放在 `src/ui/element_flex_*_internal.hpp` 和各自的 `.cpp`，声明处理放 `src/ui/flex_css*.cpp`。原有布局入口只负责分派，不能把算法放进 WPT 适配器。Grid 的 fr 轨道分配不是 Flexbox §9.7。
- 同批提交行为测试和结构约束。新 UI 测试逐个加入 [tests/ui/mcpp.toml](../../../tests/ui/mcpp.toml)；结构检查以 `tests/architecture/flex/` 分叶并接入现有结构测试。若新增独立架构测试，同步 discover 和 CI 目标清单。遵守当前入口 180 行、cross/stretch 60/85 行等上限；不放宽已有 Grid 保护。构建沿用 mcpp。

## 3. 分阶段实施和退出条件

各阶段按“先复现 → 实现原生行为 → 重跑同一断言 → 再扩大覆盖”推进。WPT 清单和各类适配器从 F0 开始并行建设，不等到最后补验证。

| 阶段 | 工作与规范依据 | 退出证据 |
|---|---|---|
| F0 清单和基准 | 固定 WPT 提交、树、共享资源和官方 MANIFEST；冻结旧行为，建立原生输入、观测值、独立比较三段链路。 | 离线复核全部路径与 URL；无适配器、空选择、内容篡改、漏断言都有失败测试；记录首轮差异。 |
| F1 声明和盒树 §§2–5、7、附录 | flex / inline-flex、块化、匿名项、空白、逻辑方向、order；解析 flex-flow、flex、basis、grow/shrink 及全局关键字，区别 auto、content、零长度、零百分比和未指定值。处理继承、计算值、序列化、非法值、动态更新与插值。 | 原生类型和 CSS 声明得到相同结果；parsing、getcomputedstyle、animation 逐断言核对，记录标准与浏览器差异。 |
| F2 主轴 §§4.5、9.1–9.3、9.7–9.9 | 建立确定性、可用空间、内容尺寸和假想尺寸模型；自动最小值区分滚动、替换元素、比例转移。按行选择增减、冻结、分数因子、按内部基准尺寸加权收缩；按违反量重新分配直至收敛。 | 首批反例全部通过；检查正负自由空间、多轮冻结、极端数值、零基准、内在尺寸和不定百分比。 |
| F3 折行和对齐 §§5–6、8、9.4–9.6 | row/column 及 reverse、RTL、垂直书写、wrap/reverse、单双行区别、双向 gap、自动边距、对齐与溢出回退。主轴确定后重测交叉轴，处理 stretch、首末基线、折叠项占位和容器基线。 | 用不对称边距与不同尺寸横纵对换验证。覆盖窄→宽→窄、单行 wrap 与 nowrap、负自由空间以及末项正好换行。 |
| F4 元素树和渲染 §§3–5、8 | 嵌套 Flex、Grid、文本、图片、表格和滚动器；绝对定位静态位置、相对偏移、绘制层次、裁剪。通过 `Element::place_layout()` 写回最终坐标。视觉顺序不改变源树、键盘或无障碍顺序。 | 测试双向 Grid 嵌套、自动最小值、点击与遮挡、反向轴、重排/删除、动态样式。重跑现有 Grid 交互用例及完整回归。 |
| F5 分片与宿主 §10 | 分页、多栏、强制和避免断点、续片、超高项、重复布局。区分规范要求与 §10.1 的示例算法。补齐 WPT 涉及的脚本时序、交互、字体和参考图环境。 | 对照每个分片及渲染结果；print-reftest、crashtest、交互与视觉用例均有可追溯结论，不能用首屏截图代替整页。 |
| F6 全量验收 | 按下节无过滤执行；逐项定位剩余差异并补生产实现。按条款复核 WPT 没有覆盖的要求，并记录草案和跨规范依赖。 | 所有要求的验证均通过，完整清单与报告一一对应，旧 API 和结构测试无回归后才能关闭目标。 |

## 4. 什么才算“WPT 跑完”

1. **锁定输入。** 提交 `ecc74141f71eda7b46d1ec2eb35d53f628ceb670`，Flexbox 树 `66f855507df81c3e44688fd81eda655c56e78a98`。初查 2,093 个文件，包含资源和参考页，**不是测试数**。以官方清单区分类型、URL、变体和引用；包含 .htm/.xht/.xhtml。校验依赖，缓存与 [Grid](../../grid-conformance.md) 隔离。升级固定版本要给出增删与行为差异。
2. **原生结果独立。** HTML/CSS/JS 宿主可以提供输入和触发操作；禁止把浏览器最终坐标、期望值、参考图或文件名例外喂给原生算法。testharness 对照原始断言；reftest 比较实际与独立参考的像素并遵守 match/mismatch 与原始 fuzzy 元数据；crashtest 必须执行相关布局和变更且无挂起。浏览器差分、局部几何和完整 WPT 结果分别报告。
3. **严格统计。** 路径、测试 URL、子测试和断言分别计数。每项记录来源、阶段、期望、实际、失败原因和复跑条件。资源和纯参考文件不充当测试；不能删去交互、草案或暂不支持的类别来抬高通过率。没有原生证据、缺适配、缺依赖、漏项、未运行、超时或失败均阻止全量通过。手工项目保留复核步骤和证据，未核验不能通过。
4. **验收与发布分离。** 先在 Windows 跑完整清单，再核验 Linux 和 macOS 的原生测试、平台字体与绘制差异。报告保存 CGPUI 版本及工作区指纹、WPT 摘要、工具版本、平台、过滤条件、计数及失败明细。不把原生移植套件描述为浏览器认证，不把 Grid 结果合并进 Flex。

## 5. 执行清单

以下从仓库根目录运行。新增命令在对应阶段实现；过滤模式只用于定位问题。

```powershell
./scripts/dev/test.ps1 -p tests/ui flex
./scripts/dev/test.ps1 -p tests/ui element_test
./scripts/dev/test.ps1 -p tests/ui grid_
./scripts/dev/test.ps1 -p tests/architecture
./scripts/dev/test.ps1 -p tests/header_cleanliness
python -B -m unittest discover -s tests/ci -p "flex_wpt*_test.py"
python -B scripts/dev/flex_wpt.py --extract-only
python -B scripts/dev/flex_wpt.py --filter flex-factor-less-than-one.html
python -B scripts/dev/flex_wpt.py
```

最后一次必须**无过滤、非提取、真实运行**。将同版本首次与最终报告归档到 `build/flex-wpt/<revision>/`，在 `docs/flex-conformance.md` 记录实测结果、剩余限制与复跑方式。若报告未通过，列出真实缺口，继续处理，不更改验收定义。

## 6. 当前基线与剩余工作

最近一次可复核的无过滤归档是 `snapshot-563b3e646903.json`，见[实现与验证记录](../../flex-conformance.md)。1,489 个 URL 中 1,449 通过、3 失败、37 待复核。报告包含 154 项文字行像素检查（164 个面板，598 段文字）和 57 个色块参考（314 个面板、961 个项目、283 个数字）。本轮 Windows 无过滤验收返回 1。第 136 轮 WSL2 Arch 原生 Flex 31/31。用新编译的程序回放第 135 轮提取的输入：Linux 本机级联、Windows 级联、Windows 级联加 Noto Sans SC。每组执行 9,997 条测试与 80 条取证请求。三组与 Windows 的 4,992 项断言状态相同，实际观测值各有 182 项差异，macOS 仍需实测。

Windows 第 136 轮同版回归（`frozen136`）：UI 329/329、头文件 51/51、架构 270/271。唯一失败是 UI 测试清单行数超限（223 > 220）。工作区同样复现，仅重排三处换行，解析后的条目与顺序完全不变；工作区架构复测 272/272，Python 586/586。未改动冻结版或用工作区结果替换原始记录。

本地对照页 `build/flex-wpt/linux-136/index.html` 汇总原始差异与平台对照。182 项中 176 项各自通过，6 项属于待复核的视觉用例。切换级联与字体均有变化的 85 项、仅切换字体时变化的 55 项、两次切换均不变的 42 项分别列在 `actual-differences.json`。不能由平台间状态一致推断图像一致，亦不能将对照结果导入为人工判定。

| 顺序 | 剩余工作 | 验收证据 |
|---|---|---|
| 1 | 已完成本轮无过滤验证，保留 `review136` 与相应快照。后续每次改动后用新的 `--review-dir` 重跑。 | 独立构建前后 3,818 个输入的指纹相同，1,030 项参考全部具备原生绘制证据，3 项差异仍计失败，37 份复核材料校验成功。第 132 轮的 Windows 长句误折已在第 133 轮修复，第 136 轮 Windows 4,992 项断言状态未变。 |
| 2 | 已缩减两组[内在尺寸矩阵](../../flex-intrinsic-differences.md)和[溢出对齐反例](../../flex-right-difference.md)，保留固定参考的失败。 | 两个矩阵各 7 格按 §4.5、§9.7、§9.9 独立复现；`right` 覆盖 15 个对照。[隔离副本实验](../../flex-reference-proposals.md)中 17 处参考端变动解释了全部像素差异，1px 负例均能检出。第 134 轮核对最新上游快照 `5370066e`，六个文件内容未变。仍需核定上游期望，不能用截掉差异的视口替代整页。 |
| 3 | 原生断点已从最终行和项目提取，并行列及同行各项支持独立续片，同一物理块轴的同向与反向嵌套流已按最后完成的续片汇合，新增 64 组反向验证、起始与末端外边距各 90 组验证。已补齐末端间距、裁剪及溢出回归，修正交互字形与悬停触发范围。已修复匿名文本整词换行、混排最小宽度、拉伸框、`pre` 强制换行和动态移除分隔元素后的空白合并，并用第 134 轮浏览器两端各 369 个时点复核本轮原生记录。继续核验嵌套内容的分片内重排、交互说明与实际过渡时间及 6 项视觉文字差异。 | 检查所有分片和打印页，逐项核对 `break-after-line-order` 末行传播和红色说明的冲突；保留原始人工判定入口。 |
| 4 | 复核者按[逐项复核指引](../../flex-review-guide.md)打开 `build/flex-wpt/review136/index.html`，检查同版本 16 个视觉、8 个交互、13 个分页用例，逐项写下观察。重点核对[基线与下划线](../../flex-review-guide.md#两项基线用例的放大图)、3 组动画时点、line-order 首页红色和两组 multiline 次页红色。 | 导出 `flex-verdicts.json`，用 `--verdicts` 与新取证目录重跑；未判、证据不匹配和实际失败均保留。 |
| 5 | 对最终输入重跑 Windows、Linux、[macOS 原生回归和清单](../../flex-review-guide.md#macos-复跑)，核对浏览器级联、系统字体和渲染差异。 | 本地包 `build/flex-wpt/flex-macos-136.tar.gz` 只在 WSL2 验证了解包、脚本和 3,818 项投影输入指纹，不算 macOS 实测。需归档同版本完整报告和平台边界。只有第 4 节条件全部满足且 `full_inventory_accepted=true` 才完成验收。 |

[spec]: https://www.w3.org/TR/2025/CRD-css-flexbox-1-20251014/
[wpt]: https://github.com/web-platform-tests/wpt/tree/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-flexbox
[fraction]: https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-flexbox/flex-factor-less-than-one.html
