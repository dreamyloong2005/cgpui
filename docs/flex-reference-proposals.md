# Flexbox 三份参考页的独立对照

以下是针对 [固定 WPT 树](https://github.com/web-platform-tests/wpt/tree/ecc74141f71eda7b46d1ec2eb35d53f628ceb670/css/css-flexbox) 的本地复核提案。三个原始 URL 仍然失败。差异复现实验使用同一份原生程序输出，不改上游文件，也不导入 WPT 验收结果。

| 测试 | 原参考差异像素 | 提案差异像素 | 再偏移 1px |
|---|---:|---:|---:|
| flex-container-min-content-001.html | 1,680 | 0 | 56 |
| flex-container-max-content-001.html | 1,680 | 0 | 56 |
| flexbox-justify-content-horiz-004.xhtml | 4,548 | 0 | 64 |

2026-12-20 另行核对 [WPT master 快照 5370066e](https://github.com/web-platform-tests/wpt/tree/5370066e7aff6272898aa4304dd48f518bc6d53e/css/css-flexbox)。以上三份测试及各自的参考页共六个文件，SHA-256 与固定版本逐一相同。记录在 `build/flex-wpt/linux-133/upstream-check.json`。这只是文件比对，没有切换测试版本，也不代表上游已接受提案。

第 136 轮核对了第 128 轮实验副本中的 6 个原始文件，均与固定 WPT 输入逐字节一致。Windows 完整报告与 Linux 三组回放中的 3 条失败记录，除了单独实验的局部编号 `id`，所有字段都和当时的原始对照相同，包括几何、参考值和整页绘制摘要。此处是复核旧实验的适用范围，并未用提案替换本轮参考页。

## 建议上游复核的内容

1. [两个内在尺寸矩阵](flex-intrinsic-differences.md)。各 48 项，按 DOM 顺序从 1 编号。只改浮动参考块的内容尺寸。第 13、14、15 项的宽度依次取 `1ch / 0.4ch / 1ch`；第 35、37、38、39 项的高度依次取 `1em / 1em / 0.4em / 1em`。保留自动最小值、首选尺寸、flex-basis 和字体定义。第 35 项需要单独审查：4px 限制的是自动最小值，不能直接当作最大高度。
2. [横向溢出对齐](flex-right-difference.md)。容器右边缘 x=130。最后三组 `right` 在未实现智能保护的回退下，对应参考组的 `margin-left` 为 `85px / 33px / -22px`。建议上游把第三组的默认保护与显式 `unsafe right` 分开测试；这组的目标受 CSS Align 默认溢出保护影响。对照须覆盖 y≥600；原有效内容高 666px。若要求默认 800×600 可见，可把最后三组独立成页。

## 复现与边界

本地材料在 `build/flex-wpt/counterfactual128/`。三个子目录分别保留原始对照、提案、反例。以 `proposal.diff` 复查 17 处参考端差异；`mutant.diff` 相对原版给出负例。负例在提案上把两份第 14 格改成 0.5ch、第一组 right 改成 86px。三种输入生成的 123 条请求逐条相同，`streams/requests.txt` 只发给原生程序一次，`streams/report.txt` 交给相同的比较器逐组比对。`diagnostic.json` 保存结果。比较器仍要求几何与绘制同时匹配。单个候选参考匹配只能说明这些差异足以解释既有观测，不能代替规范裁决或跨浏览器验证。
