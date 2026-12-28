# B3 · 应用资源清单

[resource_manifest.py](../scripts/ci/resource_manifest.py) 根据一份显式 JSON 规格检查本地文件，输出版本化清单。它不遍历仓库、不下载或加载动态库、不复制文件，也不创建安装包。此处的 schema 1 与 [SDK](sdk-packaging.md) 和 [Component Lab 体积报告](component-lab-baseline.md) 分开维护。

## 本地盘点

例如，假设已在 `build/staging` 下自行准备 Windows 版 PDFium 和一个离线瓦片，另有可选的 PDF 示例尚未安装。创建 `build/resources.json`：

```json
{
  "schema": 1,
  "resources": [
    {
      "path": "lib/pdfium.dll",
      "source": "pdfium/windows/pypdfium2_raw/pdfium.dll",
      "component": "pdf",
      "platform": "windows",
      "backend": "any",
      "required": true,
      "load": "external",
      "license": "PDFium BSD-3-Clause; third-party notices pending review",
      "redistributable": false,
      "fallback": "Disable the PDF viewer and report that the provider is unavailable."
    },
    {
      "path": "tiles/0/0/0.png",
      "component": "maps",
      "platform": "any",
      "backend": "any",
      "required": true,
      "load": "bundled",
      "license": "Local map fixture, attribution and redistribution not reviewed",
      "redistributable": false
    },
    {
      "path": "samples/manual.pdf",
      "component": "pdf",
      "platform": "any",
      "backend": "any",
      "required": false,
      "load": "document",
      "license": "Local document for testing only",
      "redistributable": false,
      "fallback": "Offer a file picker."
    }
  ]
}
```

使用 Python 3.11 或更新版本，从仓库根执行：

```powershell
python -B scripts/ci/resource_manifest.py --spec build/resources.json --root build/staging --platform windows --backend dx12 --inventory --output build/resources.local.json
python -B tests/ci/resource_manifest_test.py -v
```

省略 `--output` 输出 JSON 到标准输出。指定时父目录必须存在；不覆盖既有文件，也不把缺失的输入文件写成报告。成功退出码 0，参数、规格或文件校验失败为 2。默认 **package** 模式下，以上规格因没有授权而失败。`--inventory` 仅允许本地盘点未获授权的文件，输出 `mode: "inventory"`，不免除其他校验，**不可作为发布授权或打包清单**。

## 规格约束

- 每个平台、后端组合单独给一份规格。目标为 `windows/dx12`、`windows/vulkan`、`linux/vulkan` 或 `macos/metal`。条目的 `platform`、`backend` 必须匹配对应参数或为 `any`；不匹配即拒绝，不会静默过滤。不检查 DLL 架构。已知的 [S1、S3–S5 外置 Shader](shader-targets.md)还核对本地文件与所选后端，`any` 或 `--inventory` 不免除检查。
- `path` 是运行时逻辑路径，`source` 是相对 `--root` 的本地路径，默认等于 `path`。两者只用正斜杠，不接受绝对路径、空段、点段、控制字符、Windows 保留名、流名、尾空格或尾点。对逻辑路径按 Unicode 规范化及大小写折叠检查重名和文件/目录冲突，缺失的可选项也占用路径。根及其下逐级拒绝符号链接和 Windows 重解析点；只读取普通文件。应使用可信、冻结的暂存目录，不抵御并发恶意换档。
- `component` 与 `license` 必须为非空单行文字。`redistributable` 必须是布尔值；默认模式逐项要求 `true`，包括可选项和外部依赖。该值应来自独立许可审查，工具只核对声明。需随附的许可、第三方告知文件也应逐项列出。不要为通过检查而擅自改成 `true`。
- `load` 为 `bundled`（随包）、`external`（外部提供）、`on-demand`（按需取得）或 `document`（动态文档）。`required` 是本次检查的必需性，必须为布尔值。必需项缺失总是失败。所有可选项和非随包项都要求非空 `fallback` 说明；它是失败处理说明，不执行命令、不自动打开 URL，也不证明运行时已实现回退。
- 可选的 `size`（非负整数字节）和 `sha256`（64 个小写十六进制字符）必须成对提供。存在文件与预期不符即失败；适用于已知的外部包或首用下载。规格采用 UTF-8；拒绝重复 JSON 字段及未知键。

## 如何读结果

输出 `kind: "cgpui.resource-manifest"`，含 schema、模式、目标和按逻辑路径排序的 `resources`，不输出本机源路径。文件状态 `present` 带实测 `size` 和 `sha256`；`missing-optional` 的两个实测值为空，若有声明值则放在 `expected`，不能误作已下载校验通过。

| `totals` 字段 | 口径 |
|---|---|
| `declared / present / missing_optional` | 声明、实到及缺失可选项的数量 |
| `bundled_bytes` | 仅实到随包文件；不是归档下载量 |
| `present_bytes`、`present_bytes_by_load`、`present_bytes_by_component` | 以每个逻辑文件为单位计实到字节，分别按加载方式和组件分账 |
| `distinct_present_bytes` | 相同 SHA-256 的内容只计一次，仅用于发现重复，不能直接当作可节省字节 |
| `complete_bytes` | 实到量加缺失可选项的预期长度；存在未固定长度的缺失项时为 `null` |

[Linux Studio 独立预设](size-experiments.md#linux-studio-独立预设)在报告的 `runs.first.variants.gc.bundle.resources` 下保存本地清单。PDFium 为 `external` 8,271,176 B，300 页样本为 `document` 1,249,154 B，均未获再分发确认。此处 `bundled_bytes=0` 表示没有随包的清单资源，不代表运行目录为空；主程序和符号包由同级的 `runtime`、`symbols` 分别计量。

[离线地图 ZIP](maps.md#本地-xyz-归档)按 `document` 盘点整份文件，不把内部 PNG 逐个重复计入。第 30 轮 Python 标准库逐项核对 320 张 PNG，数据合计 182,171 B，计入 ZIP 结构后文件 212,696 B。Windows DX12 / Vulkan、Linux Vulkan 三种目标声明的清单均记 `bundled_bytes=0`，未授权的 package 模式均拒绝。这里只校验目标声明和本地样本，不表示三个运行环境都完成了分发验证。见 `build/devtools/r5/c7-{inventory,package}-*-30.*`。

[矢量地图样本](maps.md#本地矢量瓦片)没有容器，按 `z/x/y.mvt` 分别记录大小和 SHA-256。第 37 轮三个目标声明各有 320 条 `document`、61,632 B、随包 0 B；未授权时 package 模式都拒绝首张。规格与输出：`build/devtools/r5/c7-resource-spec-37.json` 和 `c7-inventory-*-37.json`。合成数据不授权替换为商业数据。HTTP 源只用内存，不把在线内容当作随包瓦片或离线使用许可。

总量只覆盖列出的资源。未声明文件不会被发现，动态文档样例不能代表用户的全部数据。发布前还须比对实际分发目录、验证外部依赖与回退，并另测主程序、压缩包及符号；不能据此宣称已完成 [B3](superpowers/plans/2026-12-18-makepad-performance-size.md) 的字体裁剪、Shader 去重或发布验收。
