# Android / iOS 最小链接与启动探针（M01）

[开发计划](superpowers/plans/android-ios-development-plan.md) ·
[源码](../examples/mobile_demo/) · [支持边界](non-goals.md)

2026-12-16，基线 `f98762ff` 加本地修改。**G0-Android 和 G0-iOS 均未关闭**。
本批只验证原生宿主能否加载 C++23 库并实际调用 CGPUI core；屏幕上的
`CGPUI core: OK` 是系统控件，不是 CGPUI 首帧。没有测试触控、IME、GPU 呈现或性能。

## 证据矩阵

| 目标 | 版本、架构、页大小 | 结果 |
|---|---|---|
| Android 真机 | `aarch64-linux-android`，arm64-v8a，API 24 | NDK 链接、ELF 和 APK 校验通过；未连接真机，未运行 |
| Android 模拟器 | `x86_64-linux-android`，API 24 default，4 KiB | 安装、冷启动、status=0；run 1291475114 |
| Android 模拟器 | 同上，API 35 default，4 KiB | 安装、冷启动、status=0；run 791648783 |
| Android 模拟器 | 同上，API 35 google_apis_ps16k，16 KiB | 安装、冷启动、status=0；run 2069484345 |
| iOS 真机 | `aarch64-ios`，arm64，候选 iOS 18.0 | mcpp 识别目标，缺 iphoneos SDK；未编译、签名或运行 |
| iOS 模拟器 | `aarch64-ios-sim`，arm64，候选 iOS 18.0 | 缺 iphonesimulator SDK；未编译或运行 |

这三次使用同一个 debug APK，SHA-256 为
`bd3d6ee1c3c8f9babf02084b239e84e13afa14b895a4b045a41e8af66bfe3d2f`。
使用本机调试签名，其他环境重建不要求同哈希。当前仅证明 x86_64 探针在 API 24 能启动；
完整应用的最低版本须再考虑 Vulkan 1.1、字体、输入和真机结果。版本、刷新率预算和发布条件未冻结。

## Android 复跑

已验证 Windows 11 x64，PowerShell 7、Python 3.12、mcpp 2026.12.13.2、
MSVC 19.44（宿主）、mcpp 管理的 NDK r30 / 30.0.16248370（Clang 21、bionic、
静态 libc++）、JDK 17、Gradle 8.10.2、AGP 8.8.2、Android SDK 35、
Build Tools 35.0.0、platform-tools、Emulator 36.5.10。先安装上述 SDK 包并设置
`ANDROID_HOME`、`JAVA_HOME`，将 mcpp、Gradle 放到 PATH，或设置 `MCPP` 并传入
`--gradle` 指定 Gradle 8.10.2 的可执行文件。不要直接使用本机另一套 Gradle 9。

从仓库根目录执行：

```powershell
# 首次允许 mcpp 解析 NDK、Gradle 下载插件和 aapt2，以后可加 --offline。
python scripts/dev/android_probe.py
# 仅当希望在指定设备上安装/替换 org.cgpui.probe 并冷启动时：
adb devices -l
python scripts/dev/android_probe.py --offline --serial emulator-5582
# 也可重复传 --serial；换成已授权设备的实际序列号，勿把模拟器记成真机。
```

模拟器示例（新建时选择未占用的名称、端口，等待开机后再部署）：

```powershell
sdkmanager --install 'system-images;android-35;default;x86_64'
'no' | avdmanager create avd -n cgpui_api35 -k 'system-images;android-35;default;x86_64' -d pixel_6
emulator -avd cgpui_api35 -port 5582 -no-snapshot -gpu swiftshader_indirect
```

另两行的镜像为 `system-images;android-24;default;x86_64`（pixel）和
`system-images;android-35;google_apis_ps16k;x86_64`（pixel_6）。
按运行日志里的实际 page 字段判断页大小，不从镜像名称推断。

本次 Windows 工作区的三个 AVD 已关机，位于派生目录，不在默认 AVD 列表里。
若仍保留这些目录，可在仓库根目录设置
`$env:ANDROID_AVD_HOME = (Resolve-Path build/mobile/m01/research/avd).Path`，
运行 `emulator -list-avds` 后选择 `cgpui_m01_api24`、`cgpui_m01_api35` 或
`cgpui_m01_page16`，无需重复创建。AVD 不属于验收凭据或 APK 运行依赖。

[驱动](../scripts/dev/android_probe.py)分别调用仓库 build 包装脚本，只构建
`-p examples/mobile_demo`，从 mcpp 的 JSON 结果选择精确目标产物。Gradle 只编译 Java、
打包和签名，不维护第二份 C++ 源清单。根目录 `build/mobile/android/` 下：

- `gradle/outputs/apk/debug/cgpui-probe-debug.apk`、`SHA256SUMS`、`jniLibs/<ABI>/`：
  保留未剥离的探针库；拆分调试符号保留在 mcpp 指纹目录，非发布符号包。
  NDK NOTICE 和 NOTICE.toolchain 放入 APK 的 `assets/licenses/android-ndk/`。
- `<ABI>.log`、`<ABI>-elf.log`、`alignment.log`、`signature.log`：检查机器类型、
  全部 LOAD 段至少 16 KiB 对齐、JNI 导出、仅依赖 libc/libm/libdl、APK 内库逐字节一致、
  `zipalign -c -P 16` 和签名。运行库不额外分发 libc++_shared.so。
- `launches/<run>/`：构建指纹、设备 ABI、模拟器标识、安装和启动日志、APK 哈希及
  `CGPUIProbe` 日志。只接受本次随机 run 的唯一成功结果，不清空设备 logcat。
  本次额外保存了三个模拟器的 `screen.png`。脚本默认只构建，不部署或截图。

共享探针在工作线程上检查真实的 `make_asset_cache_key`、路径归一化、固定哈希、
`std::expected` 错误分支、异常展开与 RTTI。返回值 1/2 表示 core 成功/错误分支不符，
3 表示动态类型错误，4–6 表示工作线程未完成或异常。Android 用 JNI、iOS 用 C 接口，
都不传出 C++ 对象。此处同步 join 只用于有界自检，不是应用主循环或服务调度模型。

## iOS 待验步骤

[UIKit 宿主](../examples/mobile_demo/ios/)是独立 Debug 工程。已解析工程对象引用，
不是 Xcode 编译证据。以下是本机实际尝试的目标，在 SDK 检查处分别返回 2：

```powershell
./scripts/dev/build.ps1 -p examples/mobile_demo --target aarch64-ios --offline --strict
./scripts/dev/build.ps1 -p examples/mobile_demo --target aarch64-ios-sim --offline --strict
```

在 Apple Silicon Mac 上用完整 Xcode 确认两个 SDK、模拟器运行时及授权设备。
用仓库的 build.sh 对上述两种目标分别构建 `packages/core` 和 `examples/mobile_demo`，
核实 LLVM 23.1.3、实际 sysroot、SDK libc++ 和各对象的 Mach-O 平台/部署版本。
将各自的 `libcgpui_mobile_probe.a`、`libcgpui_core.a` 放入
`build/mobile/ios/{iphoneos,iphonesimulator}/arm64/` 对应目录，不混用同架构的两种平台。
用 Xcode 打开 `Probe.xcodeproj`，选择相应目标；真机另需设置自己的 Team 和可签名的 Bundle ID。
分别记录最终链接、签名、启动及 scene 日志中的 `CGPUIProbe status=0`。未验证前不提供一键部署命令。

## 依赖与回归

- mcpp 2026.12.13.2 在 Windows 默认选择 MSVC；显式 CLI `--toolchain android-ndk@30.0.16248370`
  在最小共享库上也报 provider 不匹配。用 `[workspace.target.<triple>]` 固定 NDK 与 API 后通过。
  `-p tests/core --target aarch64-linux-android` 的 build.mcpp 由 MSVC 编译并在宿主执行。
- `third_party/plutovg`、`third_party/lunasvg` 已分别以 arm64 Android 编译为静态库，
  未链接进探针。stb 为源码依赖，图片解码、HarfBuzz/FreeType、CoreText 仍待移动端验证。
  Android 在 mcpp 中为 `os = "linux", env = "android"`，不能用桌面 renderer/app 包代替；
  M02 须排除 Wayland、XCB、fontconfig 和 Linux pkg-config。
- 宿主 `python scripts/dev/compile_shaders.py --check` 返回 1：Vulkan 输出匹配，8 个 Metal
  文件与 HEAD 一样在本机报 stale。Windows Slang 2026.1-52-gc8ddf20bb 与
  [macOS 生成版本](shaders.md)不同，6 个仅版本行不同，另 2 个有临时变量名变化。
  未覆盖生成物，iOS 仍需按对应 SDK 编译 Metal。
- Windows：`scripts/dev/test.ps1` 分别指定 `-p examples/mobile_demo`、`-p tests/core`、
  `-p tests/architecture`，通过 1、4、266 项；`python tests/ci/android_probe_test.py` 通过 5 项。
  WSL Arch Linux（mcpp 2026.11.21.1）复跑共享探针、结构测试和 Python 探针检查通过。
  Windows 全量 Python CI 发现的跨盘临时目录与直接执行 .sh 问题，分别在同盘临时目录与
  WSL 重跑对应测试通过；不构成原生 macOS 验证。
