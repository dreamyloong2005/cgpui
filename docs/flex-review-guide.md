# Flexbox 人工复核指引

适用版本：Windows `snapshot-563b3e646903.json`，对应 [验证记录](flex-conformance.md) 中的 `build/flex-wpt/review136/index.html`。下表按 **index.html 的序号** 排列，点文件名进入图册。图册会重新编号，以文件名为准。所有项目都需要人看完原始说明和画面再判断。以下是定位用的测量记录；复核表中没有预填结论。

## 优先检查

| 序号 | 原始要求和检查方法 | 此次观测 |
|---|---|---|
| 01、02 | `align-self-006/010`：放大原图，检查四组 a 的下划线是否水平连续，尤其是字号交界处。 | 四段基线均约 35.8px；下划线从 y=38、37、40、38px 开始。基线一致不能证明下划线也连续。 |
| 16 | `break-after-line-order`：说明要求预览中没有红色。核对黄色行下方和分页位置。 | 打印仅一页，320×32 纯红。按 order 排序后，带 break-after 的红色行是末行，断点传播至容器之后。 |
| 18、23 | `break-after-multiline`、`break-before-multiline`：原文 “There should not be any red in fullscreen or print preview” 没有限定首页。两页都需看。 | 打印样式显式将第二行的两个项目着红。断点在 y=99；两例首页均无纯红，次页各有 10,240 个纯红像素。 |
| 27 | `flex-shrink-transitions-invalid`：说明要求悬停立即切换，任何延迟都算失败。看 1ms 帧和第二组静态对照。 | 声明 4s，1ms 时蓝块宽约 80.004px，结束时 128px。 |
| 29 | `flex-transitions`：初态对照右图；悬停 1 秒多后对照左图。 | 声明 4s，1001ms 蓝块宽约 162.019px，结束时约 223.776px。 |
| 30 | `order-transitions-2`：悬停 1 秒多后对照第二组蓝块位置。 | 声明 10s，1001ms 蓝块仍在 x=128，结束时 x=0。 |

## 两项基线用例的放大图

本地 `build/flex-wpt/linux-136/underline.html` 提供 4 倍局部放大和原图链接，`underline.json` 记录各图的来源、摘要和行号。006 在子项上设 `align-self: baseline`，010 由 `align-self: auto` 采用容器的 `align-items: baseline`。同一平台、同一渲染程序内，两项的 PNG 逐字节相同。

以黑框上沿为 y=0，按 20、10、30、15px 字号从左到右排列。每个项目宽 30px，只取中央 12px，记录这 12 个像素全部呈蓝色（B − R > 100）的行，避免把相邻项溢出的字墨当成下划线。原生行号另与绘制指令核对。

| 图像 | 四段基线 y（px） | 四段蓝线所在行（含端点） |
|---|---|---|
| Windows 原生 | 均约 35.8 | 38、37、40–41、38 |
| Windows Chrome 158 | 未测 | 37–38、37、38–40、37 |
| Linux 原生 | 均约 28.8467 | 30、29、30、29 |
| Linux Chromium 158 | 未测 | 30–31、30、31–33、30 |

原生数据取自第 136 轮，浏览器截图取自第 134 轮，均已核对固定版源文件和图像摘要。四组图都没有横跨四段的同一条蓝色像素行。请按原文观察交界处；这不是自动判定规则。

## 三个交互用例的时间对照

在测试副本里只把 `div:hover` 换成类选择器，用 Chromium 的 Web Animations API 暂停 CSS 过渡，逐项设置 `currentTime` 读取目标矩形。Windows Chrome 158.0.8127.108 与 Linux Chromium 158.0.8127.36 各采 369 个时点。以下是诊断信息，不模拟实体鼠标，不作为原生布局输入或签署结论。

| 序号 | 浏览器观测 | 复核重点 |
|---|---|---|
| 第 27 项 | 两端在 1ms 时 `flex-shrink` 均为 0.9999，蓝块宽 80px；4000ms 时为 0、128px。 | 有 4 秒过渡，不能根据终态图判定“立即切换”。 |
| 第 29 项 | 1001ms 时两端宽度均为 162.015625px；4000ms 时 Windows 223.75px、Linux 218.734375px。 | 初态、1 秒后以及终态分别与原文指定的左、右对照比较，注意字体。 |
| 第 30 项 | 两端 1001ms 仍是 `order:0`、x=128。2900ms 时仍在原位，2950ms 已是 `order:-1`、x=0。 | 原声明为 10 秒，不能把 1 秒多时的画面当作终态。 |

浏览器原始数据采于第 134 轮，已按固定源文件摘要复核，再与第 136 轮原生画面配对。副本位于 `build/flex-wpt/linux-136/timeline-{Windows,Linux}.json`。与本机浏览器逐时点比对原生蓝块矩形，第 27 项的最大分量差在两端均约 0.0124px，第 29 项在 Windows 约 0.0260px、Linux 为 1.28125px，第 30 项均为 0。详见同目录 `timeline-compare136.json`。这些差值不是通过阈值，尤其不能用终态一致替代按说明要求的时点检查。

## 跨平台看图

本地 `build/flex-wpt/linux-136/index.html` 并排展示两端证据。第 01、02、06、08、10、11 项的几何数据有差异。第 01、02 项请分别看每个平台同一张图内的下划线；第 06、08、10 项在各自平台逐对比较 A/B/C 面板的文字与背景；第 11 项核对标点位置与换行。不要用两台机器间的图片哈希是否相同判断这些用例。Windows 复核表的结论只绑定该表对应的原生证据。

## 其余项目

| 序号 | 需要核对的画面 |
|---|---|
| 03 | 高度动画连续往返时应看到绿色矩形。101 个离散采样均有绿色，无纯红；检查循环衔接。 |
| 04、05、07、09 | 1、2、3 正序列在左上、逆序列在左下、正序行在左上、逆序行在右上。相邻 50px 方块间距均为零，逆序的物理顺序为 3、2、1。 |
| 06、08、10 | 每项的两个 A/B/C 面板逐对比较，包括文字和背景。每对原生 PNG 摘要相同。 |
| 11 | 核对连续文字 `First,Second,Third`，包括标点和是否换行。 |
| 12–15、19–22 | 检查屏幕与打印图，区分说明标题中的 fail 和测试内容中的 fail，按每项原文核对适用页。 |
| 17、24 | 这两条说明限定打印首页。首页纯红为 0，次页分别有 10,240 和 13,824 个纯红像素。第 24 项还要查首页的 fail 字样。 |
| 25、26、28、31 | 初态与左侧对照比较，悬停 4s 与右侧对照比较。检查 25 的文字换行、26 的蓝块增宽、28 的蓝色消失、31 的重排和文字位置。七个悬停用例移出后的采样图均恢复初态。 |
| 32–36 | 在 200×200px 容器里，三个 30px 宽的项目应同高。居中左右空 55px；靠右、靠左各在另一边空 110px；around 边缘约 18.33px、内部约 36.67px；between 边缘 0、内部 55px。 |
| 37 | 蓝块在左、橙块在右，均为 150×100px。检查接缝及红色是否露出。 |

## 同版本复验

在表中填写复核人和每个已判项目的具体观察，无法判定的项目保留待复核。离开页面前导出 `flex-verdicts.json`。在仓库根目录执行下列命令，按实际位置调整导出文件路径。每次使用新目录。旧快照缺失时要重新采集并核对，不能把旧记录套到其他输入上。

```powershell
$base = (Resolve-Path 'build/flex-wpt').Path
$verdicts = (Resolve-Path './flex-verdicts.json').Path
$upstream = Join-Path $base 'ecc74141f71eda7b46d1ec2eb35d53f628ceb670/upstream'
$run = 'review136-replay-' + (Get-Date -Format 'yyyyMMdd-HHmmss')
Push-Location (Join-Path $base 'frozen136')
try {
    python -B scripts/dev/flex_wpt.py --wpt-root $upstream --verdicts $verdicts `
        --review-dir (Join-Path $base $run) --report (Join-Path $base "$run.json")
} finally {
    Pop-Location
}
```

核对报告中的 `human_decisions`、各项状态和 `full_inventory_accepted`。签署记录只影响已核对的人工项目；三项自动参考差异另见[参考页复核提案](flex-reference-proposals.md)。

## macOS 复跑

第 136 轮本地测试包 `build/flex-wpt/flex-macos-136.tar.gz` 包含**未提交的项目源码**，仅供授权的 Apple Silicon 机器验证，不是发布包。SHA-256 为 `f67847c25aa58bac771b22524a94f811d7963696298f8a569a51e67c598130af`。准备好 [macOS 构建依赖](platform-dependencies.md)、mcpp ≥ 2026.11.21.1、Python ≥ 3.11、支持 `--no-lazy-fetch` 的 Git 和 Chrome 或 Chromium。在仓库以外的新目录执行：

```sh
shasum -a 256 flex-macos-136.tar.gz  # 核对上面的摘要后再解包
tar -xzf flex-macos-136.tar.gz
cd flex-macos-136
python3 -B verify.py
python3 -B verify.py --run
```

第一条 Python 命令只校验文件。第二条在测试副本内初始化空 Git 元数据、运行原生 Flex 回归与无过滤 WPT 适配器，默认下载固定的上游输入。已有完整的固定版本时可追加 `--wpt-root /path/to/wpt`。查看 `build/mac-results/` 的日志、退出码、`wpt.json`、`origins.json` 与 `review/`，不要移用 Windows 的复核结论。复跑使用新目录。

包内恢复了 Apple 工具链接和可执行权限，6 个脚本的行尾改为 LF。原生源码和用例字节未变。脚本不携带仓库历史，报告中的 `head` 因此为空；原工作区及变换清单见 `inputs.json`。WSL2 解包后校验了 3,912 个文件和链接、3,818 项输入的投影指纹 `6be895295d51`、脚本语法以及非 macOS 主机拒绝运行的行为。**尚未在 macOS 上编译或执行测试。**
