# B2 · Windows 与 Linux 体积实验

不改变默认 Release。Windows 比较[模型编译开关](#复现)、[桌面链接与外置符号](#windows-桌面链接与外置符号)、[全图编译参数](#windows-全图编译参数)、[SVG 归档](#svg-按需归档)和[原生窗口](#windows-窗口对照)；Linux 对照[段回收与归档](#linux-段回收与归档)，并验证 [Studio 独立预设](#linux-studio-独立预设)。可执行文件和单文件压缩量均不代表完整交付包。

## 复现

需要 Windows x64、MSVC、mcpp 2026.12.13.2、PowerShell 7 和 Python 3.11+。从仓库根目录运行；输出父目录需存在，子目录必须不存在。新目录建议放在忽略的 `build/` 下。

```powershell
python -B tests/ci/size_workspace_test.py
python -B scripts/dev/size_tools/compare_models.py build/b2-check
```

[比较脚本](../scripts/dev/size_tools/compare_models.py)在同一隔离源码副本中顺序调用 `scripts/dev/build.ps1`。选择模型和其既有测试入口，不给它们链接无关窗口库：

- [百万点分桶](../tests/charts/buckets_test.cpp)：Series、按列可见几何和独立全量扫描对照。
- [万块增量](../tests/markdown/incremental_test.cpp)：文档、块与行索引、跨段围栏、随机替换后整篇重解析对照。

按模块和文件名逐项核对编译单元及出现次数，拒绝遗漏、重复或同名错包。确认当前九个实际编译单元均使用 `/MT /DNDEBUG`，逐组检查优化开关和生成的链接命令配置。每次构建后把编译数据库、Ninja、日志、EXE 和可用的 map 放到 `evidence/<profile>/`，避免被下一组重写。各二进制均从独立证据目录运行，不拷贝 mcpp 默认暂存的运行库 DLL。先预热一次，随后正反交错运行 11 次。失败中止；原始时间及大小记录在 `evidence/results.json`。编译数据库、map 与日志含本地路径，仅供本机排查。

## 2026-12-21 Windows x64 / MSVC 19.44

| 组 | 有效变化 | 百万点 EXE 字节 / 进程中位 ms | 万块 EXE 字节 / 进程中位 ms |
|---|---|---:|---:|
| release | 标准 `/O2` | 280,064 / 76.42 | 288,768 / 59.07 |
| ship-base | `/O2` + `/MAP` | 280,064 / 75.67 | 288,768 / 58.45 |
| ship-size | 对 base 仅改 `/O1` | 272,896 / 78.74 | 280,576 / 61.38 |
| ship-gw | 对 base 仅加 `/Gw` | 280,064 / 76.84 | 288,768 / 58.47 |
| ship-lto | 对 base 加 `/GL` + `/LTCG` | 279,040 / 73.58 | 289,280 / 60.07 |

这轮没有改变异常、RTTI、安全检查或 ABI。MSVC 的 [O1 / O2](https://learn.microsoft.com/en-us/cpp/build/reference/o1-o2-minimize-size-maximize-speed) 已含函数级打包；非调试链接已有 [REF、ICF 默认值](https://learn.microsoft.com/en-us/cpp/build/reference/opt-optimizations)，不重复计功。

- 与 base 比，`/O1` 分别少 **7 KiB、8 KiB**。按 [PE 节解析](../scripts/ci/size_tools/windows.py)复核，两个 EXE 的 `.text` 均少 5,632 B，`.rdata` 分别少 1,024 / 2,048 B，`.pdata` 均少 512 B。进程中位时间反而都略长。该计时含启动、数据生成、独立验证和退出，不是算法微基准或 UI 帧耗时。
- `/Gw` 在这两个程序上未改变 EXE 文件大小。LTO 分别少 1,024 B、多 512 B。不能假设任何一个开关对所有消费者都有利。
- 实测记录在 `build/b2-models-first/evidence/`。原始字节包含测试入口与 CRT，不能据此公布桌面包缩减百分比。**不修改默认构建。**

## 万块增量模型复测

2026-12-22，Windows x64，第 51 轮。旧清单未跟上块解析的新依赖，现补入 [Markdown 表格](../src/markdown/table.cpp)和 [UTF-8 校验](../src/core/utf8.cpp)。万块用例包含多行列表上下文对增量收敛的影响。下表为同一份源码和测试入口下的组间对照，不与上次跨版本计算提速或增量。

| 组 | 百万点 EXE 字节 / 进程中位 ms | 万块 EXE 字节 / 进程中位 ms |
|---|---:|---:|
| release | 280,064 / 96.12 | 290,304 / 81.66 |
| ship-base | 280,064 / 96.02 | 290,304 / 82.49 |
| ship-size | 272,896 / 96.00 | 281,600 / 87.92 |
| ship-gw | 280,064 / 95.91 | 290,304 / 83.42 |
| ship-lto | 279,040 / 95.70 | 290,304 / 82.45 |

相对 ship-base，`/O1` 分别少 **7,168 / 8,704 B**，但万块进程中位时间增加约 6.6%。`/Gw` 未改变大小，LTO 只缩小了百万点程序 1,024 B。计时包含启动、样本生成、正确性验证与退出；不是 UI 耗时。保留默认 Release。原始记录 `build/b2-c5-51/evidence/results.json`。

## 真实桌面组

```powershell
python -B scripts/dev/size_tools/workspace.py build/b2-desktop --dry-run
python -B scripts/dev/size_tools/workspace.py build/b2-desktop
```

[生成工具](../scripts/dev/size_tools/workspace.py)仅复制指定源码目录与清单，排除已有构建产物、用户数据、VCS 目录及常见本地凭据文件名。它不构建、不清理、不修改原工作区。在副本内先把打印的命令中 `--profile ship-base` 换成 `--release` 跑标准基线，再按打印的四组命令构建，每组保留证据。桌面分组显式选入 C 依赖 plutovg，需核验 C 与 C++ 全部命令、出包依赖、DPI 和后端一致性。下节固定 Release 对象，只变链接选项。该手工五组方案与后面的 [Windows 四组同版实建](#windows-四组同版实建)不同。**成对交互性能、干净系统运行、安装目录与完整交付物体积仍待验证。** 独立 `/Z7` 实验见[优化版外置符号](#windows-优化版的外置符号与源码行)。

## Windows 桌面链接与外置符号

2026-12-23，第 743 轮。**14 个目标显式启用 `/OPT:REF,ICF /INCREMENTAL:NO` 相对普通 Release 均节省 0 B**，仅归一化链接时间戳后逐字节相同。未用代码回收和相同函数折叠已经生效，不再把它们算作新的瘦身方案。

按 [Studio 的说明](studio.md#查看链接器实际保留的符号)准备 x64 开发者 PowerShell，另需 PATH 中的 `llvm-symbolizer.exe`。本次 MSVC 19.44.35230、mcpp 2026.12.13.2、LLVM 21.0.0git。以下两种模式任选其一，每次使用 `build/` 下的新目录，不并行改写同一构建树。

```powershell
# 只构建、重链、核验符号，不启动示例。
python -B scripts/ci/studio_msvc.py build/b2-msvc

# 或：先按 Studio 文档配置 CGPUI_PDFIUM、CGPUI_PDF_FIXTURE、CGPUI_MEDIA_FILE 绝对路径。
$env:CGPUI_TEST_AUDIO = '1'
python -B scripts/ci/studio_msvc.py build/b2-msvc-windows --runtime
```

[入口](../scripts/ci/studio_msvc.py)调用一次仓库 Release 构建。按[编译数据库](../scripts/ci/size_tools/studio_msvc_inputs.py)核对每个对象的源文件、所属目录、工具路径及 `/MT /O2 /DNDEBUG`。14 条链接边共引用 18,998 次，去重为 1,566 个 C++、11 个 C 对象，共 175,972,035 B。[矩阵](../scripts/ci/size_tools/studio_msvc_matrix.py)在重链前后复核构建图、工具、对象与原始 EXE 的哈希；不是干净重编译。

[每组](../scripts/ci/size_tools/studio_msvc_link.py)保留对象和显式库的原顺序，加 `/MAP`。release 组先检验重链结果，再保留并运行 mcpp 原始 EXE。其余五组全部禁用增量链接，按下表显式指定两个选项；pdb 组另加 `/DEBUG:FULL /PDBALTPATH:%_PDB%`，避免调试链接改变 REF / ICF 默认值或在 RSDS 中写入绝对路径。

| 组 | REF | ICF | 空窗 EXE（B） | Studio EXE（B） | Studio MAP 函数行 / 不同地址 / 共享地址 |
|---|---|---|---:|---:|---:|
| release | 默认 | 默认 | 2,016,256 | 3,345,408 | 12,678 / 9,293 / 995 |
| none | 关 | 关 | 8,496,128 | 10,483,712 | 94,263 / 90,585 / 300 |
| ref | 开 | 关 | 2,190,848 | 3,647,488 | 12,678 / 12,565 / 113 |
| icf | 关 | 开 | 6,375,424 | 7,838,720 | 94,263 / 32,584 / 6,551 |
| both | 开 | 开 | 2,016,256 | 3,345,408 | 12,678 / 9,293 / 995 |
| pdb | 开 | 开 | 2,016,768 | 3,345,920 | 12,678 / 9,301 / 998 |

Studio 从两项全关开始，先开 REF 少 6,836,224 B，再开 ICF 少 302,080 B；逆序分别少 2,644,992 和 4,493,312 B。两条路径合计都是 7,138,304 B，**不能相加两个单开差值**。关掉 ICF 仍有共享地址；MAP 行数既不是唯一函数数，也不是字节数。84 个 PE 的直接导入集合逐项与各自 Release 一致，不代表所有动态加载依赖相同。

外置符号使 EXE 比 both 组多 0–1,024 B。Studio 多 512 B，**另有 15,757,312 B 的 PDB**，需与用户下载的 EXE 分开计量。[校验器](../scripts/ci/size_tools/studio_pdb.py)核对 PE 的 RSDS 名称、GUID、age 和 MSF 7 的 PDB 信息流。[独立查找](../scripts/ci/size_tools/studio_msvc_symbols.py)从 MAP 取地址，不从 PDB 反选；隔离目录缺 PDB 时必须失败，放入同名 PDB 后，14 个 main 和 Studio 两个程序各自的 DockHost::paint、Panels::paint 共 18 个名称精确匹配。对象未带 `/Z7` 或 `/Zi`，位置均为 `??:0:0`。**只能恢复公共符号名，不能证明源码行、栈展开或真实崩溃定位。**

本机 `build/devtools/r5/b2-743/all2/` 的 Studio 单次诊断重链如下。时间从创建子进程前到等待退出，只读本次 `link.exe` 的峰值；不含编译、压缩或符号查找。单 EXE ZIP 不带 PDB、媒体、PDFium 或 MAP。其他项目同时编译，不作性能门槛。

| 组 | EXE ZIP（B） | 重链 ms | 峰值工作集 MiB | 峰值提交 MiB |
|---|---:|---:|---:|---:|
| release | 1,575,183 | 976.87 | 445.96 | 293.19 |
| none | 4,191,785 | 782.93 | 352.86 | 196.09 |
| ref | 1,659,109 | 814.11 | 384.85 | 231.06 |
| icf | 3,583,454 | 1,093.14 | 492.71 | 334.09 |
| both | 1,575,183 | 919.78 | 445.95 | 293.17 |
| pdb | 1,575,334 | 3,793.92 | 584.59 | 458.34 |

强化来源与回放校验前后各跑了一次。复核 `all1` 与 `all2` 的构建图、工具、对象和链接参数一致；不生成 PDB 的 70 个 PE 在各自组内跨轮归一化哈希一致。14 个 PDB 的探测地址和名称逐项一致，但其中 4 个文件的大小各变化 8,192 B。不可据此声称符号文件可逐字节复现。

`--runtime` 使用[可信夹具](studio.md#配置-pdf-和视频)和静音输出，实际打开 DX12、Vulkan 窗口。每后端、每组各启动 11 个示例到首帧退出、1 个 Studio 联合探针、2 个图像程序，共 168 个进程。图像程序在 Intel(R) Graphics、150% 上核对同一硬件 LUID，位图和 SVG 共 72 张 600 × 360 的 RGBA 读回按后端分别一致（A → B → A）。[Studio 回放](../scripts/ci/size_tools/studio_msvc_runtime.py)检查适配器名、非软件、缩放、浮窗恢复、表格 / 图表、日期、万块 Markdown、300 页 PDF、地图、3D、视频播放 → 隐藏暂停 → 恢复，以及单槽上传竞争和空闲零上传。不是所有组件的整图比较，也不计作物理输入、音频听感或异 DPI 双屏验收。

`links.json` 记录六组大小、单 EXE ZIP、节、导入、函数统计、哈希、重链时间和内存。回放仅启动同次新建的产物，复核 EXE、PDB、夹具和链接报告，成功才生成带 `links_sha256` 的 `runtime.json`。没有后者不能声称运行通过。压缩 MAP、PDB 和日志包含内部符号或本机信息，只在本地留存。

## Windows 全图编译参数

第 744 轮。要测 `/O1`、`/Gw` 或 `/GL`，必须重新编译，不能拿普通 Release 对象换几个链接参数。[桌面入口](../scripts/ci/studio_msvc_profiles.py)默认在仓库 `build/` 下的新目录生成[隔离工作区](../scripts/ci/size_tools/studio_msvc_source.py)。每次选择完整一组 14 个成员，显式选入 C 依赖 PlutoVG，保持相同的链接输入顺序。实际生成的程序多于要对照的 14 个，额外入口仍需核对编译参数。

| 组 | C 和 C++ | 额外链接开关 |
|---|---|---|
| release | `/MT /O2 /DNDEBUG` | 无 |
| ship-size | `/MT /O1 /DNDEBUG` | 无 |
| ship-gw | `/MT /O2 /Gw /DNDEBUG` | 无 |
| ship-lto | `/MT /O2 /GL /DNDEBUG` | `/LTCG` |

沿用上节的 x64 开发者 PowerShell 和仓库构建环境，不需要符号化工具。以下按目的任选一条，父目录 `build/` 已存在。四组按顺序单作业运行，完整构建需要较长时间和足够的本地磁盘空间。

第 861 轮起，仓库盘空间不足时可显式指定[另一块本地固定盘](../scripts/ci/size_tools/studio_msvc_scratch.py)。例如先在自己的临时目录下创建 `E:\bench\build`，然后执行：

```powershell
python -B scripts/ci/studio_msvc_profiles.py cfg01 --scratch-build E:\bench\build --configure-only
python -B scripts/ci/studio_msvc_profiles.py size01 --scratch-build E:\bench\build --link-costs --text-ranges
```

带该参数时，第一个值只是新实验名，不是路径。父目录必须是仓库外已存在的绝对路径，末级为 `build`，拒绝共享路径和重解析点。源码副本、目标和报告均放在该实验目录内；临时文件和 mcpp 缓存仍遵循环境设置。不会清理或复用旧实验。四组都要从新副本开始，不迁移原来的对象或将两盘的结果拼成一组。

```powershell
# 先看生成的命令；这不会构建桌面 EXE。
python -B scripts/ci/studio_msvc_profiles.py build/win-cfg --configure-only
# 编译、核验、比较 PE 和单文件 ZIP；不打开窗口。
python -B scripts/ci/studio_msvc_profiles.py build/win-size
# 要单独测链接器耗时和内存峰值，在新一轮实建时加 --link-costs。
python -B scripts/ci/studio_msvc_profiles.py build/win-links --link-costs
# 另一次新实建：按 x64 异常记录与 MAP 入口交叉核对 .text，不改变编译开关。
python -B scripts/ci/studio_msvc_profiles.py build/win-text --link-costs --text-ranges
# 或：按 Studio 文档准备 PDFium、300 页 PDF、带音轨的视频并设置 CGPUI_TEST_AUDIO=1。
python -B scripts/ci/studio_msvc_profiles.py build/win-native --runtime --timing full
```

1. [编译核查](../scripts/ci/size_tools/studio_msvc_inputs.py)逐条校验源文件、对象、编译器和有效开关。只去掉已经确认的参数差异、工作区路径和 mcpp 包实例标识，保留包名、源文件、SDK 路径及参数顺序。[链接核查](../scripts/ci/size_tools/studio_ninja.py)读取每条边实际生效的 `ldflags` 和 `unit_ldflags`，不能只在全局搜索 `/LTCG`。
2. `--configure-only` 只出 `configuration.json`。实建另查[产物及真实构建动作](../scripts/ci/size_tools/studio_msvc_evidence.py)：每个选中对象及其程序在新图里须有唯一的 Ninja 记录，链接不得早于依赖编译完成。`link_action_ms` 含 mcpp 包装，不等于上一节单独启动 link.exe 的耗时。[容器检查](../scripts/ci/size_tools/studio_msvc_objects.py)区分普通 x64 COFF 和这版 MSVC 的 LTCG 匿名对象，核验载荷边界，不解释中间代码或推断优化效果。
3. [组间比较](../scripts/ci/size_tools/studio_msvc_compare.py)要求源码、工具、命令、每个程序的有序对象和显式库都可比，且直接导入一致。实建 `profiles.json` 的节省字节为本轮 Release 减候选，负值表示增大。直接核账 `section_saved_bytes` 各项之和加 `other_saved_bytes` 等于 `exe_saved_bytes`；按 PE 节的文件占用而非虚拟大小计算。只有 `--runtime` 会运行同次暂存的原始 EXE，成功后生成单独的 `runtime.json`。
4. [可选计时](../scripts/ci/size_tools/studio_msvc_timing.py)只在接电、解锁的本地会话运行。只传 `--runtime` 不计时。加 `--timing quick` 或 `full`，每个后端、每个负载、每组预热一次，另测 4 或 32 轮，轮换先后顺序并与同轮 Release 配对。位图和 SVG 使用跨进程 QPC 测启动至首帧回调；Studio 联合探针测数据首显、PDF 页、地图与 3D 就绪三个内部阶段，不将其当成 Studio 进程首帧。每次仍走完静音播放、隐藏和恢复。报告 P50/P95/P99、MAD、同轮差值中位数及增减次数，P95 上升超过 5% 标记复核。`timing.json` 绑定前两份报告；不代表清缓存冷启、实际屏幕可见时刻或物理输入。
5. [可选链接测量](../scripts/ci/size_tools/studio_msvc_costs.py)在实建报告写入后，按原对象、显式库及顺序逐一加 `/MAP` 重链，只有 `ship-lto` 保留 `/LTCG`。只测自己启动的 link.exe 的墙钟、峰值工作集与峰值提交量，不附加到其他进程。诊断 EXE 只用于时间戳外逐字节对照，不启动、不替换原件。每组保留 `link-costs/` 下的压缩 MAP 和日志。复核四组输入、原件和诊断文件后，`link-costs.json` 绑定 `profiles.json`。诊断失败不撤销已完成的体积记录，也不发布链接成本结论。

**分时复验同一批 EXE**。仅用于可信的本机完整实建。实建结束后在目录外保存 `profiles.json` 的 SHA-256，保留原路径下的源码副本、target、编译命令、回执和暂存程序。若当时桌面锁屏或后续诊断失败，不必重编。用同版本 x64 开发者环境和 zlib，向[复验入口](../scripts/ci/studio_msvc_recheck.py)传入先前记录的摘要，不要拿待验目录现算的值替代。两个参数都只填 `build/` 下的一级名称；外部盘两者共用原来的 `--scratch-build`。

```powershell
# $pin 为独立保留的 64 位十六进制摘要。每次输出到全新的兄弟目录。
python -B scripts/ci/studio_msvc_recheck.py win-size win-check --profiles-sha256 $pin
python -B scripts/ci/studio_msvc_recheck.py win-size win-maps --profiles-sha256 $pin --link-costs --text-ranges
python -B scripts/ci/studio_msvc_recheck.py win-size win-play --profiles-sha256 $pin --runtime --timing full
```

[复验](../scripts/ci/size_tools/studio_msvc_recheck.py)重新检查四组实际输入、工具、Ninja 动作、对象、程序、直接导入及压缩结果。不从报告行重建可执行命令。默认只把 56 个校验通过的原始 EXE 复制到新目录并写 `recheck.json`，不启动程序、不带旧日志或额外 DLL。可选重链仍从原构建目录按原顺序执行；可选回放只运行新目录里的原件副本。每个 Windows B2 窗口进程前后均检查可交互的本地接电会话和 EXE 摘要。运行、计时、重链报告分别绑定原始 `profiles.json`，复验记录不代表这三项成功。

**静图拆包的独立对照**。只比较两份可信的 Windows Release 实建目录，不需要运行示例。使用上面相同的工作区布局（`inputs.json`、`source/` 和 `release/`），提前保存各自的 `inputs.json` SHA-256。候选只修改工作区、renderer 和 media-mjpeg 清单并新增 image-codec 清单；两边均从空 target 单作业构建。不要把 `--configure-only` 的图或单独构建渲染库的历史拼到这里。

```powershell
python -B scripts/ci/studio_codec_compare.py --embedded $base $basePin --split $leaf $leafPin $report
```

[比较器](../scripts/ci/studio_codec_compare.py)核对 14 个 EXE 的输入、PE、单文件 ZIP 和直接导入，对每个原件加 `/MAP` 重链，除链接时间戳外须逐字节一致。位图、SVG 探针只许入口不同，Studio 原生探针必须使用 `native` 和 `stream_probe`，不能换成流式入口。[两图核对](../scripts/ci/size_tools/studio_codec_pair.py)保留系统库的次数与次序；重复搜索同一公共头目录只算首次，仅两个静图源可以移出 renderer 并去掉其 SVG 选项。

这里的 `exe_delta_bytes` 是**候选减原图**，与上面的节省量符号相反。第三组只把候选中的静图对象移回原位置，所有对象仍取自候选。若 `reordered_matches_embedded` 为真，说明恢复顺序后两者的归一化 PE 逐字节相同；文件等大本身不能证明这一点。此对照不衡量打开窗口的速度或完整 SDK 大小。

Ninja 日志 v6 和 v7 的选中动作均按五列验证；允许独立的扫描阶段，实际编译与链接须符合单作业时间顺序。新构建回执绑定原日志摘要，摘要不符则失败。无该字段的旧回执仍检查每个动作，但不报告 `link_action_ms`。

**第 853 轮 Windows x64 实测**。MSVC 19.44.35230，mcpp 2026.12.13.2，普通 Release。两边分别从空 target 实建，均为 1,607 条 C++ 和 11 条 C 命令；选中 14 个程序、1,611 个不同 COFF 对象、19,375 次引用。两图间 28 次同序重链均与各自原件吻合。再对每个候选做一次顺序对照，无窗口启动。

| 程序 | 原图 EXE (B) | 拆包 EXE (B) | 候选恢复原顺序 (B) |
|---|---:|---:|---:|
| Studio | 3,450,880 | 3,450,880 | 3,450,880 |
| Studio 原生探针 | 3,522,048 | 3,522,560 | 3,522,048 |
| 位图探针 | 2,186,752 | 2,186,752 | 2,186,752 |
| SVG 探针 | 2,545,152 | 2,545,152 | 2,545,152 |
| DataGrid | 2,177,536 | 2,177,024 | 2,177,536 |

其余九项等大，所有直接导入保持不变。DataGrid 减少的是 `.rdata` 文件占用，Studio 探针增加的是 `.reloc`，没有一项 `.text` 文件占用减少。恢复两个静图对象的顺序后，两个 512 B 的差值同时消失。但每对恢复后的归一化 PE 摘要仍不同，不能认定二进制可复现，也不能排除工作目录和编译参数的影响。**这批结果不支持为缩小 Studio 或 SVG 拆包**。纯 MJPEG 消费者的独立收益不能套用到这些程序。

**首次配置核对**（MSVC 19.44，mcpp 2026.12.13.2）：四组配置各 1,579 条 C++、11 条 C 命令，归一化签名一致。配置模式为部分成员生成测试入口，只有 10 个目标示例，1,562 个不同对象、13,529 次引用。实建的 `ship-size` 图则有 1,584 条命令，14 个选中目标使用 1,577 个不同对象、18,998 次引用。两者不能互换。共有的 10 项选中命令与链接顺序一致。

另与第 743 轮比较：14 项的对象集合和显式库一致，但 PlutoVG 的 11 个对象整块移位。例如 Studio 中首个 PlutoVG 对象的零基位置从 4 变成 1,493。**不能拿上一轮的 EXE 当成本轮基线**。首批配置记录在 `build/devtools/r5/b2-744/{cfg2.log,pilot-config.json}`；这份记录不含实建节省字节或运行结论。

### 只改链接顺序的对照

固定第 743 轮 Release 的 1,577 个对象、工具、库和参数。先按原顺序加 `/MAP` 重链，14 个程序均与当时 mcpp 原始 EXE 在时间戳外逐字节相同。再只把 PlutoVG 的 11 个对象整体移到本轮位置，保留块内和其余对象间的相对顺序。重链前后复核原对象哈希及新图哈希，不执行生成的程序。

| 目标 | EXE 变化 | 对应文件节 |
|---|---:|---|
| 空窗、Studio 探针、位图探针 | 各 +512 B | `.rdata` |
| Markdown、SVG 探针 | 各 +512 B | `.reloc` |
| 媒体 | +512 B | `.data` |
| Studio、Dock、DataGrid、图表、日期、PDF、地图、3D | 各 0 B | 无文件节长度变化 |

14 个程序的直接导入、MAP 函数行数及不同地址数量均不变，**14 个归一化 PE 哈希全部改变**。差值为文件节占用，不是多引入 512 B 的功能代码。本机记录 `build/devtools/r5/b2-744/order2/order.json`；这是顺序对照，不是 `/O1` 收益或等功能运行验证。

### ZIP 时间戳对照

固定 ZIP 条目名、时间和压缩级别还不够，PE **内部**的链接时间也会改变压缩结果。复查第 743 轮默认 Release 与显式开启 REF / ICF 的 14 对原件（zlib 1.3.1、Deflate 9）：SVG 探针、空窗、地图、Markdown 的后者各多 1 B，媒体多 2 B。去掉 PE 内部时间后，14 对 ZIP 大小差异全部为 0。原件已独立验证除时间戳外逐字节一致。本机记录 `build/devtools/r5/b2-744/stamp.json`。

因此报告保留两个数字。`exe_zip_bytes` 是压缩实际原件的字节数；`normalized_zip_bytes` 是在内存中只将已核准的 COFF 和调试目录时间戳清零、同名压缩的对照。两者分别计算 `zip_saved_bytes` 和 `normalized_zip_saved_bytes`。不修改或执行对照副本，也不把它当成发布件。

### Windows 四组同版实建

第 862 版，Windows x64、MSVC 19.44.35230、mcpp 2026.12.13.2。四组共用外部盘同一个隔离副本，6,807 项输入，单作业，均为 `/MT /DNDEBUG`。每组实建有 1,610 条 C++、11 条 C 命令，14 个选中程序引用 1,614 个不同对象共 19,406 次。已核对归一化命令、工具、对象类型、链接顺序、实际动作和直接导入。不能把配置阶段 10 个目标的计数套在这张表上。

**结论：先测 `/O1` 的运行代价，保留现有 Release 默认值。** 相对同轮 `/O2`，14 个 EXE 用 `/O1` 缩小 11.54%–14.49%，用 `/Gw` 缩小 0.54%–2.06%，用 `/GL /LTCG` 缩小 5.44%–6.34%。三种配置互相独立，节省量不能相加。下面单位均为 B，ZIP 列是比 Release **少**的字节数，压缩原件而非去时间戳副本。每个 ZIP 只有一个 EXE，使用 zlib 1.3.1、DEFLATE 9，不含 DLL、字体、资源或符号。

| 程序 | Release | O1 | Gw | LTO | O1 ZIP 少 | Gw ZIP 少 | LTO ZIP 少 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 位图窗口 | 2,193,408 | 1,929,216 | 2,150,400 | 2,062,336 | 115,469 | 14,743 | 50,608 |
| SVG 窗口 | 2,551,808 | 2,223,104 | 2,537,984 | 2,413,056 | 142,294 | 4,092 | 52,688 |
| 空窗 | 2,089,472 | 1,848,320 | 2,046,464 | 1,967,104 | 107,528 | 15,305 | 47,179 |
| Dock | 2,353,664 | 2,069,504 | 2,310,144 | 2,213,888 | 123,721 | 14,245 | 53,111 |
| DataGrid | 2,184,192 | 1,916,416 | 2,140,672 | 2,051,072 | 118,231 | 14,755 | 52,340 |
| 图表 | 2,246,656 | 1,974,784 | 2,202,624 | 2,110,464 | 118,294 | 14,380 | 53,603 |
| 日期 | 2,257,920 | 1,971,200 | 2,214,912 | 2,117,632 | 123,023 | 14,365 | 54,021 |
| Markdown | 2,494,976 | 2,160,128 | 2,451,968 | 2,343,936 | 144,562 | 14,482 | 58,145 |
| PDF | 2,556,416 | 2,223,104 | 2,513,920 | 2,402,816 | 142,691 | 15,021 | 60,179 |
| 地图 | 2,401,792 | 2,104,832 | 2,360,320 | 2,259,968 | 131,426 | 14,549 | 56,181 |
| 媒体 | 2,308,608 | 2,030,080 | 2,265,600 | 2,168,832 | 120,322 | 14,460 | 54,475 |
| 3D | 2,193,920 | 1,928,192 | 2,150,912 | 2,059,776 | 115,817 | 14,905 | 52,813 |
| Studio | 3,464,192 | 2,964,992 | 3,420,672 | 3,244,544 | 214,391 | 14,767 | 86,546 |
| Studio 探针 | 3,534,336 | 3,022,336 | 3,491,328 | 3,311,104 | 219,587 | 14,977 | 88,514 |

Studio 的 `/O1` 节省 499,200 B，其中 `.text` 少 402,944 B、`.rdata` 少 70,656 B、`.pdata` 少 25,600 B。LTO 节省 219,648 B，但全图选中对象从 181,767,670 B 增至 3,983,102,264 B，包含工具链相关的中间表示。14 个 Ninja 链接动作合计依次为 11.564、9.886、10.756、222.897 秒，Studio 单项分别为 946、818、911、19,477 毫秒。仅一次本机串行实建，不是应用启动时间或稳定性能排名。

**诊断重链**。首次实建已保存四组 `profiles.json`，但在第一个 LTO 探针解析 MAP 时退出 2：MSVC 19.44 还会把无标志的数据符号 `_Avx2WmemEnabled` 记到 `* CIL library *:* CIL module *`。第 863 版只在 LTCG 下接受这个格式，保留符号检查，不计为函数。重新检查同一批构建输入和原件，在新目录从头重做全部 56 次 `/MAP`，不混入首次结果。每次重链均与各自原件在时间戳外逐字节相同，日志和压缩前后 MAP 已核对。以下只计 link.exe；合计是 14 次串行墙钟之和，峰值是 **Studio 单次进程**的高水位，不相加。

| 组 | 14 次合计 (s) | Studio (ms) | 峰值工作集 (B) | 峰值提交 (B) | Studio MAP 函数行 / 地址 |
|---|---:|---:|---:|---:|---:|
| Release | 11.064 | 914.57 | 481,587,200 | 323,493,888 | 13,045 / 9,579 |
| `/O1` | 10.255 | 785.08 | 435,531,776 | 288,018,432 | 14,342 / 10,265 |
| `/O2 /Gw` | 10.470 | 908.19 | 481,648,640 | 319,254,528 | 13,016 / 9,553 |
| `/GL /LTCG` | 239.812 | 19,376.55 | 4,649,349,120 | 2,333,773,824 | 11,721 / 8,271 |

56 项的 [代码节区间](#windows-代码节按区间分账)、区间外字节与文件尾对齐之和均与各自 PE 的 `.text` 文件字节相符。Studio 四组依次为 2,608,128、2,205,184、2,588,672、2,426,368 B。其中唯一直接对象入口覆盖 1,694,956、1,642,527、1,687,702、1,572,423 B。`/O1` 的这类区间净少 52,429 B，无入口区间则从 309,119 降到 11,925 B，不能把差值都归给某个包。LTO 的 14 项有 961 行合成函数，Studio 占 103 行，但没有独占异常区间；这不代表它们不占空间。该轮未运行图形程序，不据此推断帧时、交互或物理输入表现。

### Windows 优化版的外置符号与源码行

第 743 轮只改链接选项，没有编译期行号。这里**另编一次**：以完整四组实建的可信本机副本为起点，只给新副本追加 `ship-lines`，C 和 C++ 均使用 `/O2 /MT /DNDEBUG /Z7`。原 Release、常规项目清单和四组候选不变。需要同一套 Windows x64 MSVC、mcpp、Python/zlib 和能读 PDB 的 `llvm-symbolizer.exe`。原始构建必须已在构建时记录 Ninja 日志摘要。

在对应步骤结束时，把 `inputs.json`、`profiles.json` 和新构建的 `ship-lines/verified.json` 的 SHA-256 分别保存到试验目录之外。下例用其值填入 `$inputs`、`$profiles`、`$verified`；不能在复验时从待查目录反向补填。每条命令的输出名都须未使用。若原来在项目的 `build/`，去掉外部盘参数。

```powershell
$drive = 'E:\bench\build'
python -B scripts/ci/studio_msvc_debug.py size01 lines01 --inputs-sha256 $inputs --scratch-build $drive
$pins = @('--profiles-sha256', $profiles, '--build-sha256', $verified, '--scratch-build', $drive)
python -B scripts/ci/studio_msvc_pdb.py size01 lines01 symbols01 @pins
```

1. [配对检查](../scripts/ci/size_tools/studio_msvc_debug_pair.py)逐项核对源、工具、编译命令、链接对象与显式库顺序、Ninja 动作和实际 EXE。对每个不同 COFF 另查 [CodeView 类型、符号和行号子节](../scripts/ci/size_tools/studio_msvc_codeview.py)。无行号的编译单元单独计数。这一步不等于能恢复行号。
2. [每个程序重链两次](../scripts/ci/size_tools/studio_msvc_debug_links.py)。第一份须与本次 `/Z7` 原件除时间戳外逐字节相同；第二份显式使用 `/DEBUG:FULL /INCREMENTAL:NO /OPT:REF,ICF /PDBALTPATH:%_PDB%`。分别比较原 Release → 只加编译信息 → 再生成外置 PDB。ZIP 原始差额和仅归一化时间戳的差额分列，后者不消除 PDB 身份变化。
3. [分别归档](../scripts/ci/size_tools/studio_msvc_bundle.py)到 `archives/<程序名>/runtime.zip` 和 `symbols.zip`。前者只有 EXE，后者只有私有 PDB，均不含资源、MAP 或供应商依赖。**PDB 可能含本地路径和内部符号，不随应用分发**。从这两份 ZIP 分离解出文件，按 MAP 公开入口取 RVA；先验证缺少 PDB 时无法定位，再核对 RSDS 名称、GUID、age、函数名、完整源码路径、源码摘要及行号是否落在目标函数中。输出 `source-lines.json`，不启动桌面程序。

#### 第 866–867 轮实测

第 862 版的 6,807 个输入，只有副本清单追加了新预设。实建 1,610 条 C++、11 条 C 编译命令，14 条链接边的 19,406 次引用对应 1,614 个不同对象。选中对象合计从 181,767,670 B 增至 **1,597,685,136 B**。全有内嵌类型与符号，1,587 件含行号，共 269,294 个行号子节。不要把这些中间文件计入下载量。

28 次重链通过。14 份 PDB 分别移走时均无法解析，放回后 **18/18** 个入口恢复名称和源码行。包括两个 Studio 程序的 `DockHost::paint`（`src/dock/paint.cpp:23`）和 `Panels::paint`（`examples/studio/paint.cpp:7`）。这是函数入口检查，不是栈采样。

| Studio | EXE (B) | 仅 EXE 的 ZIP (B) | 私有 PDB (B) | 仅 PDB 的 ZIP (B) |
|---|---:|---:|---:|---:|
| 同序 Release | 3,464,192 | 1,636,076 | — | — |
| 只加 `/Z7` | 3,464,192 | 1,636,080 | — | — |
| 再外置 PDB | 3,464,192 | 1,636,141 | 78,598,144 | 21,731,033 |

只加编译信息时，14 个 EXE 的文件大小与 `.text` 内容均未变，但 `.rdata`、`.data` 有变化，归一化 PE 无一相同。再生成 PDB 后，空窗、Dock、地图和媒体各 +512 B，其他十项大小不变；14 个 `.text` 内容均有变化。直接导入集合逐项相同。**不能把新 PDB 配给旧 EXE**，也不能以同尺寸替代新程序运行验证。

Studio 最后一组相比原 Release 的 EXE ZIP 多 65 B，归一化时间戳后多 63 B。14 个私有 PDB 原件合计 931,799,040 B，单独压缩后合计 244,395,663 B，未做跨程序去重。两组诊断链接串行合计 12.929 / 43.403 秒；Studio 单次分别为 1.186 / 3.540 秒，峰值工作集 670,457,856 / 3,509,075,968 B。只计链接器，不含压缩与符号查找。发行试验应保留每个构建对应的私有符号，不能为缩减用户下载而丢弃它们。

#### 无窗 Dock 受控异常

以下是独立的、显式开启的异常试验，不属于编译、符号查找或常规测试的默认步骤。只在本机可信构建上执行：

```powershell
python -B scripts/ci/studio_msvc_crash.py size01 lines01 stack01 @pins --controlled-exception
```

[专用程序](../scripts/ci/size_tools/studio_crash_probe.cpp)仅替换 Dock 示例对象，保留库对象顺序及真实 `DockHost::paint`。先正常绘制并验证错误参数、单开关和错误环境值；仅在命令行与环境值同时正确时，第二次绘制才触发一次不可继续的异常。[只从这个子进程自己的异常现场展开](../scripts/ci/size_tools/studio_crash_unwind.cpp)，记录异常码及本模块返回 RVA，不附加进程、不写转储。程序运行目录只有解包的 EXE。

[离线检查](../scripts/ci/size_tools/studio_msvc_crash_frames.py)要求每个返回 RVA 与其前一字节在同一 x64 异常区间，按实际顺序选择四帧，忽略未认领的模板及 CRT 帧。用单独解出的 PDB 定位调用点，不能用函数入口或第一次绘制的行号替代。完整通过才写 `controlled-exception.json`。这不是 Studio 产品事故、用户转储、干净机器安装、窗口或物理设备验收。

第 869 轮 Windows x64 实测：移除 9 个示例对象，保留 1,340 个库对象，新增 2 个探针对象。运行目录的 697,856 B EXE 来自运行包，56,299,520 B PDB 单独存放。五个对照依次退出 0、2、3、3、0；异常码为 `0xe0475055`，捕获 6 个本模块返回 RVA。仅对下面 4 帧作源码声明：

| 栈序号（从 0 起） | 返回 RVA | 调用点 RVA | 解包后恢复的源码位置 |
|---:|---:|---:|---|
| 0 | `0x2d5a` | `0x2d59` | [raise_controlled，第 17 行](../scripts/ci/size_tools/studio_crash_probe.cpp#L17) |
| 1 | `0x2d28` | `0x2d27` | [paint_panel，第 27 行](../scripts/ci/size_tools/studio_crash_probe.cpp#L27) |
| 3 | `0xa271` | `0xa270` | [DockHost::paint，第 30 行](../src/dock/paint.cpp#L30) |
| 4 | `0x32fd` | `0x32fc` | [main，第二次绘制，第 57 行](../scripts/ci/size_tools/studio_crash_probe.cpp#L57) |

首次展开时，回调的返回地址落在优化器生成的次级区间，原检查错误地要求每个区间开头都有公开符号。[链式展开检查](../scripts/ci/size_tools/studio_msvc_unwind.py)现在按 `UNW_FLAG_CHAININFO` 读取带补齐的展开记录，只认可起点、终点和展开信息 RVA 均与表中较早一项完全相符的父记录。原样本复核与重新构建的独立试验均还原上述四行；没有扩大到任意地址范围。

### Windows 桌面实建

本机分组试跑共用 `build/b2r744/source` 的 6,229 个输入文件，清单摘要 `822e70f5…a969`。正式入口另跑的 `build/b2p744/configuration.json` 四组配置全部通过，其源码清单多一个结构测试文件，不并入实建对照。下面只计 mcpp 原始 EXE 和只含对应 EXE 的单文件 ZIP，不含外部 DLL、资源、工具或符号。

**Release 与 `/O1` 的中间对照。** 两组分别逐条核查 1,573 条 C++ 和 11 条 C 命令。除未被选中的 7 个入口外，核对 1,577 个 x64 COFF 实物和 14 个 EXE 的唯一构建动作。重验了源清单、工具、mcpp 版本、归一化命令、有序链接输入、直接导入和所有暂存原件。`build/devtools/r5/b2-744/pair.json` 只含这两组，未代签四组或运行验收。

| 程序 | Release EXE (B) | `/O1` EXE (B) | EXE 缩减 | 原件 ZIP 少 (B) | 去时间戳 ZIP 少 (B) |
|---|---:|---:|---:|---:|---:|
| 空窗 | 2,016,768 | 1,791,488 | 11.17% | 100,930 | 100,944 |
| Dock | 2,277,888 | 2,009,088 | 11.80% | 118,728 | 118,722 |
| DataGrid | 2,109,440 | 1,858,560 | 11.89% | 112,738 | 112,728 |
| 图表 | 2,165,760 | 1,912,320 | 11.70% | 112,031 | 112,028 |
| 日期 | 2,159,104 | 1,897,472 | 12.12% | 113,470 | 113,467 |
| Markdown | 2,385,920 | 2,077,184 | 12.94% | 134,784 | 134,782 |
| PDF | 2,460,160 | 2,151,936 | 12.53% | 133,494 | 133,483 |
| 地图 | 2,334,208 | 2,052,096 | 12.09% | 125,855 | 125,843 |
| 媒体 | 2,231,808 | 1,970,176 | 11.72% | 115,169 | 115,177 |
| 3D | 2,120,192 | 1,870,336 | 11.78% | 110,910 | 110,910 |
| Studio | 3,345,408 | 2,875,904 | **14.03%** | 203,787 | 203,765 |
| 位图探针 | 2,096,128 | 1,853,440 | 11.58% | 106,321 | 106,322 |
| SVG 探针 | 2,454,016 | 2,148,352 | 12.46% | 132,759 | 132,761 |
| Studio 探针 | 3,390,464 | 2,912,768 | 14.09% | 205,441 | 205,452 |

Studio 的 469,504 B 差额中，`.text` 377,344 B（80.37%）、`.rdata` 68,096 B、`.pdata` 24,064 B，余量为 0。原件 ZIP 从 1,575,554 B 到 1,371,767 B（−12.93%）。这不是完整分发包的节省比例。

三组 42 次诊断重链均与各自原件在时间戳外逐字节相同。以下前两列是本组全图，后五列只看 Studio。Ninja 动作含包装，另起 link.exe 测一次 `/MAP`。同期有其他编译，不能据此判断加速。`/O1` 体积更小但 MAP 函数行及不同地址反而更多，不能拿行数推算字节。

| 组 | 全图墙钟 (s) | 选中对象 (B) | Ninja (ms) | link.exe (ms) | 峰值工作集 (B) | 峰值提交 (B) | MAP 函数行 / 地址 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Release | 1,856.902 | 176,003,575 | 904 | 846.55 | 467,546,112 | 303,136,768 | 12,678 / 9,293 |
| `/O1` | 1,994.700 | 154,881,066 | 858 | 973.04 | 424,169,472 | 281,059,328 | 13,924 / 9,961 |
| `/O2 /Gw` | 1,869.058 | 176,020,256 | 904 | 895.97 | 467,611,648 | 303,165,440 | 12,649 / 9,267 |

`/Gw` 的诊断重链在宿主重启后补测。`build/devtools/r5/b2-744/costs-gw.json` 绑定原有 `verify-gw.json`；重读 14 个 EXE、日志和解压前后的 MAP 并核对摘要。Studio 的工作集峰值比 Release 高 65,536 B，提交峰值高 28,672 B。各测一次，不能据此判定峰值有稳定变化。

**Release 与 `/Gw` 的中间对照。** `pair-gw.json` 复核同一批 Release 的 14 个原件与上述记录一致。`/Gw` 保持 `/O2`，全图墙钟 1,869.058 s。1,577 个 COFF 合计 176,020,256 B，比 Release **多** 16,681 B；最终 14 个 EXE 反而全部缩小，区间 0.56%–2.13%。因此不能用中间对象大小判断最终交付成本。

| 程序 | `/Gw` EXE (B) | 比 Release 少 (B) | 原件 ZIP 少 (B) | 去时间戳 ZIP 少 (B) |
|---|---:|---:|---:|---:|
| 空窗 | 1,973,760 | 43,008 | 15,343 | 15,352 |
| Dock | 2,234,368 | 43,520 | 15,522 | 15,520 |
| DataGrid | 2,065,920 | 43,520 | 15,501 | 15,491 |
| 图表 | 2,121,728 | 44,032 | 15,881 | 15,885 |
| 日期 | 2,116,096 | 43,008 | 14,752 | 14,748 |
| Markdown | 2,342,912 | 43,008 | 14,754 | 14,752 |
| PDF | 2,417,152 | 43,008 | 14,794 | 14,784 |
| 地图 | 2,292,736 | 41,472 | 14,803 | 14,792 |
| 媒体 | 2,188,288 | 43,520 | 15,936 | 15,951 |
| 3D | 2,076,160 | 44,032 | 15,299 | 15,305 |
| Studio | 3,302,912 | 42,496 | 16,526 | 16,544 |
| 位图探针 | 2,053,632 | 42,496 | 14,700 | 14,713 |
| SVG 探针 | 2,440,192 | 13,824 | 4,593 | 4,589 |
| Studio 探针 | 3,346,944 | 43,520 | 16,124 | 16,127 |

Studio 的 42,496 B 中 `.rdata` 少 20,480 B、`.text` 少 18,944 B、`.data` 少 1,536 B、`.pdata` 少 1,024 B、`.reloc` 少 512 B。SVG 探针的 `.text` 大小未变。两组相对 Release 各自计量，**不能把 `/Gw` 和 `/O1` 的差额相加**；组合效果要重新编译和验证。

另用第 51 轮三对象的百万点分桶模型验证链接诊断格式。MSVC 19.44 在 `/nologo /LTCG` 下仍输出两行进度，MAP 有 16 行使用 `* CIL library *:* CIL module *`。只在显式 LTCG 模式下接受已知的完整进度对；仍拒绝夹杂警告、重复或截断。合成归属单列，不算入具体包。该模型重链与原件在时间戳外一致，不能据此宣布桌面全图 LTO 通过。

### Windows 代码节按区间分账

第 788 轮，`--text-ranges` 只与 `--link-costs` 同用，输出 `link-costs.json` 的 v2，原命令仍为 v1。重链原件校验通过后，[读取异常目录](../scripts/ci/size_tools/studio_msvc_ranges.py)中有序且互不重叠的 x64 半开区间，要求全部位于完整的可执行 `.text`。按 [MAP 函数入口](../scripts/ci/size_tools/studio_msvc_text.py)核对基址、节号、偏移和地址。只有区间起点恰有一个函数行、内部无其他函数入口、对象短名在本次直接链接输入中唯一，才按包与对象分别累计。两份明细是同一批字节，不能相加。库、重名、共享入口、内部另有入口、无入口及 LTCG 合成记录均不指派给某个直接对象。

以下为原第 744、747 轮三组各 14 件的**离线复核**，不是新的构建。重验每组同源清单、命令、1,577 个 COFF、18,998 次有序引用、原件与压缩前后 MAP 摘要及原函数统计。这里仅列 Studio，单位 B。每列从第二行到末行之和等于第一行。

| Studio `.text` | Release | `/O1` | `/O2 /Gw` |
|---|---:|---:|---:|
| 文件节大小 | 2,507,776 | 2,130,432 | 2,488,832 |
| 唯一直接对象入口 | 1,617,104 | 1,573,546 | 1,609,850 |
| 对象短名歧义 | 192,328 | 168,293 | 192,328 |
| 库及其他非直接入口 | 202,554 | 202,554 | 202,466 |
| 多行共用入口 | 33,009 | 65,270 | 32,962 |
| 区间内部另有入口 | 5,018 | 5,370 | 5,018 |
| 区间无入口 | 291,131 | 11,625 | 279,320 |
| 虚拟节内不属任何区间 | 166,568 | 103,542 | 166,392 |
| 文件节超出虚拟节的尾部 | 64 | 232 | 496 |

**`/O1` 的代码节少 377,344 B，但唯一直接对象这一类仅净少 43,558 B。** 无入口区间从 3,052 个降至 69 个，少 279,506 B，不能把差额分摊给相邻符号。Release 的唯一直接对象部分以 UI、Vulkan 和 DX12 三包较大，分别为 286,574、262,627、249,699 B；单个对象以 Dock 的 `persistence.obj` 最大（39,067 B）。这些是值得进一步测量的对象，不是删去组件的可节省量。叶函数可以没有记录，一个函数也可能占多段；不把范围当作函数长度、未覆盖字节当作填充或按条数估算代码量。缺完整 LTO 组、同轮性能与实际分发证据，未修改默认优化。

## SVG 按需归档

2026-12-21，Windows x64、MSVC 19.44、mcpp 2026.12.13.2。按 [Studio 的链接检查](studio.md#查看链接器实际保留的符号)准备 x64 开发者 PowerShell，另需同一工具目录的 `lib.exe`。以下命令使用已有的父目录 `build`，不要复用输出路径：

```powershell
python -B scripts/ci/studio_size.py --build --maps build/svg-maps --svg-trial --output build/svg-trial.json
```

这组[实验](../scripts/ci/size_tools/studio_svg.py)只改变向链接器提交对象的方式。普通 Release 直接传入对象；第一组把 LunaSVG 和 PlutoVG 共 21 个对象放进一个静态库；第二组在同一库中再加入 [renderer](../packages/renderer/mcpp.toml) 的 8 个 `svg_*.obj`。三组使用相同的已编译对象和系统库，没有删掉解析、光栅化或上传的实现。试验库、试验 EXE 和试验 map 只在临时目录中生成。保留的 11 份 map 属于经逐字节核对的普通 Release；变体的结果见 JSON 的 `svg_archive_trial`。

| 程序 | 普通 Release（B） | 仅第三方归档 Δ B | 连同 SVG 实现归档 Δ B |
|---|---:|---:|---:|
| 空窗 | 1,838,592 | 0 | −36,352 |
| Dock | 2,102,272 | 0 | −36,352 |
| DataGrid | 1,922,048 | 0 | −36,864 |
| 图表 | 1,987,584 | 0 | −36,864 |
| 日期 | 1,967,616 | 0 | −36,864 |
| Markdown | 2,003,456 | +512 | −36,352 |
| PDF | 2,053,120 | 0 | −36,352 |
| 地图 | 2,120,192 | −512 | −37,376 |
| 媒体 | 1,967,104 | 0 | −36,864 |
| 3D | 1,944,576 | −512 | −36,864 |
| Studio | 2,789,376 | +512 | −35,840 |
| SVG 规划与预算测试 | 512,512 | −512 | −36,352 |
| SVG 光栅化像素测试 | 915,968 | 0 | 0 |
| SVG 上传测试 | 924,160 | +1,024 | +1,024 |
| SVG 缓存测试 | 921,600 | +1,536 | +1,536 |
| SVG 重着色测试 | 921,088 | +512 | +512 |
| SVG 视口缩放测试 | 920,064 | 0 | 0 |

仅归档第三方对象后，11 个示例仍有来自 `svgelement.obj` 和 `graphics.obj` 的两个动态初始化函数。把 CGPUI 的 SVG 实现也纳入按需归档后，这两条记录在示例中消失；空窗的 `.text` 减少 19,968 B，`.rdata` 减少 13,824 B，其他段合计减少 2,560 B。**这是整个归档边界变化的结果，不是两个函数自身的大小。** 所有组的 PE 直接导入集合不变。

六个 SVG 测试先经仓库测试脚本运行，普通链接和两组归档版各通过 6 项，共 **18 次**。[光栅化正对照](../tests/renderer/svg_lunasvg_rasterization_test.cpp)在三组中均通过 8 × 4 红色 RGBA 像素和无效输入检查。[规划测试](../tests/renderer/svg_rasterization_plan_test.cpp)不做光栅化，两条初始化记录可被裁掉；其余五项实际使用后端，记录保留，EXE 变化为 0 到 **增加 1,536 B**。这不是所有程序都能获益的优化。

[上传测试](../tests/renderer/svg_image_upload_integration_test.cpp)由测试帧记录上传。上述 18 次只执行测试程序。下面另用两套窗口程序、11 个示例和 Studio 联合探针复查最终链接产物。

### Windows 窗口对照

在同一开发者 PowerShell 中执行。最后一条需要按 [Studio 配置](studio.md#配置-pdf-和视频)提供可信的 PDFium、300 页样本、带音轨的合成视频，并明确设置 `CGPUI_TEST_AUDIO=1`。不传 `--studio` 只跑两个窗口，无需这些文件。两种模式都会打开窗口。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/performance/svg_windows
python -B scripts/ci/svg_windows.py build/svg-quick --short
python -B scripts/ci/svg_windows.py build/svg-full --studio
```

[构建](../scripts/ci/size_tools/svg_stage.py)从同次 mcpp 构建取对象，验证原样重链接除时间戳外逐字节一致，再把 29 个对象归档。普通版、归档版分目录保留，核对 PE 直接导入、初始化函数和程序哈希。原始帧和读回保留在新目录，只有完整跑完才有 `report.json`。不要并行改动同一构建树。

- [位图程序](../tests/performance/svg_windows/bitmap.cpp)与[真正使用光栅化器的程序](../tests/performance/svg_windows/vector.cpp)各使用两张 96 × 64 纹理。模型测试逐像素比较源图。[窗口](../tests/performance/svg_windows/window.cpp)交替绘制两个位置，分别上传一次 24,576 B。独立的读回进程核对 **A → B → A** 三张完整 RGBA 哈希、两侧颜色及腾空区域；计时进程不读回。哈希只在同一后端、同一尺寸内比较。
- 每后端每负载按 AB / BA 交替。默认启动 30 对，稳态 5 对，每次排除首帧和 120 帧预热后取 1,200 帧；`--short` 各 2 对、预热 12 帧、采 60 帧。[统计](../scripts/ci/size_tools/svg_pairs.py)分开报告合并分位数、配对变化及绝对中位差。P95 或配对变化中位数超过 5% 提示评审，不自动否决或批准。
- `launch_to_present_ns` 使用[跨进程 QPC](../scripts/ci/size_tools/svg_launch.py)，从父进程调用启动器前到子进程首个成功帧回调，覆盖加载和进入 main 前的静态初始化。`first_present_ns` 从创建 Application 前开始，不含进程启动；`elapsed_ns` 还包含退出。均不等于物理屏幕可见时间。稳态的 frame、paint、submit 是 CPU 范围，不是 GPU 耗时。

2026-12-21，Windows Release、Intel(R) Graphics 32.0.101.8826，150%，240 Hz、接电、本地锁屏，`--short --studio`。下表为第一次 v2 报告（本地 svg-native-02）的 P95（ms），普通 → 归档；启动只有两样本，P95 实为最大值。

| 后端 / 负载 | 启动至首帧回调 | 稳态帧间隔 |
|---|---:|---:|
| DX12 位图 | 131.8130 → 130.9654 | 16.6649 → 16.6850 |
| DX12 SVG | 128.4624 → 127.8957 | 16.5255 → 16.9333 |
| Vulkan 位图 | 236.2262 → 241.0636 | 4.2403 → 4.2302 |
| Vulkan SVG | 237.2069 → 236.8999 | 4.2251 → 4.2364 |

位图程序 1,923,584 B，归档少 36,864 B；SVG 程序两组均 2,281,472 B。双后端共 24 张 600 × 360 读回通过，稳态重传 0 B。另外 44 次示例启动和 4 次注入式 Studio 回归通过。第一次短测仅统计应用内首帧，两后端 SVG 都触发复测；加入进程外计时重跑后，SVG 的 DX12 帧与绘制、Vulkan 绘制与提交仍触发评审。最后一轮（svg-native-03）增加 Studio 设备匹配检查后，像素、上传、示例与联合流程仍通过；同期 WSL 有编译负载，Vulkan 位图绘制也触发评审。**各轮程序或条件不同，不能合并，锁屏短测不能判定改善或回退。** 解锁后仍须分别跑完整矩阵、缓存条件和恢复测试。

#### Windows 解锁后完整样本

第 176 轮，Windows x64 Release，Intel Graphics 32.0.101.8826，150%、240 Hz，本地解锁、交流供电。执行 `python -B scripts/ci/svg_windows.py build/devtools/r5/svg-native-176`，不带 `--short` 或 `--studio`。每后端每负载 30 对启动、5 对稳态；合计 240 次计时启动、48,000 个稳态样本。单独核对了 24 张完整 RGBA 读回、全部原始帧、父子进程时钟和四个程序哈希；稳态新增图像上传为 0 B。没有刷新系统缓存。

| 负载 | 启动至成功帧 P95（ms） | 稳态帧 P95（ms） | Paint P95（µs） | 提交 P95（µs） |
|---|---:|---:|---:|---:|
| DX12 位图 | 149.57 → 148.22 | 0.969 → 0.961 | 5.9 → 5.5 | 35.1 → 34.3 |
| DX12 SVG | 141.67 → 135.57 | 1.322 → 1.346 | 6.4 → 6.3 | 39.5 → 38.9 |
| Vulkan 位图 | 301.01 → 303.20 | 4.477 → 4.409 | 3.2 → 3.1 | 32.7 → 32.4 |
| Vulkan SVG | 281.55 → 291.21 | 4.253 → 4.279 | 2.6 → 2.8 | 27.0 → 28.1 |

普通 → 归档，表内稳态按帧合并。位图程序 1,942,016 → 1,905,152 B（−36 KiB），初始化函数 2 → 0；实际需要 SVG 时 2,299,392 → 2,300,416 B（+1 KiB），初始化函数仍为 2。只有 Vulkan SVG 的 Paint、提交触发 5% 复核：逐对 P95 变化中位数 +15.38% / +5.56%，绝对差中位数 +0.4 / +1.3 µs，各 3/5 对增加。没有足够依据把微秒变化归因于归档，也不能把普通位图的收益套到 SVG 程序。保留默认构建。见同目录 `report.json`；本轮不重测 Studio、设备恢复或分发。

## Linux 段回收与归档

[脚本](../scripts/ci/svg_linux.py)要求 Linux x86_64、系统 GCC、GNU binutils、Python 3.11+、可用 Vulkan 和指定桌面。读取当前 mcpp Linux GCC 链接格式，不执行 Ninja 命令；遇到不支持的路径、库、工具或参数会拒绝比较。`--system` 可选 `wayland`、`x11` 或 `both`。最后一条在已有 Wayland 会话中用 Xvfb 提供独立 X11 桌面，需要 [Studio](studio.md#回归和原生探针) 的两个 PDF 环境变量。

```bash
mkdir -p build
python3 -B scripts/ci/svg_linux.py build/elf-lines --profile dev-lines --system wayland
xvfb-run -a -s "-screen 0 1920x1080x24" python3 -B scripts/ci/svg_linux.py build/elf-apps --profile release --system both --studio
```

**Linux 媒体的测量范围**：`--studio` [排除独立播放器](../scripts/ci/size_tools/svg_native.py)，后面的 Studio 预设和优化矩阵也不运行播放流程。即使宿主已配置音频，当前[场景检查](../scripts/ci/size_tools/studio_elf_runtime.py)仍要求 `media=skipped reason=audio-not-authorized`。跳过播放不等于移除代码：[ELF 对象检查](../scripts/ci/size_tools/svg_elf_graph.py)要求 Studio 和探针包含 `media-avi`、`media-pulse`，不含独立播放器所用的 `media-sndfile`。播放时动态加载的 `libpulse.so.0` 不在单文件 ZIP 中，不能仅凭启动依赖表判断播放环境完整。功能验证见 [Linux 播放记录](media.md#linux-播放记录)。

[编译和输入检查](../scripts/ci/size_tools/svg_elf_build.py)逐个核对所有链接对象的编译命令。基线和三个试验组使用同一批对象：原样直链、只归档、只加 `-Wl,--gc-sections`、同时启用。原样重链接须与 mcpp 产物逐字节相同。用 [GNU ld 双重 trace](../scripts/ci/size_tools/svg_elf_link.py)核对实际抽取成员，对照每个程序各组的 NEEDED、SONAME、RPATH、RUNPATH。报告列出每节文件字节、文件头及空隙等余量、单列不占文件的 NOBITS，并以固定时间戳 Deflate 9 比较**只含一个可执行文件**的 ZIP。链接计时包括跟踪输出，不作构建速度基准。保留的链接日志和独立符号可能含本地路径，不随应用发布。

2026-12-21，WSL2 Arch 隔离副本，GCC 16.2.1、GNU ld 2.47、mcpp 2026.11.21.1，宿主 glibc 2.44。mcpp 未取得 SubOS 运行时声明，不是封闭交付环境。Release 使用 `-O2 -DNDEBUG -ffunction-sections -fdata-sections -fPIC`、静态 libstdc++。以下同批对照保留符号表，**没有使用 strip**，单位 B。

| 程序 | 直链 | 仅归档 | 仅段回收 | 段回收 + 归档 |
|---|---:|---:|---:|---:|
| 位图窗口 | 9,931,808 | 9,348,280 | 3,014,704 | 3,012,880 |
| SVG 窗口 | 9,931,808 | 9,926,184 | 3,514,992 | 3,514,760 |
| 空窗 | 9,935,336 | 9,355,904 | 2,850,376 | 2,848,552 |
| Dock | 10,090,064 | 9,519,720 | 3,238,192 | 3,236,368 |
| DataGrid | 10,164,416 | 9,584,984 | 3,029,008 | 3,023,088 |
| 图表 | 10,039,856 | 9,464,552 | 3,203,456 | 3,201,632 |
| 日期 | 10,029,368 | 9,454,024 | 3,156,504 | 3,154,680 |
| Markdown | 10,054,280 | 9,470,752 | 3,209,752 | 3,207,928 |
| PDF | 10,102,480 | 9,523,048 | 3,256,680 | 3,254,856 |
| 地图 | 10,085,992 | 9,510,696 | 3,270,416 | 3,268,624 |
| 3D | 10,012,936 | 9,437,672 | 3,063,168 | 3,061,344 |
| Studio | 11,258,240 | 10,687,936 | 4,518,080 | 4,516,288 |

- **先试段回收，不叠加计算归档收益。** Studio 仅回收少 6,740,160 B（59.87%），其中 `.text` 从 7,782,451 降到 2,901,342 B，另有 `.symtab`、`.strtab` 等节的变化。单文件 ZIP 4,369,766 → 1,793,045 B。此时再归档只少 1,792 B，而不是直接用 570,304 B 相加。两组归档实验都只有 SVG 窗口抽取了 25 个成员，其余程序不抽取。
- 同次构建核对 1,240 个 C++ 和 11 个 C 编译输入；另有脚本驱动的 `lab_studio_probe`，不计入上表。每种变体均核对原有动态依赖标签和搜索路径。路径不变不代表能在干净设备上运行；动态打开的 PDFium、系统库、许可、符号包、媒体和安装器不在 ZIP 内。
- `dev-lines` 是**另一个构建**，使用 `-g1 -gz=zlib`，不是给上述 Release 补符号。仅对两种探针的 8 个新副本[分离符号](../scripts/ci/size_tools/svg_elf_symbols.py)，校验三方 build ID、debuglink 名称及 CRC32、代码段一致性，独立调试文件恢复 `main` 到 `bitmap.cpp:4` 或 `vector.cpp:4`。SVG 直链副本从 18,301,912 B 变成 8,172,640 B，外置符号 11,179,040 B；段回收副本为 2,771,328 B，外置符号 8,563,784 B。符号存储成本不能忽略。尚未验证真实崩溃栈展开。
- Release 与分离符号后的 dev-lines 各跑一轮 Wayland / X11，每轮 2 种负载 × 4 种链接方式 × 2 种窗口系统，每项单独核对 3 次完整读回和 73 帧上传计数。各轮 48 张 400 × 240 读回通过，稳态 0 B 重传。Release 另有 80 次示例启动、8 次 Studio 注入回归通过。该轮快照早于 Linux 播放适配器接入，未测独立播放器或 Studio 的媒体播放。**WSLg、Xvfb 和 llvmpipe 不算物理 GPU、输入或多显示器验证。**

## Linux Studio 独立预设

[studio_linux.py](../scripts/ci/studio_linux.py)在**新源码副本**里添加 `ship-linux`，不修改检出目录的配置和产物。只在可信的 Linux x86_64 工作区运行。需要 Git、Python 3.11+、可用的 mcpp Linux GCC 工具链、GNU binutils、GDB、Vulkan 和桌面会话。用空闲的 Linux 本地目录，路径仅含字母、数字、下划线、点、斜杠和连字符。父目录必须存在，目标不能已存在。不要复用中断的构建；可从各轮的 `build/mcpp.log` 排查。

```bash
# 仅生成一份可查看、可自行构建的预设，不需 PDF 或桌面。
python3 -B scripts/ci/studio_linux.py /tmp/studio-preset --prepare-only
(cd /tmp/studio-preset/source && bash scripts/dev/build.sh --profile ship-linux --cache local -j 2 \
  -p third_party/plutovg -p examples/studio -p tests/studio)

# 完整实验：先按 Studio 文档准备可信的 Linux PDFium 和 300 页 Solar Atlas。
export CGPUI_PDFIUM=/absolute/path/to/libpdfium.so
export CGPUI_PDF_FIXTURE=/absolute/path/to/studio-atlas.pdf
# 已有 Wayland 会话时用 Xvfb 提供第二种窗口系统；也可只选 --system x11 或 wayland。
xvfb-run -a -s "-screen 0 1920x1080x24" python3 -B scripts/ci/studio_linux.py \
  /tmp/studio-measured --jobs 2 --system both
```

- [源码暂存](../scripts/ci/size_tools/studio_elf_source.py)依据 Git 文件列表和构建输入白名单，包含未忽略的本地源文件，统一换行并记录摘要。三个新目录分别用 [build.sh](../scripts/dev/build.sh) 和本地缓存构建，不假定已提交或依赖全局增量缓存。`--jobs` 是每轮并发，三轮串行。报告仅在完整验证后写入 `evidence/report.json`，状态为 `experiment_only`。不上传原始构建事件、编译数据库、map、调试包和本地文件。
- 两次候选都在 `-O2 -DNDEBUG -ffunction-sections -fdata-sections -fPIC`、静态 libstdc++ 基础上生成压缩的行信息（`-g1 -gz=zlib`），链接时加 `-Wl,--gc-sections`。**对照是路径归一化的 Release**：三个副本都对 C++ 加 `-ffile-prefix-map`，候选还对 C 加映射，所以显式选择 plutovg。比较[有效编译和链接输入](../scripts/ci/size_tools/studio_elf_inputs.py)时，仅消除路径、包实例号和上述实验因素的差异，保留其余参数顺序。所有构建都核验 Studio 和场景驱动只替换入口对象。
- 每轮用该轮对象[分别直链、段回收并出 map](../scripts/ci/size_tools/studio_elf_link.py)。对应原配置的重链接必须与 mcpp 原件逐字节相同。另查输入对象前后哈希和动态库标签。[GNU ld 归因](../scripts/ci/size_tools/studio_elf_map.py)逐段覆盖整个 `.text`，以 ELF 长度复核，填充单列；库和对象前 20 是两种分组，不能相加。记录诊断重链接时间和 Linux 等待子进程中最大的峰值 RSS（KiB），不是并发总内存或整轮构建峰值。
- 候选只在副本上分离符号。分别打开 `evidence/first/gc/runtime.zip` 和 `symbols.zip`，各只有一个文件。两轮候选还须[比对](../scripts/ci/size_tools/studio_elf_compare.py)程序、探针、完整对象归因、独立符号和两份 ZIP 的 SHA-256。不要把 `evidence/`、原始二进制、独立测试驱动或缓存目录算进应用包。
- [启动和场景](../scripts/ci/size_tools/studio_elf_runtime.py)使用独立 HOME，不继承 SDK 的 `LD_LIBRARY_PATH` 和其他 CGPUI 开关。检查加载器实际解析的启动依赖。每轮每种窗口系统对直链、段回收各做无 PDF、配置外部 PDF 的首帧启动，候选运行解包后的文件；另用同轮原配置对应的探针走[联合场景](studio.md#检查内容和证据边界)，不是让每个重链接变体都执行注入操作。
- [真实绘制栈](../scripts/ci/size_tools/studio_elf_stack.py)只启动本轮解包的段回收程序，不附加其他进程。运行目录不带符号。核验 build ID、debuglink 名称和 CRC32，再把单独解出的调试文件按 build ID 放入隔离目录。GDB 关闭自动加载和远程符号查询，按 mcpp 包名和版本映射到本轮源码，要求绘制、Dock、主函数顺序和源码行正确，继续运行至正常退出。不是崩溃转储验证。

### 2026-12-21 本轮测量

WSL2 Arch x86_64、mcpp 2026.11.21.1、GCC 16.2.1、GNU ld 2.47、GDB 17.2、宿主 glibc 2.44。每轮 1,221 个 C++ 和 11 个 C 编译单元，主程序和探针各链接 1,231 个对象。三份快照的源码摘要为 `4c88c8a719ed151f65e91ce5123fb2d0250f73cbec6fa50e0f03ae40849a807c`。两轮候选并发数分别为 5、3，对照为 3；中途中断且未生成构建记录的副本不计入。仅比较各自完整的三轮，不用上一节的 13 程序数据作为本轮分母。

| Studio 配置 | 直链 B | 段回收 B | 直链单文件 ZIP B | 段回收单文件 ZIP B |
|---|---:|---:|---:|---:|
| 路径归一化 Release，未 strip | 11,258,184 | 4,518,088 | 4,368,534 | 1,793,800 |
| 候选，含行信息 | 21,276,360 | 13,592,224 | 14,309,605 | 10,830,258 |
| 候选，已分离符号 | 9,266,528 | **3,631,520** | 3,934,912 | **1,613,190** |
| 独立调试文件，不随应用发布 | 13,184,576 | 10,527,448 | 10,377,477 | 9,219,629 |

- **同批 Release 只加段回收**少 6,740,096 B（59.87%）。两边都已分离符号时，候选直链到段回收少 60.81%。交付候选相对本轮未 strip 的 Release 直链少 7,626,664 B（67.74%）。三者基准不同，不能相加。压缩独立调试文件需要额外 9,219,629 B，纳入内部保留成本。
- 三轮直链和回收后的 `.text` 分别为 7,781,619、2,900,638 B（含填充 103,560、38,879 B），对象归因相同。减少最多的是 UI 包 3,455,227 B、静态 libstdc++ 559,451 B、renderer 184,877 B。UI 中 `element_builder_layout.o` 与 `element_builder_style.o` 分别从 180,380 和 120,198 B 降到零，仅指这个消费者中保留的代码，不代表可以删源文件。两轮候选使用段回收的诊断重链接约 1.37 秒，最大子进程峰值 224,320–224,476 KiB；不是冷构建速度。
- 两轮候选均通过哈希检查，段回收版本 build ID 为 `9f98f9860d891c54d9da350f3b807e89e0a6f77d`。在 X11 两次还原 `examples/studio/paint.cpp:6` → `examples/dock/scene.cpp:55` → `examples/studio/main.cpp:25`。解包目录仅 3,631,520 B，另计 PDFium 8,271,176 B 后为 11,902,696 B，加文档 1,249,154 B 后为 13,151,850 B。两项均以[清单盘点](resource-manifest.md)方式记录，未打进 ZIP。
- 24 次首帧启动和 6 次联合探针通过，启动时解析的 35 项系统依赖（含加载器）一致，Linux 媒体解码跳过。WSLg、Xvfb、llvmpipe 和注入输入仅用于功能回归。当前没有无 SDK 的干净主机、完整动态加载闭包、原生设备冷启动和交互 P95 证据。**只保留独立预设，不改默认 Release，不批准发行基线。**

### Linux Studio 优化矩阵

同一脚本加 `--matrix` 改做**五种配置各一份**的实验，不是上面的双重复。准备相同的 PDF 输入；目标目录仍须不存在。使用可识别 `-Oz` 的 GCC、支持 LTO 插件的 GNU ld 和本机可用的 Vulkan 驱动。

```bash
xvfb-run -a -s "-screen 0 1920x1080x24" python3 -B scripts/ci/studio_linux.py \
  /tmp/studio-matrix --system both --matrix --jobs 2 --launches 30 --scenarios 30
```

- [配置](../scripts/ci/size_tools/studio_elf_profiles.py)为路径归一化 Release、`ship-linux`（O2）、`ship-os`、`ship-oz`、`ship-lto`（Os + LTO）。四个候选都用段回收、压缩行表、符号分离。先看 O2 候选相对 Release 的组合变化，再比较 Os、Oz 相对 O2，最后只比较 Os + LTO 相对 Os。每组只重链接与 mcpp 相匹配的配置。核对 C/C++ 有效参数、对象内 GCC 插件选项与中间代码，LTO 的最终分区单列为 `<gcc-lto>`，不反推原库的独占收益。
- [计时](../scripts/ci/size_tools/studio_elf_timing.py)使用独立进程，父进程在启动前、子进程在第一次成功帧回调记录同一 `CLOCK_MONOTONIC` 的纳秒时间。校验时间戳唯一且在父进程启动和返回之间。仅在首帧退出模式下打开 `CGPUI_STUDIO_FIRST_FRAME=1`。退出和日志读取不计入；不提供 PDF 输入。启动样本没有独立的适配器回执。
- [场景探针](../scripts/ci/size_tools/studio_elf_scenarios.py)另计首组数据、首张 PDF 和地图与 3D 就绪，见[计时边界](studio.md#检查内容和证据边界)。三段均在读回前结束，后续像素、状态与上传断言仍须通过。每次检查适配器、软件标记、缩放、系统、文件摘要。各轮开始及批次结束核对可见的亲和性、电源状态和 ICD 清单，不保证期间无瞬时变化。
- 每种窗口系统、每类测试独立预热每组一次，之后每轮轮换首组。默认每组各 30 次；小于 30 次标为短测。每一类共用独立 HOME，文件缓存不清空。报告保留采样顺序、最近秩 P50/P95/P99 和中位绝对偏差。相对 Release 的 P95 增长超过 5% 进入 `review`；无标记也不等于通过。没有物理输入、显示器延迟、固定功耗或干净机器的冷缓存结论。

#### 2026-12-21 五组实测

WSL2 Arch，Core Ultra 9 275HX、llvmpipe（LLVM 22.1.8）、100%，Vulkan，GCC 16.2.1、GNU ld 2.47、GDB 17.2、mcpp 2026.11.21.1。五组构建输入摘要均为 `937847633a770ffdfd4ac72619a29af52ac60cefc9eb76c1414170243b27cd39`；每组 1,222 个 C++、11 个 C，主程序和驱动各 1,232 个链接对象。退出期间可能再次收到成功帧，早期时间戳重复的版本作废。在修正[一次性标记](../examples/studio/first_frame.cpp)后，Release 和 Os 增量编译该单元，其余三组从零构建。**不比较整轮编译时间，不作五组干净重复构建的声明。** 本批快照在后续修正子窗唤醒路由之前，不能视作更新后运行时的性能基线。

使用同一批构建分别在 Xvfb X11、WSLg Wayland 运行验证和计时。本机两份报告为 `build/devtools/r5/studio-linux-matrix-01/{x11,wayland}/report.json`。程序、探针、候选独立符号、ZIP 及对象归因在两次诊断重链接中一致。八次符号恢复均得到 Studio paint.cpp:6 → Dock scene.cpp:55 → Studio main.cpp:29。

| 配置 | 运行文件 B | 单文件 ZIP B | 单独符号 B | .text B | 含外置 PDFium B |
|---|---:|---:|---:|---:|---:|
| Release 未 strip | 11,258,520 | 4,368,855 | — | 7,781,939 | 19,529,696 |
| O2 | 3,631,552 | 1,613,421 | 10,528,992 | 2,900,894 | 11,902,728 |
| Os | 2,284,256 | 1,017,308 | 7,438,008 | 1,582,686 | 10,555,432 |
| Oz | 2,267,872 | 1,012,198 | 7,404,632 | 1,567,518 | 10,539,048 |
| Os + LTO | 2,042,592 | 908,702 | 4,100,896 | 1,420,318 | 10,313,768 |

- 相对同样回收段和分离符号的 O2，Os 减少 1,347,296 B（37.10%），Oz 减少 1,363,680 B（37.55%）。Oz 比 Os 只少 16,384 B。LTO 在 Os 基础上再少 241,664 B（10.58%），与未 strip 的 Release 相差 81.86%，后者**不是** LTO 单项收益。PDFium 不入 ZIP，合计列也不是含全部运行依赖的发行包。
- 全部 1,233 个 LTO 输入有选项和声明段；其中 26 个符号表为空但有声明数据。最终 .text 中 870,532 B 来自 LTO 分区。Os 诊断重链 1.12–1.22 秒，最大子进程峰值 220,696–220,772 KiB；Os + LTO 为 17.06–17.16 秒、355,536–355,704 KiB。LTO 的 DWARF 编译目录保留本机路径，符号不能外发，也未证明换目录后可复现。

**独立进程到首帧回调，毫秒**。每组每端 1 次预热后取 30 次，增长率以同端 Release P95 计算。另有各组各端带和不带 PDF 的启动各一次用于功能检查，不计入分位。

| 配置 | X11 P50 / P95 | P95 增长 | Wayland P50 / P95 | P95 增长 |
|---|---:|---:|---:|---:|
| Release 未 strip | 87.17 / 89.14 | — | 85.84 / 90.63 | — |
| O2 | 87.47 / 91.07 | +2.2% | 85.26 / 90.17 | -0.5% |
| Os | 93.43 / 95.68 | +7.3% | 91.73 / 97.50 | +7.6% |
| Oz | 92.96 / 96.60 | +8.4% | 92.10 / 96.11 | +6.0% |
| Os + LTO | 123.61 / 129.44 | +45.2% | 122.50 / 125.58 | +38.6% |

**X11 同图探针，毫秒**。每组另预热 1 次，取 30 次。与上表不同，首组数据不含进程创建、面板构造；两次切组分别计时，不把三个分位相加。

| 配置 | 数据 P50 / P95 | PDF P50 / P95 | 地图与 3D P50 / P95 |
|---|---:|---:|---:|
| Release 未 strip | 47.89 / 49.75 | 38.60 / 43.10 | 25.05 / 27.51 |
| O2 | 48.26 / 49.73 | 39.42 / 47.08 | 24.89 / 27.44 |
| Os | 49.56 / 51.83 | 37.52 / 45.05 | 33.64 / 37.62 |
| Oz | 50.17 / 54.27 | 37.67 / 43.00 | 32.82 / 34.51 |
| Os + LTO | 50.29 / 52.02 | 37.77 / 43.73 | 32.15 / 35.21 |

Wayland 场景为 **短测**（`--launches 30 --scenarios 5`）：每组预热 1 次再取 5 次，最近秩 P95 即最大值。地图与 3D 的 P50 跨 29.10–1,101.31 ms，各组最大值均在 1.10 秒附近，包含[等待](studio.md#wayland-等待)。O2、Oz、Os + LTO 的 PDF 最大值相对 Release 超过评审线，不据此给候选排名。未把短测并入 X11。

**决策：不更改默认 Release。** 两端 Os、Oz、Os + LTO 的启动 P95 均超过 5% 评审线，X11 地图与 3D 的 P95 分别增长 36.7%、25.4%、28.0%；Oz 的数据阶段也增长 9.1%。O2 的启动差异较小，但 X11 PDF 阶段增长 9.2%。优先复测 O2 的 PDF 开销和 Os 的地图与 3D 热点，补足硬件和 Wayland 样本，不将本机软件 Vulkan 的相对值外推成发行性能。
