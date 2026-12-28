# Progress 实验：直接调参和替换注册函数

两项都默认关闭。I4 可在[本地检查窗](frame-inspector.md#i4-临时参数编辑)试用。H5 **只保留为独立测试**：适用于预先约定的无状态计算，不能替代 [H4/H6 重建恢复](rebuild-progress.md)。普通应用、受控预览和授权检查都不加载 H5 模块。

另见 [H7 独立 JIT 对照](preview-jit.md)：仅在外部 Clang 进程执行有限表达式，结果交给已注册动作。未采用为默认方案。

## 复测

从根目录使用可信的本地构建。PowerShell 例子中，把 `$out` 设为本次 mcpp 输出目录（含 `bin` 的那层）。Linux 改用 `bash scripts/dev/test.sh`、`bash scripts/dev/build.sh`、`python3`，去掉 `.exe`，平台改为 `linux`。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/devtools -p tests/replacement -p tests/architecture
./scripts/dev/build.ps1 --release -j 2 -p tests/replacement -p examples/progress_logic -p examples/inspector -p examples/component_lab -p examples/inspection
python -B scripts/ci/check_preview_experiments.py --platform windows $out
& "$out/bin/tests-replacement/lab_replacement_probe.exe" --probe
$env:CGPUI_RENDERER = 'dx12' # Windows 另测 vulkan
& "$out/bin/tests-devtools/lab_edits_probe.exe" $env:CGPUI_RENDERER "$PWD/build"
```

联合构建放在测试之后。mcpp 在后续构建时可能清除不在当前图里的动态库副本；若缺失，重新运行联合构建，不要从工作目录搜索或加载同名文件。编辑探针需指定已有的临时目录，只在其中自己新建的子目录里改写夹具。Linux 设 `CGPUI_LINUX_BACKEND=x11` 或 `wayland`，`CGPUI_RENDERER=vulkan`，明确允许软件 GPU 时才在编辑探针末尾加 `--allow-software`。

## H5 同进程替换注册函数

1. [宿主](../tests/replacement/probe.cpp)只登记 `progress.next`。先按 v1 在 TestApp 里把 Progress 从 25% 调到 75%，观察到成功帧后才[加载同一构建里的指定模块](../tests/replacement/module.cpp)。不提供模块路径、符号名、进程 ID 或远程指令参数。无 `--probe` 返回 2。
2. [独立模块](../examples/progress_logic/progress_v2.cpp)导出三个固定 C 入口，只传 32 位整数。查询 ABI 版本和修订号后才切换。**加载本身会运行本机代码**；只在受信的生成目录测试。入口查询不是签名验证或安全沙箱，不允许模块向宿主传递 C++ 对象、注册异步回调或转移内存所有权。
3. 提交任务**之前**从[注册槽](../tests/replacement/slot.cpp)取得不可复制的使用凭据 `Lease`，在最后一个回调销毁后释放。只要有未完成任务、调用或保留的回调就返回 `busy`，不等待或强制切换。调用期间不持注册锁。版本向前且无人使用时，在锁内交换入口和模块引用，锁外释放旧引用；不声称操作系统立即卸载映像。
4. [测试](../tests/replacement/slot_test.cpp)阻塞一次真实跨线程调用，另测移动后的回调、多份凭据、模块引用寿命、空指针、不兼容 ABI、零版本和迟到版本。ABI 反例用宿主构造的错误描述，不加载不可信模块。未配合登记的任务或指针不受保护。

2026-12-22 Windows x64 PID 45336、Arch WSL2 x64 PID 841，各自切换前后 PID、窗口和滑块元素相同。相同输入 25，v1 返回 75，v2 返回 30；实际接续在 75 上执行 v2，下一帧为 **80%**。两端均拒绝忙时切换、ABI 不符及降版。测试使用预先构建的第二版，并非实时编译、原地修改机器码、保留任意 C++ 活对象或 JIT。未测 macOS。

## I4 双窗与包隔离

Windows Intel Graphics DX12 / Vulkan 与 Arch WSL2 X11 / Wayland llvmpipe 分别完成 10 个阶段。A / B 保持 25% / 75%。宽度 200 → 192，拒绝坏配置仍是 192，接受新配置变为 128，再修改为 120。直接关闭检查窗，等待会话自行释放，另建观测器读回两窗，均恢复为 128 和原色。输入来自 TestContext，Windows 测试时桌面锁定；不是物理键鼠、屏幕出光或实物跨屏验收。

[产物检查](../scripts/ci/check_preview_experiments.py)查九个最终文件中的 I2 Grid / Flex 检查窗标记、I4 文案与 H5 入口字节，以及消费者旁是否误放独立模块。检查窗是布局标记的唯一阳性对照；受控预览即使共享链接输入，也不应带入这些标记。[离线反例](../tests/ci/preview_experiments_fixture_test.py)另测缺失和意外携带。它是已知标记检查，不等同于完整链接来源证明、安装包或 SDK 审计。

| Release 文件大小 B | Windows x64 | Arch WSL2 x64 |
|---|---:|---:|
| 空窗 / 按钮 | 1,869,824 / 1,932,800 | 10,067,336 / 10,066,952 |
| Progress / 预打包效果 | 1,933,824 / 1,952,768 | 10,071,048 / 10,071,032 |
| I5 只读 / CG1 预览 | 1,975,808 / 2,101,760 | 10,240,936 / 3,415,224 |
| 编辑器 | 2,348,544 | 4,039,952 |
| H5 测试宿主 / 独立模块 | 1,024,512 / 102,912 | 1,868,400 / 15,256 |

### Linux 未使用代码回收

两个检查工具用同一份对象列表链接。第 473 轮 Linux CG1 预览不接受编辑指令，却带有编辑器代码和全部三条 I4 文案。只为[检查工具](../examples/inspector/mcpp.toml)和[替换实验](../tests/replacement/mcpp.toml)的 Linux 链接启用 `-Wl,--gc-sections`。没有改变工作区 Release、SDK、优化级别或去除符号。GCC 16.2.1、mcpp 2026.11.21.1，宿主 glibc 2.44，非封闭发行环境。

| 同功能 ELF，单位 B | 原链接 | 回收后 | 差额 |
|---|---:|---:|---:|
| CG1 预览 | 10,811,728 | 3,415,224 | −7,396,504 |
| 编辑器 | 10,810,848 | 4,039,952 | −6,770,896 |
| H5 测试宿主 | 10,087,760 | 1,868,400 | −8,219,360 |

回收后 CG1 不再含三个标记或 `ProgressEdits` 函数，编辑器仍有。两个工具的动态依赖和搜索路径未变，H5 宿主依赖集合相同、顺序有变化。X11、Wayland 均重跑回收前后的 `lab_inspector --smoke` 和 [CG1 探针](../tests/ci/preview_session_probe.py)，每次分别验默认拒绝和显式授权，末次请求号 73 / 77。Windows 两个后端另跑烟测、原文件监听及 CG1。对照仅限这些开发工具文件，不是普通应用体积、启动或交互性能结论。
