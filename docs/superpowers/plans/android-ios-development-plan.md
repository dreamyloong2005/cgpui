# CGPUI Android / iOS 开发计划

状态：P0 / M01 实施中。[探针、复跑命令及验收记录](../../mobile-probe.md)单独维护。
Android 已完成双 ABI 链接及 x86_64 模拟器启动；arm64 真机与 iOS 尚未验收。移动端不在正式支持矩阵内。

规划基线：当前本地提交 `f98762ff9edbfa3467f02fb89f9311d709811357`。
实施每个阶段前重新检查源码和工作树；保留并行修改，不用历史桌面测试替代移动端验收。

## 1. 目标与首期范围

让同一份 CGPUI View、布局、状态及绘制代码运行在 Android 和 iOS 原生应用中。
优先交付 Android 的端到端示例，同时验证 iOS 工具链；再通过 iOS 第二个实现检验共享接口。

首期目标：

- Android：`arm64-v8a` 真机、Vulkan；模拟器作为补充，不能替代真机 GPU 验收。
- iOS：arm64 真机、Apple Silicon 上的 arm64 模拟器、UIKit + Metal。
- 单个活动内容窗口；对多个原生 scene 的回调和资源保持隔离，不承诺首期实现平板多窗口产品体验。
- 共享示例包含文字、图片、按钮、可滚动列表和可编辑文本，支持触控、软键盘及安全区。
- 基础字体回退、中文及 emoji 输入、剪贴板、文件选择、打开 URL、无障碍及签名安装。

最低 Android API、iOS 版本、NDK/Xcode/SDK 版本在 P0 用实际编译与运行结果确定。
手写笔高级数据、相机、地图、通知、复杂桌面工作台和应用商店正式发布属于后续增量。
平台不具备的桌面菜单、标题栏、独立弹窗能力必须通过能力结果反馈。

现有 [Non-goals](../../non-goals.md) 仍是当前支持声明。阶段完成时可记录实验支持，
只有 P7 验收通过后才调整正式支持矩阵；保持历史 GPUI 桌面 parity 记录的含义。

## 2. 当前源码与主要缺口

| 位置 | 当前情况 | 本计划需要补充 |
|---|---|---|
| [app manifest](../../../packages/app/mcpp.toml) | 只选择 Windows/Linux/macOS 平台包 | Android/iOS 平台依赖和明确的目标匹配 |
| [target.hpp](../../../include/cgpui/platform/target.hpp) | Apple 全部按 macOS，其余默认 Linux | Android/iOS 识别；保留桌面公开名称的兼容入口 |
| [native_surface.hpp](../../../include/cgpui/platform/native_surface.hpp) | Win32、Wayland、X11、Metal handle | Android surface；Metal handle 的 iOS 生命周期和所有权 |
| [event_pointer.hpp](../../../include/cgpui/core/event_pointer.hpp) | 鼠标式指针事件 | 接触点 ID、来源、阶段、取消及多点触控 |
| [platform_window_lifecycle.hpp](../../../include/cgpui/platform/platform_window_lifecycle.hpp) | 窗口创建、焦点、最小化等状态 | 前后台、surface 独立生命周期、内存压力 |
| [window.hpp](../../../include/cgpui/core/window.hpp) | 已有 IME placement/preedit 基础 | 软键盘控制、遮挡区域、安全区与方向变化 |
| [renderer manifest](../../../packages/renderer/mcpp.toml) | 文本绑定桌面字体实现 | Android 字体来源；审查共享 CoreText 的 iOS 可用性 |
| [build support](../../../tools/mcpp/cgpui_build.cppm) | Vulkan SDK 和 macOS shader 检查带宿主假设 | 区分宿主生成工具、Android 目标库和 iPhone SDK |

可复用部分包括 core 值类型、View/Element、布局、UI 状态、文本模型、
绘制命令、CPU renderer planning、图片处理及已经解耦的渲染算法。
桌面 Cocoa/AppKit 应用壳不直接复用于 UIKit；Android 也不能按 Linux 桌面包选入 Wayland/XCB/fontconfig。

## 3. 模块分工

以下路径是实施时的预定归属。每个阶段先确定叶文件接口，再实现行为。

| 归属 | 责任与建议落点 |
|---|---|
| `include/cgpui/core/`、`src/core/` | 触控、生命周期和视口值类型；建议独立 `event_touch.hpp`、`event_application.hpp`、`viewport_metrics.hpp` |
| `include/cgpui/platform/`、`src/platform/` | 平台接口、能力反馈；Android/iOS 系统头留在私有实现 |
| `packages/platform-android/`、`src/platform/android/` | JNI、surface、输入连接、原生调度、系统服务；按职责拆分文件 |
| `packages/platform-ios/`、`src/platform/ios/` | UIKit scene/view、UITextInput、系统服务和 Metal layer 宿主 |
| `src/renderer/vulkan/` | Android Vulkan surface、呈现和资源恢复；共享绘制路径继续复用 |
| `src/renderer/metal/` | iOS Metal 能力、drawable、目标 SDK；共享绘制路径继续复用 |
| `src/renderer/text/` | 字体字节、shaping、glyph raster 与缓存；拆开桌面 fontconfig 和可复用算法 |
| `include/cgpui/ui/`、`src/ui/` | 手势竞争、点击/长按/拖动/滚动、键盘避让策略与运行时协调 |
| `examples/mobile_demo/` | 共享 View；`android/` 和 `ios/` 仅放薄原生应用壳及打包元数据 |
| `scripts/dev/`、`scripts/ci/`、`tools/mcpp/` | 可重复构建、部署、测试与目标感知的构建辅助 |

约束：

- 保持 [Architecture](../../architecture.md) 的依赖方向，platform/renderer 不包含 UI 头。
- 公共聚合头只转发；非模板实现放 `.cpp`/`.mm`，内部状态放私有头。
- 不把移动逻辑堆到 `ui.cpp`、大型 `runtime_*`、平台入口或 renderer 入口中。
- 新模块同时提供行为测试和结构测试，接入各 suite 的 `[test] discover`。
- 保留桌面接口兼容；如确需破坏兼容，单独记录迁移方案和受影响消费者。
- 继续使用 mcpp 构建 C++。Gradle/Xcode 负责原生宿主、资源、签名与包；不新增 xmake。

## 4. 阶段与验收门槛

### P0：工具链与依赖可行性

任务：

- 冻结两端最低系统版本、SDK、编译器、C++ runtime、真机与模拟器矩阵。
- 用 mcpp 验证 Android/iOS 的实际目标识别、交叉编译、SDK/sysroot、架构及宿主 `build.mcpp`。
- 编译最小 CGPUI core 消费者，检查用到的 C++23 标准库、异常/RTTI、线程和链接行为。
- 核对 lunasvg/plutovg、图片、字体及 shader 依赖；构建宿主工具时不得误用目标库。
- Android APK 先装入最小 native library；iOS device/simulator 分别链接最小库并启动。
- 确定资源、运行库、许可证和符号文件的打包方式；验证目标 SDK 要求的 ABI/页大小兼容性。

交付：版本矩阵、最小原生宿主、可复制命令、编译/安装/启动日志和待补工具链问题清单。

**G0：按平台独立取得真实链接与启动证据，分别记作 G0-Android、G0-iOS。** mcpp 不支持某目标或依赖时，
先完成独立的工具链问题定位与所需支持工作，再继续该平台；不能用改目标名称或桌面编译冒充通过。
Android 可独立推进，iOS 的 SDK、模拟器及签名验证必须在 macOS + Xcode 上执行。

### P1：共享平台契约

任务：

- 添加移动平台识别，优先匹配 Android、区分 Apple 平台；桌面入口维持原行为。
- 定义逻辑视口、framebuffer、scale、安全区、键盘遮挡的坐标与单位，规定一次转换和更新顺序。
- 分开逻辑窗口、应用活动状态和 native surface 可用状态；surface 消失不等于 View 被关闭。
- 定义触控开始/更新/结束/取消和稳定 contact ID；保留鼠标、外接键盘和无触控平台行为。
- 明确 runtime 所在线程、跨线程投递、唤醒及失效回调规则；沿用现有窗口 token/延迟回收契约。
- 为系统已经拥有主循环的宿主提供最小接入方式，避免在 Activity/UIKit 回调中嵌套桌面 `run()`。
- 将移动系统服务设计成可异步完成的接口；不在 UI 主线程阻塞等待文件选择等结果。

**G1：状态转移、触控取消、坐标变换、回调隔离及公共头测试通过；Windows/Linux/macOS 相关回归通过。**
新增状态每项必须有实际 Android/iOS 调用方或确定测试，不预建未用的全能移动抽象。

### P2：Android 首条完整链路

任务：

- 使用薄 Activity + 自定义 SurfaceView/JNI 宿主，分别实现应用、surface、输入、调度桥接。
- 处理 `ANativeWindow` retain/release，注册 Android Vulkan 扩展和函数装载；排除桌面 surface 库。
- 接入 Choreographer/按需唤醒，避免空闲忙循环；UI/native 回调遵守 G1 线程规则。
- 从打包资源读取图片和测试字体；先用已知字体显示真实文字，再补系统字体来源。
- 接通最小单点点击与拖动滚动通路，使共享 demo 显示清屏、形状、图片、文字，并能触控按钮和滚动列表。
- 本阶段提供首条交互链路；手势竞争、多点交互及惯性等完整行为在 M06 完善。

**G2：arm64 Android 真机首帧和交互通过；日志明确设备、GPU、API、surface 与 renderer 身份。**
模拟器截图、桌面 Vulkan 测试和纯逻辑 fixture 单独记录。

### P3：生命周期与资源恢复

任务：

- 覆盖暂停/恢复、窗口失焦、旋转、尺寸/密度改变、surface 销毁重建及低内存通知。
- 无 surface、不可呈现或后台状态不提交新帧；未完成回调不会访问已释放 native 对象。
- 区分短暂 surface 不可用、可恢复的呈现失效和终止错误；用类型化结果，不解析错误字符串。
- 定义恢复后重绘、纹理/glyph 缓存重建、待上传内容保留或失效的规则。
- 取消失效手势及 IME 会话；恢复同一逻辑 View 的状态，不重新初始化整个应用。
- 示例通过应用级数据保存恢复应对进程重建；框架不承诺自动序列化所有实体或执行退出回调。

**G3：每台验收设备至少 30 次前后台/重建循环、20 次旋转/尺寸切换，零崩溃和失效对象访问。**
记录每轮可达对象、GPU 资源与内存趋势；稳定后连续增长须解释并修复。
进程死亡后单独启动恢复用例，不能把短暂停顿恢复当成进程重建验证。

### P4：触控、文本、布局与字体

任务：

- Android pointer index 与 contact ID 分开；iOS 对接稳定 touch 标识，覆盖多点和取消。
- 在 UI 层处理点击/长按/拖动/滚动竞争、触控阈值及惯性；兼容点击只合成一次，避免双击发。
- 使用系统密度和安全区更新布局；键盘提供遮挡信息，由明确策略决定滚动、避让或缩小视口。
- Android 实现 InputConnection，iOS 实现 UITextInput；输入不简化成硬件按键。
- 桥接 native UTF-16/NSRange 与现有 UTF-8 文本偏移；覆盖组合态、选择、替换、删除和候选位置。
- 用中文、emoji/ZWJ、组合字符、RTL 和多行输入验证编辑；密码场景检查系统候选与日志行为。
- Android 字体发现与 HarfBuzz/FreeType 算法解耦，支持系统和应用字体；不依赖桌面 fontconfig。
- 审查 CoreText/字体缓存的 iOS 兼容性；验证 fallback、缺字、彩色 emoji 和动态字体缩放。

**G4：共享 demo 的按钮、列表和编辑器完成同一组真机操作，文本字节与选区结果可断言。**
截图只能证明外观，不能代替输入/状态断言。高刷新率和不同 density 下阈值保持逻辑一致。

### P5：iOS 第二个实现

前置 G0-iOS 和 G1；可在 Android 开发期间先完成最小宿主与首帧探针。

任务：

- 新增 UIKit scene/view/controller 实现，保持 AppKit 和 Cocoa 桌面入口独立。
- 由 UIView 提供 CAMetalLayer，明确 layer、device、drawable 和 runtime 的所有权及释放顺序。
- 按 device/simulator SDK 生成或验证 Metal shader；移除构建辅助中固定 macOS SDK 的假设。
- 接入 CADisplayLink/按需调度，处理无 drawable、进入后台、方向变化、安全区和内存警告。
- 完成 P4 的触控、UITextInput、字体和键盘桥接；复用共享 demo、状态机与手势实现。
- 在 scene 断开后取消旧回调，检查重连不会跨 scene 派发输入或资源释放。

**G5：iPhone 真机和 iOS 模拟器分别启动及呈现；真机完成 G3/G4 同等用例。**
iOS 的最低版本和 Metal 能力来自 G0；不继承当前 macOS 26.0 的部署下限。

### P6：系统能力、无障碍与移动布局

任务：

- 接入剪贴板、原生文件选择和 URL；区分完成、取消、拒绝和不支持。
- 文件选择结果保留 Android content URI/iOS 安全作用域资源的权限与生命周期，避免假装成普通路径。
- 资源/缓存/用户文档分开，进程重启后不依赖之前临时路径；首期主流程离线可运行。
- Android 返回键/系统返回手势只消费一次，区分取消编辑、关闭应用内层级和交还系统。
- 将现有可访问性语义树桥接 TalkBack/VoiceOver，覆盖 role、label、value、focus 和 action。
- 可访问性节点 ID 稳定，边界与实际布局一致；大字体、安全区和屏幕阅读器操作能完成示例流程。
- 检查手机竖屏、横屏和平板窄/宽视口；明确桌面特有菜单/弹窗的能力结果与应用内呈现方案。

**G6：两端原生服务、取消流程和屏幕阅读器可完成核心任务；能力表中无伪造成功。**

### P7：打包、性能与支持声明

任务：

- 输出 APK/AAB；iOS 输出可在授权设备安装的签名包及可复用库分发方案。
- C++ 构建仍由 mcpp 驱动；Gradle/Xcode 从确定的产物目录消费目标库，不重新维护第二份 C++ 源文件清单。
- 分开宿主/目标/架构/SDK 缓存，保存 shader、运行库、许可证、符号文件和精确源码信息。
- 先用 G2/G5 测量结果确定帧耗时、内存和功耗预算，再设回归阈值；同时记录 GPU 呈现和 CPU 指标。
- 在固定设备执行滚动、输入、图片加载、恢复及持续运行用例，检查丢帧、空闲唤醒和热降频影响。
- CI 执行共享逻辑/结构测试、Android 构建与模拟器、macOS 上的 iOS 构建与模拟器；真机任务单独留证。
- 更新支持矩阵、Getting Started、依赖、示例、生命周期和移动开发文档；桌面 parity 历史证据保持独立。

**G7：从干净环境按文档可重建、签名安装并完成测试；包/源码/设备日志可互相对应。**
模拟器、真机、逻辑测试、未执行/阻塞项分列；未运行的平台不标记支持。
正式商店上架另行处理账号、隐私和发布授权。

## 5. 工作批次与依赖

每批按先测试后实现、相关回归、结构检查、文档更新和审查收口。
发生真实构建或运行故障时先使用 `diagnosing-bugs` 建立可重复反馈循环。

| 批次 | 工作 | 前置 | 可审查交付 |
|---|---|---|---|
| M01 | Android/iOS 工具链与最小链接，分平台独立验收 | 无 | G0-Android/G0-iOS、版本与设备矩阵 |
| M02 | 平台识别、依赖选择与目标构建辅助 | M01 对应平台通过 | 排除桌面包的依赖清单与测试 |
| M03 | 生命周期、视口、触控值类型及宿主接入接口 | M01 任一平台通过 | G1 共享接口与状态机测试 |
| M04 | Android 宿主、JNI、Vulkan 首帧与最小触控示例 | M02（Android）、M03 | G2 真机示例 |
| M05 | surface/前后台恢复、回调与资源回收 | M04 | G3 生命周期记录 |
| M06 | UI 手势、安全区和软键盘策略 | M03、M04 | 手势及布局回归 |
| M07 | Android 输入连接、字体与文本 | M05、M06 | Android G4 |
| M08 | iOS UIKit、Metal、shader 与调度 | M01（iOS）、M02（iOS）、M03 | iOS 首帧与恢复 |
| M09 | iOS 输入、字体、触控与键盘 | M06、M07、M08 | G5 和跨平台文本用例 |
| M10 | 系统服务、资源访问与无障碍 | 两端 G4/G5 | G6 能力矩阵与真机记录 |
| M11 | 发布产物、性能基线与自动化 | M10 | G7 包、重建和回归凭据 |
| M12 | 桌面回归、文档和支持声明审查 | M11 | 明确范围的移动支持版本 |

M01、M02 按平台记录子项，Android 通过即可推进 M03 和 Android 后续工作；
iOS 适配仍须通过自身的 G0-iOS 与 M02，不能沿用 Android 的验证结果。

Android 主路径：M01（Android）→ M02（Android）/M03 → M04 → M05/M06 → M07。
后续收口：M07、M08、M06 → M09 → M10 → M11 → M12；M08 另受 iOS 工具链子项约束。
M08 在 Mac 可用时与 Android 实现并行；所有共享契约改动由同一负责方协调，避免两端重复设计。
完成 M01 后根据实际缺口、人力、设备和签名条件估算工期；各批以验收门槛推进。

## 6. 测试与凭据

| 层级 | 测试位置/方式 | 必须覆盖 |
|---|---|---|
| 公共数据与 UI | `tests/core/`、`tests/ui/` | 状态顺序、contact ID/取消、坐标、手势、IME 偏移转换、布局 |
| 模块结构 | `tests/architecture/`、`tests/header_cleanliness/` | 叶文件、聚合头、依赖方向、源文件注册和桌面选择不变 |
| 平台宿主 | 新平台 suite 和原生宿主测试 | attach/detach、线程、token、服务取消、scene/Activity 重建 |
| 渲染 | `tests/renderer-neutral/`、目标 renderer suite | 共享绘制、真机像素结果、surface 恢复、资源释放与帧调度 |
| Android | Gradle 测试、adb 部署及真机操作 | 安装/启动、输入法、返回、旋转、恢复、TalkBack |
| iOS | Xcode 测试、模拟器及授权真机 | device/simulator 链接、输入法、scene、键盘、安全区、VoiceOver |
| 桌面回归 | 现有 mcpp 包和脚本 | Windows/Linux/macOS 的相关测试；当前 native macOS 待验收项独立保留 |

新增 `.cpp` 测试登记到所属 suite 的 `[test] discover`；新增 `.cpp`/`.mm` 来源接入所属 member。
测试设备、无障碍权限或 SDK 不可用时记录阻塞/跳过及原因，不把未执行算通过。
每个 gate 保存：源码提交/dirty 差异、工具与 SDK 版本、命令、产物哈希、设备/GPU、
测试数量与结果、耗时、截图或日志、已知限制及重跑方式；证据写到派生输出目录。
P0 成功后将真实可运行的移动构建/部署命令写入脚本；本计划不虚构尚未验证的 mcpp iOS 命令。

## 7. 风险与处理

| 风险 | 最早发现阶段 | 处理方式 |
|---|---|---|
| mcpp/NDK/iOS 目标或 C++23 库不完整 | P0 | 最小可执行探针、隔离上游支持问题，阻塞该平台对应 gate |
| Android 错选 Linux、iOS 错选 macOS 包 | P1/P2 | 优先目标识别、依赖图断言与独立交叉链接测试 |
| renderer 把 native surface 等同逻辑窗口 | P1/P3 | 独立生命周期、代际/token 校验与重建测试 |
| IME 偏移、组合态和 emoji 删除损坏 | P4 | 明确 UTF-8/UTF-16 转换，文本/选区断言及真机输入 |
| 两端复用中夹带 AppKit/fontconfig/宿主 SDK | P0/P5 | 目标感知 manifests、私有平台实现、依赖与 shader 检查 |
| 文件资源权限或异步回调越过关闭边界 | P3/P6 | 资源租期、取消结果、失效 token 和进程重建用例 |
| 高刷新率耗电、恢复后缓存增长 | P3/P7 | 按需调度、基于设备的预算和持续压力测试 |
| 无可用 Mac、设备或签名身份 | P0 | 将平台状态标为阻塞；继续独立的 Android/共享工作 |

实施前需在 P0 记录的选择：最低系统/设备矩阵、可用 Mac/iPhone、NDK/Xcode 版本、
签名条件、首期库分发格式、目标刷新率、首期功能冻结范围及维护负责人。

## 8. 完成定义与状态

移动端支持完成须同时满足：两端 G0–G7 的适用门槛、共享示例真机流程、
结构与相关桌面回归、可重建安装包、文档与能力矩阵、明确的限制及可复查凭据。

- [ ] P0 工具链与依赖可行性。
- [ ] P1 共享平台契约。
- [ ] P2 Android 首帧。
- [ ] P3 生命周期与恢复。
- [ ] P4 触控、文本、布局与字体。
- [ ] P5 iOS 实现与同等验收。
- [ ] P6 系统能力与无障碍。
- [ ] P7 打包、性能、回归及支持声明。

M01 目前只验证 core 消费者，不是 CGPUI 渲染示例。G0-Android 等待 arm64 真机；
G0-iOS 等待 macOS + Xcode、模拟器和授权 iPhone。两端均未放行后续批次。
