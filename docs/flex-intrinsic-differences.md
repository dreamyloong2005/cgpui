# 两组单项 Flex 内在尺寸用例

固定 WPT [min-content][min]、[max-content][max] 各有 48 格。
在 `snapshot-635adf5d629f.json` 中，两组各有 7 格几何差异、1,680 个像素不同。
用同一原生测试程序只回放这 14 个单项容器，两次都复现了归档的全部矩形。
下表按文档顺序从 1 编号；报告 `mismatched_cells` 从 0 编号。
尺寸均为主轴 CSS px，首选尺寸为行的 width 或列的 height。

| 格 | 方向 | flex-basis | 首选尺寸 | 自动最小值 | 最终内容 | 子项边框盒 | 容器 | 参考容器 |
|---|---|---:|---|---:|---:|---:|---:|---:|
| 13 | 行 | 2 | auto | 10 | 10 | 20 | 30 | 22 |
| 14 | 行 | 2 | 4 | 4 | 4 | 14 | 24 | 22 |
| 15 | 行 | 2 | min 用 15；max 用 40 | 10 | 10 | 20 | 30 | 22 |
| 35 | 列 | 20 | 4 | 4 | 10 | 20 | 30 | 24 |
| 37 | 列 | 2 | auto | 10 | 10 | 20 | 30 | 22 |
| 38 | 列 | 2 | 4 | 4 | 4 | 14 | 24 | 22 |
| 39 | 列 | 2 | 15 | 10 | 10 | 20 | 30 | 22 |

每项均为 `flex: 0 1 <basis>`，不滚动，无首选宽高比。10px Ahem 下行内
`X X` 的 min/max-content 宽度分别为 10/30，列内 `X` 的两种高度均为 10。
每侧的 padding 3、border 2、margin 5 使边框盒和容器分别比内容多 10 和 20。

## 规范推导

先按[兼容算法][compat]计算单项贡献。两种算法在这些格子的结果相同；
[CSSWG #8884 的决议][resolution]将理想算法定位为非规范性说明，以下只用它交叉核验。

- **13–15、37–39**：[§4.5][floor] 将非替换项的内容最小值 10 限制在确定的首选尺寸以内。
  2px 的 flex-basis 不属于首选尺寸。根据[编辑草案 §9.9.3][ed]，不可增长项的贡献先受基准尺寸限制，
  **再**由主轴最小值和最大值约束。因此基准 2 不能让内容小于 10、4、10。
  [§9.7][resolve] 中假想外尺寸之和等于容器内部尺寸，使用收缩因子；
  基准小于假想尺寸，故立即按假想尺寸冻结。
- **35**：4px 首选高度把自动最小值降至 4，但并未设置最大高度。
  按 [CSS Sizing §5.1][sizing]，求内在尺寸时假设首选高度为自动，单行 X 仍为 10px。
  [§9.9.3][contrib] 取 `max(10, 4) = 10`，20px 的基准上限不生效。
  单项按[理想算法][ideal]的收缩分数为 `(10 - 20) / (1 × 20) = -0.5`；
  得到 10，最终布局也从 20 收缩到 10。
- 2025 年发布稿的 §9.9.3 没有编辑草案的基准上限步骤；对于这里的 2px 基准，
  理想算法中的正差值乘以增长因子 0，基准再受主轴最小值限制，仍得到表中的结果。

参考页里指定尺寸的是普通块。即使文字溢出，指定的 0.2ch 宽度或 0.2em 高度仍是 2px；
再计入边框、内外边距，外尺寸就是 22px。第 35 格的 0.4em 同理得到 24px。
所以差异出在参考页指定的尺寸与测试侧 Flex 计算的尺寸之间。

## 浏览器独立对照（2026-12-20）

用仅提供这几份固定源文件和 Ahem 资源的本地 HTTP 服务，分别运行 Windows Chrome 158.0.8127.108 和 Linux Chromium 158.0.8127.36。截图使用原文件，800×600、设备像素比 1；几何读取另在副本中等 `document.fonts.ready` 后比较容器与子项的相对矩形。两种数据均不进入 CGPUI 布局算法。

| 环境 | min 几何不同格数 | min 不同像素 | max 几何不同格数 | max 不同像素 |
|---|---:|---:|---:|---:|
| Windows Chrome | 25 | 7,074 | 23 | 10,748 |
| Linux Chromium | 31 | 7,064 | 29 | 10,668 |
| CGPUI 原生对照 | 7 | 1,680 | 7 | 1,680 |

每列按各自的测试页与参考页配对。截图按每段 24 格、min 每行 15 格、max 每行 9 格定位。两个浏览器出现像素差异的格号相同，分别是 25 格和 23 格，都包含上述七格。Linux 两组各多出的 6 格矩形差只有 1/64px，未表现为截图差异。Windows 两个参考页的 96 格相对矩形均与原生对照相同，Linux 各前 24 格参考宽度比原生少 1/64px。

第 35 格不能按“跟浏览器一致”解释：两端浏览器的容器高均为 40px，CGPUI 为 30px，固定参考为 24px。第 13–15 格 Windows Chrome 给出的 30、24、30 则与 CGPUI 一致。浏览器差分只能定位分歧，不能代替 §9.9 的规范判断。原始图像、加载资源哈希和各格对照见 `build/flex-wpt/linux-134/` 下的 `browser-Windows/`、`browser-Linux/`、`browser-cells.json` 和 `matrix-compare134.json`。

## 独立对照与复跑

[原生回归](../tests/ui/flex_intrinsic_matrix_cases.hpp) 用三个 10px 相邻浮动块保留行的
10/30 主轴贡献，用单个 10px 方块保留列的高度。只检验容器主轴、子项边框盒与起始边距，
不以方块的交叉轴换行替代 WPT 的实际文字和像素。每次改变约束后再恢复原值并重新布局。

1. 给子项主轴显式设置最小值 0：每组 6 个小基准格的容器变为 22；第 35 格仍为 30。
2. 只给第 35 格增加 `max-height:4px`：容器变为 24。原用例只有 `height:4px`。
3. 单独移除所有外边距、边框、内边距：两组原生回放中的容器尺寸均减 20，内容尺寸不变。

从仓库根目录执行：

```powershell
./scripts/dev/test.ps1 -p tests/ui flex_intrinsic_test
python -B scripts/dev/flex_wpt.py --filter 'flex-container-m??-content-001.html'
```

第一条检查规范推导及约束变更，第二条保留固定参考断言。以上对照不调整上游输入；
两项 WPT 应继续按实际比较结果报告。是否修订参考页尚需上游确认。

[min]: https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-flexbox/flex-container-min-content-001.html
[max]: https://github.com/web-platform-tests/wpt/blob/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-flexbox/flex-container-max-content-001.html
[floor]: https://www.w3.org/TR/2025/CRD-css-flexbox-1-20251014/#min-size-auto
[resolve]: https://www.w3.org/TR/2025/CRD-css-flexbox-1-20251014/#resolve-flexible-lengths
[ideal]: https://www.w3.org/TR/2025/CRD-css-flexbox-1-20251014/#intrinsic-main-sizes-ideal
[contrib]: https://www.w3.org/TR/2025/CRD-css-flexbox-1-20251014/#intrinsic-item-contributions
[ed]: https://drafts.csswg.org/css-flexbox-1/#intrinsic-item-contributions
[compat]: https://drafts.csswg.org/css-flexbox-1/#intrinsic-main-sizes-compat
[sizing]: https://drafts.csswg.org/css-sizing-3/#intrinsic-sizes
[resolution]: https://github.com/w3c/csswg-drafts/issues/8884#issuecomment-5512931957
