# 横向 Flex 溢出：`justify-content: right`

固定版本的[测试页][test]和[参考页][ref]在默认 800×600 视口内图像一致，但最后三行的首项横坐标不同。**保留整页检查失败**。原生尺寸与位置回归单独执行，不代替 WPT 判定。

## 缩减与对照

只保留最后三组横排、从左到右的 Flex 容器。左边界 x=100，内容宽 30，项目的 `flex: 0 0 …` 不允许收缩。按 [Flexbox §9.5][main]，按项目外边距盒的总宽分配剩余空间。a 的外宽是 35 + 4 内边距 + 6 边框 = 45；b 是 40 + 4 内边距 + 8 外边距 = 52；c 是 45 + 4 边框 + 6 外边距 = 55。首项左外边距为零，右对齐时它的边框盒起点就是 `130 − 总外宽`。

| 组号 | 页内 y | 项目 | 总外宽 | 原生 `right`、`unsafe right`、`flex-end` 的 x | 原生 `safe right` 的 x | 参考页 x |
|---|---:|---|---:|---:|---:|---:|
| 25 | 600 | a | 45 | 85 | 100 | 100 |
| 26 | 622 | a、b | 97 | 33 | 100 | 100 |
| 27 | 648 | a、b、c | 152 | −22 | 100 | 0 |

三个项目的边框盒宽度为 45、44、49，相对首项的横向偏移是 0、50、100，均与参考页相符。把容器加宽到 180，`safe right` 的三组首项 x 变成 235、183、128，表明安全回退只在溢出时触发。

[CSS Align §4.1][right] 要求 `right` 在这里对齐右边缘。[§4.4][safe] 区分显式 `safe` 和 `unsafe`。[§4.4.1.3][default] 规定，对于这里的非滚动 Flex 容器，未实现智能溢出保护的实现对省略安全关键字的 `justify-content` 使用 `unsafe`。CGPUI 当前走这条路径。若按智能保护计算，假设最近可滚动祖先的可达左界为 x=0，只有第三组需要移到 x=0，前两组仍应在 85、33。固定参考页以普通行内块和 `margin-left: 100px / 100px / 0px` 定位，三组结果与上述任一模式均不完全相符。这里没有验证智能保护的实现。

## 视口与整页证据

从默认上边距 8 开始，每组三行占 `(18 + 4) + (22 + 4) + (22 + 4) = 74` 像素。前八组把第一行 `right` 推到 `8 + 8 × 74 = 600`，正好在默认视口外。

- 本地归档 `snapshot-635adf5d629f.json` 中该用例的 `viewport_ink` 在 800×600 内不同像素为 0；`viewport.different_panels` 为 25、26、27，整页边框盒的最大位置差为 67 px。
- 新的 `snapshot-682921a76a9c.json` 在相同原生绘制流上对比全部纵向内容：默认视口无差异，`document_ink` 的 800×666 画面差 4,548 像素，首个不同像素为 (85, 600)。
- `snapshot-5ace3197fb04.json` 也逐面板比较未裁剪溢出范围，25、26、27 组分别差 624、2,596、1,724 像素。面板保留 x<0 的内容，像素差之和不是整页差异数。其余 402 个横排、竖排和纵向面板均匹配。
- 独立 Chrome 158 截图（`build/flex-wpt/viewport93/`）在 800×600 内无差异；800×700 时共 4,572 个像素不同，落在 y=600–665。此数来自浏览器图像，不能充当 CGPUI 整页像素结果。
- 第 134 轮另用本地 HTTP 服务直出固定 XHTML。Windows Chrome 158.0.8127.108 与 Linux Chromium 158.0.8127.36 各自与参考页配对，均复现默认视口 0、加高视口 4,572 个差异像素，范围同为 y=600–665。截图和源文件摘要见 `build/flex-wpt/linux-134/browser-{Windows,Linux}/`。

## 复跑

```powershell
./scripts/dev/test.ps1 -p tests/ui flex_layout_css_test
python -B scripts/dev/flex_wpt.py --filter flexbox-justify-content-horiz-004.xhtml
```

[原生回归](../tests/ui/flex_alignment_right.hpp)用同一棵树逐个添加项目，依次修改声明和容器宽度；第二条命令运行固定参考对照，当前预期报告整页差异。浏览器复核时分别打开两个 XHTML 文件，在相同缩放、设备像素比 1 下保存 800×600 和 800×700 的视口截图，按同尺寸配对比较。

[test]: https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-flexbox/flexbox-justify-content-horiz-004.xhtml
[ref]: https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-flexbox/flexbox-justify-content-horiz-004-ref.xhtml
[main]: https://www.w3.org/TR/2025/CRD-css-flexbox-1-20251014/#main-alignment
[right]: https://drafts.csswg.org/css-align-3/#valdef-justify-content-right
[safe]: https://drafts.csswg.org/css-align-3/#valdef-overflow-position-safe
[default]: https://drafts.csswg.org/css-align-3/#auto-safety-default
