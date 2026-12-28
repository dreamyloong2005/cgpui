# I5：开发应用主动授权的本地只读检查

这是一个**进程内**示例。已经运行的开发应用可在用户确认后，把当前窗口的一小部分数据交给只读面板。不接受 PID、地址、管道、文件、脚本或远程命令。它和能发动作、读像素的 [CG1 预览](preview-session.md)、能截图的 [Frame Inspector](frame-inspector.md) 是三个独立入口。

## 使用

```powershell
./scripts/dev/build.ps1 --release -j 2 -p examples/inspection
mcpp run --release -p examples/inspection lab_inspection -- --enable-inspection
```

Linux 用 `bash scripts/dev/build.sh --release -j 2 -p examples/inspection`；运行时可指定 `CGPUI_LINUX_BACKEND=x11` 或 `wayland`。不加 `--enable-inspection` 只运行 Progress，不安装检查回调，也不开检查窗。已启用时，操作 **Local inspection** 窗口：

1. 等待目标 **Progress A** 有成功帧。按 **S** 请求统计，或 **T** 请求树与统计。一次会话只能选一个窗口和一个范围，不自动授权。
2. 检查目标、范围和时限。提示已成功呈现且尺寸足够后，单独按 **Enter** 允许，**Esc** 拒绝。重复按键、组合键不确认。自请求起算 30 秒，等待确认也占用这段时间。
3. 在 Progress A 上操作。允许后，目标有新帧就刷新检查窗。统计仅有帧序号、绘制与提交命令数；选树时另有本帧节点顺序、父索引与角色。**Esc** 撤销。拒绝、撤销、过期、失效和断开都是终态，不能按键续期。

提示需要至少 400×220 逻辑像素。小于这个范围时不显示允许操作，只能拒绝或调整窗口。确认时同时检查刚呈现的提示和当前视口，避免缩小后仍允许盲按 Enter。[绘制指令回归](../tests/devtools/inspection_panel_test.cpp)还刻意向失效、过期和仅统计状态传入旧树，核对它不会出现在面板上。

## 接入已有开发应用

使用可选的 [devtools 叶接口](../include/cgpui/devtools/inspection.hpp)，不要让查看器持有 `FrameObserver` 或输入接口。[会话](../src/devtools/inspect/inspection.cpp)只由可信宿主在 UI 线程持有，每条本地连接一个不可复制的实例。默认禁用，显式构造为可用也只进入 idle。

- 宿主通过 `request(observer, request)` 绑定成功帧所属的观察会话、窗口和代际。允许时限为 1–60,000 ms，使用单调时钟。确认时原样提交窗口、范围和时限给 `approve`；任一项不同即拒绝。不同观察器即使产生相同窗口 ID、代际和帧号也不能互换。
- 只在显示时调用 `read(observer)`，每次核对身份、代际、有效期和最新成功帧。当前帧不可用时不发送旧数据。节点索引是帧内的，不表示可调用的句柄。输出不含控件名、业务键、文本、值、几何、事件、输入状态、截图或原生资源。没有截图授权选项。
- [示例宿主](../examples/inspection/host.cpp)显式排除检查窗，读回上限为零。内部观测器属于已启用的开发应用，可能在审批前采集原始帧用于绑定；**只有通过审批的投影能进入[展示层](../examples/inspection/panel.cpp)**。已经拥有观测器的应用应复用它，不能再装第二个。示例自己拥有窗口回调，接入时应合并已有回调。
- 到期不依赖目标持续重绘。宿主安排一次唤醒刷新面板，提前唤醒时以会话时钟为准。关闭任一窗口时保守断开，宿主释放观测器，不在撤销后保留旧树。实际移除可见内容仍须窗口能够重绘；撤销不会神奇擦除别人已经复制的内容。这不是针对同进程不可信代码的安全沙箱。

## 验证与成本

```powershell
./scripts/dev/test.ps1 --profile release -p tests/devtools inspection_
./scripts/dev/build.ps1 --release -j 2 -p tests/devtools
mcpp run --release -p tests/devtools lab_inspection_probe -- tree
```

[无窗测试](../tests/devtools/inspection_session_test.cpp)覆盖未启用、错误确认、缺帧、范围、用户拒绝、撤销、断开、超时及重绘失效。[重建测试](../tests/devtools/inspection_generation_test.cpp)令窗口 ID 和帧号复用，直接跳过关闭期间的轮询，旧授权仍然失败。

[独立原生探针](../tests/devtools/native_inspection.cpp)支持 `deny`、`statistics`、`tree`、`expire`。只向示例自己的授权界面注入按键，不从检查接口驱动业务输入。第 268 轮四组各过四模式。`expire` 在第二个目标帧后取消测试轮询，约 30.5 秒后一次性检查已显示过期状态、禁止读取且无法重新激活。下列时间是**观察到终态的时间**，不是定时器精度或显示延迟：

| 2026-12-22 Release | 过期复核 ms | 第 273 轮短会话 |
|---|---:|---:|
| Win32 Intel Graphics DX12 | 30,580 | 15/15 |
| Win32 Intel Graphics Vulkan | 30,606 | 15/15 |
| WSLg X11 llvmpipe Vulkan | 30,554 | 15/15 |
| WSLg Wayland llvmpipe Vulkan | 30,593 | 15/15 |

Wayland 上工具窗初次没有自动绘制，由目标首次成功帧补一次请求。Windows 上工具窗可先于目标就绪，改为等待目标成功帧再发起请求；第 273 轮双后端各遇到一次提前到达的时钟回调。见 `build/devtools/r5/i5-后端-轮次.log`、`m4-linux-05/i5-窗口系统-轮次.log`。这些是 T2 程序注入检查，不证明真人授权、读屏、像素或物理输入。

第 272 轮使用六份本地 Release 静态库，在独立临时 mcpp 工作区编译[无窗组合消费者](../examples/sdk_consumer/tools.cpp)，对照组只去掉申请、批准、读取和撤销调用。两组都执行原有按钮、旧句柄和禁用检查。MSVC /MT 为 793,600 → 797,696 B（+4,096）；Arch WSL2 GCC 为 5,819,584 → 5,825,000 B（+5,416）。只有启用组 map 出现 `InspectionSession`，两组都没有 `PreviewProtocol`、`PreviewHost` 或面板。第 274 轮重链并核对 11 个 Windows 常规消费者的 map 哈希，大小、直接导入与第 261 轮相同，均无会话符号。这是本地归档提取实验，不是正式 SDK 分发或完整检查窗开销。macOS、独立 Linux 和实物验收仍待补。
