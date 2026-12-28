# 音视频 · C8 本地播放

[lab_media](../examples/media) 在 Windows 使用 Media Foundation 和 XAudio2。[Linux](#linux-本地播放) 与 [macOS](#macos-本地播放) 共用 DIB / [Motion JPEG](#motion-jpeg-avi) 读取器，音频分别使用 libsndfile + PulseAudio 和 AudioToolbox + Core Audio。macOS 新路径仍待原机验证。视频由 CPU 上传到 UI 纹理。打开后默认暂停、音量 15%，**按空格才开始播放**。按 **O** 重开当前音频输出；以 [`--outputs`](#指定音频输出) 启动时，按 **D** 切换设备。

## 生成和验证样本

从仓库根目录运行，目标目录必须不存在，父目录需已存在。

```powershell
python -B scripts/dev/media_fixture.py --output sync-fixture
$env:CGPUI_MEDIA_FIXTURE = (Resolve-Path ./sync-fixture).Path
./scripts/dev/test.ps1 --profile release -p tests/media
python -B tests/ci/media_fixture_test.py
./scripts/dev/build.ps1 --release -j 2 -p examples/media
mcpp run --release -p examples/media lab_media -- sync-fixture/sync.avi examples/media/sync.srt
```

也可省去路径，以 `CGPUI_MEDIA_FILE` 指定本地 WAV 或 AVI。播放器获得焦点后，空格播放或暂停，左右键跳转 1 秒，Home 回到零点，上下键调节 5% 音量，M 静音。拖动进度条只预览时间，松开才定位；Esc、失焦或丢失指针捕获取消拖动。播放完后可重播。设 `CGPUI_EXIT_AFTER_FIRST_FRAME=1` 时等到视频首帧已上传或音频已预缓冲即退出，不验证实际播放。

**R** 切换倍速，**C** 切换字幕，**F** 进出全屏，**Esc** 优先取消拖动，否则退出全屏。进入全屏时隐藏视频控件，单击画面显示或收起；键盘仍然有效。第二个文件参数是可选的 UTF-8 SRT，不自动查找。只传媒体文件时不显示 CC 按钮。示例字幕对应上面命令中的 6 秒视频。

[生成器](../scripts/dev/media_fixture.py)只用 Python 标准库，内容为原创，逐帧写文件，不需要第三方视频、字体、FFmpeg 或编解码器。测试目录不进入默认应用和 SDK。两个文件合计 28,231,576 B：

- `sync.wav`（1,152,044 B）：6 秒，48 kHz、双声道 PCM16。每秒前 40 ms 左声道 1 kHz、右声道 2 kHz，两端有短包络，其余静音。
- `sync.avi`（27,079,532 B）：320 × 180、25 fps、150 帧。24 位 BI_RGB 自下向上，逐帧交错相同的 PCM，每帧 1,920 个双声道采样帧。逐秒变色、显示帧号和时间码，每秒第一帧的白色闪块与提示音同时开始。文件级测试按 RIFF 长度和 idx1 索引检查全部块，PCM 与 WAV 逐字节比较，按显示坐标查颜色和闪块。

## 授权分段音频

[可选包 `cgpui.media-range`](../packages/media-range/mcpp.toml)提供 [`open_range_wave`](../include/cgpui/media/range_wave.hpp)。用于宿主已获准读取、长度和版本已知、允许按字节定位的单个音频对象。默认拒绝。这个包本身不解析 URL，不代为申请权限，不联网、不读本地文件、不把它注册为播放器的默认后端。

宿主在取得授权后绑定一个对象的传输回调，负责固定来源、TLS、访问许可、禁用重定向、截止时间和响应头解析。示例中的 `read` 是该回调，`bytes` 和 `etag` 来自同一对象，`output` 是应用选定的输出工厂。会话名只用作本地别名，不把任意输入拼入请求：

```cpp
using namespace cgpui::media;
std::stop_source revoke;
RangeGrant approved{true, bytes, etag, read, revoke.get_token()};
MediaSession session([approved](const std::filesystem::path& key, std::stop_token stop)
                         -> Result<std::unique_ptr<Decoder>> {
  if (key != "approved-clip") return std::unexpected(Error::unavailable);
  return open_range_wave(approved, stop);
}, output);
session.open("approved-clip"); // 预缓冲后暂停
// 权限到期时由宿主执行 revoke.request_stop(); session.close();
```

- [传输约定](../src/media/byte_range/fetch.cpp)：在解码工作线程上按 `Range: bytes=first-last` 和 `If-Match` 读取。只接受 206、原始字节编码、完全一致的首尾偏移、总长度、写入量与强 ETag。标签含双引号共 3–128 字节，内部为可见 ASCII，不含空格、双引号和反斜杠。拒绝整文件 200 回退、短写或版本变化。ETag 用于版本一致性，不是授权凭据。
- [格式](../src/media/range_wave/open.cpp)：打开只读 44 B 标准头，单段 RIFF/WAVE，16 B 的 PCM 格式块紧接 data，小端交错有符号 PCM16、单或双声道、8–192 kHz。检查数据长度、帧对齐和字节率；其他块、RF64、压缩或未知长度不支持。
- [读取与取消](../src/media/range_wave/reader.cpp)：每次最多取 64 KiB，单窗口缓存，每块 PCM 不超过 40 ms。定位到目标时刻或之后的首个完整帧，定位本身不读网络。取消、错误或迟到的响应不推进游标；不自动重试。撤销后拒绝再从缓存读取；撤销不能收回已交给设备的音频，宿主还须关闭会话。传输实现须响应传入的停止令牌且不可保留缓冲区或字符串视图。

运行 `./scripts/dev/test.ps1 --profile release -p tests/media_range` 或 `bash scripts/dev/test.sh --profile release -p tests/media_range`。用[内存传输](../tests/media_range/range_protocol_test.cpp)和[假输出会话](../tests/media_range/range_session_test.cpp)测试，不发网络请求，不证明实际 HTTPS 服务、播放器联网、直播或视频流可用。

## 授权 HTTP 音频

另选 [`cgpui.media-http-wave`](../packages/media-http-wave/mcpp.toml) 时，可在上述解码工作线程改用 [`open_http_wave`](../include/cgpui/media/http_wave.hpp)。只接收宿主已批准的单个静态 WAV 对象；不能把地址栏、文档或播放列表中的任意 URL 当成授权。宿主须先完成访问策略、来源与解析目标检查，并从可信来源提供含文件头的精确总字节数和带引号的强 ETag。示例中 `trusted_url` 等三项均来自同一份授权，不接受从重定向或响应中另选对象：

```cpp
HttpWaveGrant clip{WaveAccess::https, trusted_url, bytes, etag, revoke.get_token()};
// 在上面 MediaSession 的工厂中捕获 clip，保留本地别名检查，最后调用：
return open_http_wave(clip, stop);
```

- [端点](../src/media/http_range/endpoint.cpp)：默认 `denied`。生产模式仅 `https://域名/路径`，隐式 443，域名和路径均为 ASCII；路径段只允许字母、数字、点、下划线与连字符，不允许空段、单独的点或双点段、转义、用户信息、查询和片段。无代理、凭证、Cookie、重定向和整文件回退。不支持需要签名查询串的地址。
- [响应](../src/media/http_range/headers.cpp)：HTTP/1.1 206，最多 16 KiB 头；核对 Content-Length、Content-Range、ETag 和 WAV 类型，拒绝内容压缩、分块传输与跳转。按 HTTP 栈交付的头与正文核对长度和版本，不检查底层 TCP 尾随字节。解码与缓存仍遵守上述 44 B / 64 KiB 限制。
- [Windows](../src/media/http_range/win32.cpp) 链接 WinHTTP，每项同步操作配置 5 秒超时，在操作间检查截止时间和取消，不能保证阻塞中立即中断或总耗时严格小于 5 秒。[Linux / macOS](../src/media/http_range/curl.cpp) 链接 libcurl ≥ 7.85，要求线程安全初始化及异步 DNS，单次传输超时 5 秒。两端均保留 TLS 证书与域名验证。不改默认播放器或 Studio 的启动、依赖和网络策略。

常规 `tests/media_http` 成员无网络请求。显式运行下列第二条命令，才会启动私有 IPv4 回环服务；传入同次构建的 [http_wave_loopback_test](../tests/media_http/http_wave_loopback_test.cpp) 可执行文件的绝对路径。仅测试模式允许 `http://127.0.0.1:非特权端口`。Linux / macOS 的第一条命令改用 `bash scripts/dev/test.sh --profile release -p tests/media_http`。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/media_http
python -B scripts/ci/media_wave_loopback.py "$exe"
```

[回环服务](../scripts/ci/media_wave_loopback.py)逐一验证三个正常请求（头、首窗口、8 秒处到末尾）和六个拒绝用例（重定向、整文件、版本变化、压缩、错区间、截断）。缓存内定位不得多发请求。回环通过只证明对应平台的明文 HTTP 传输与解码，不证明外部 HTTPS、证书、扬声器、视频流或直播。

## 授权分段 AVI

[独立包 `cgpui.media-range-avi`](../packages/media-range-avi/mcpp.toml) 通过 [`open_range_avi`](../include/cgpui/media/range_avi.hpp) 读取授权的有限长度 AVI 1.0 对象。与 WAV 共用 [`RangeGrant`](../include/cgpui/media/byte_range.hpp)、撤销、强 ETag 与响应校验，不链接 WAV 解码器、HTTP、渲染器或设备适配器。上面的会话工厂改为 `return open_range_avi(approved, stop);` 即可，宿主提供相同契约的单对象读取回调。这不是将网址传给本地文件解码器。

- 只接受紧邻的 `LIST hdrl`、`LIST movi` 与尾部 `idx1`，头部到第一包前最多 64 KiB。视频为流 0、24/32 位 BI_RGB，音频可选，必须是流 1 的 PCM16。只接收非空的 `00db` 和 `01wb`，不接受嵌套记录、空重复帧、压缩视频、多段 AVIX 或需要特殊播放顺序的索引。
- [打开](../src/media/range_avi/index.cpp)仅取头与尾表，逐项检查相对 `movi` 标识的偏移、长度、填充、标志和连续覆盖；单次最多 64 KiB，不整表复制。仍有解码器自己的有界帧与 PCM 包描述符。定位只改游标，第一次取样才加载目标窗口。[读取时](../src/media/avi/decode.cpp)再次核对对应的真实块头与完整包长，失败不发布部分帧。未访问的包不作内容正确性承诺。本地 `open_avi` 仍扫描真实块，不使用此索引捷径。
- [窗口](../src/media/range_avi/window.cpp)在大帧跨段时最多保留一个 64 KiB 传输窗口和头部。撤销也会阻止缓存读取；已经输出的样本仍由宿主负责停止。没有自动重试、后台下载、直播、网络播放器或持久磁盘缓存。
- 长 PCM 包按至多 40 ms 切片。连续成功读取同一个包时沿用已核对的包头，不再为每个切片重新拉取首窗口；换包、定位或切片读取失败后，必须重新核对包头。每次补充数据仍检查区间、ETag 和撤销。[长包回归](../tests/media_range_avi/long_pcm.hpp)用一张小图和两个 PCM 包，要求顺播 251 片时仅拉取 3 次媒体窗口、总计 160,668 B，不计头部和索引。

先按[生成和验证样本](#生成和验证样本)设置 `CGPUI_MEDIA_FIXTURE`，再运行 `./scripts/dev/test.ps1 --profile release -p tests/media_range_avi` 或 `bash scripts/dev/test.sh --profile release -p tests/media_range_avi`。除[异常响应与延迟读取](../tests/media_range_avi/range_avi_test.cpp)及[跨窗口索引](../tests/media_range_avi/range_avi_index_test.cpp)，还要有[本地文件传输对照](../tests/media_range_avi/range_avi_sync_test.cpp)的 150 帧、150 个音频块与 100 次定位，不得用跳过代替。三项不访问网络或输出设备。

## 授权 HTTP 视频

[可选包 `cgpui.media-http-avi`](../packages/media-http-avi/mcpp.toml) 将上面的索引式 AVI 读取器接到与 WAV 共用的 [HTTP 传输包](../packages/media-http-range/mcpp.toml)。两个解码包互不依赖。由应用先授权同一个已知长度和版本的静态对象，使用 [`HttpRangeGrant`](../include/cgpui/media/http_range.hpp)；`HttpWaveGrant` 与 `WaveAccess` 保留为类型别名。使用规则与[音频](#授权-http-音频)一致，不能直接打开未批准的 URL。

```cpp
using namespace cgpui::media;
std::stop_source revoke;
HttpRangeGrant approved{HttpRangeAccess::https, trusted_url, bytes, etag, revoke.get_token()};
MediaSession session([approved](const std::filesystem::path& key, std::stop_token stop)
                         -> Result<std::unique_ptr<Decoder>> {
  if (key != "selected-video") return std::unexpected(Error::unavailable);
  return open_http_avi(approved, stop);
}, output);
session.open("selected-video");
```

- [视频工厂](../include/cgpui/media/http_avi.hpp) 固定请求 `Accept: video/x-msvideo`，只接受它或 `video/avi`、`video/vnd.avi`。媒体类型按工厂绑定，不靠路径后缀推断，不回退到音频或其他解码器。每个区间都要求相同的强 ETag。若响应过期，游标保持不变；只有调用者显式重试且服务仍能提供已授权的原始版本时，才能继续交付。
- 运行 `./scripts/dev/test.ps1 --profile release -p tests/media_http_avi` 或 `bash scripts/dev/test.sh --profile release -p tests/media_http_avi` 只验默认拒绝与取消。另用 `python -B scripts/ci/media_avi_loopback.py "$exe"` 显式启动[本机回环](../scripts/ci/media_avi_loopback.py)，传入同次构建的 [http_avi_loopback_test](../tests/media_http_avi/http_avi_loopback_test.cpp) 绝对路径。8 次 GET 包含 3 次元数据、末帧、错版本与同位置重试、首帧、错 MIME；另外检查 PCM、EOS 与撤销。此测试不请求公网服务，也不测试 TLS、真实音频设备或屏幕。

## 授权分段 Motion JPEG

已知长度的 MJPG/PCM16 AVI 有两种可选入口。宿主已有单对象读取回调时，选择 [`media-range-mjpeg`](../packages/media-range-mjpeg/mcpp.toml)，在解码工作线程调用 [`open_range_mjpeg(approved, stop)`](../include/cgpui/media/range_mjpeg.hpp)，其中 `approved` 是 [RangeGrant](../include/cgpui/media/byte_range.hpp)。若使用上节的 `HttpRangeGrant`，改选 [`media-http-mjpeg`](../packages/media-http-mjpeg/mcpp.toml)，调用 [`open_http_mjpeg(approved, stop)`](../include/cgpui/media/http_mjpeg.hpp)。两者都不会注册为播放器默认入口。

- 复用[索引读取](#授权分段-avi)与[本地 JPEG 帧检查](#motion-jpeg-avi)。视频流 0 必须是 MJPG、索引和实际包头都是非空 `00dc`；音频可选，仍是流 1 的 `01wb`。每包限一张完整的基线 JPEG，不支持空重复帧、拼接双场或缺表。分段 DIB 与 MJPG 入口相互拒绝，不以压缩解码器回退；本地 `open_avi_mjpeg` 的 DIB 兼容不变。
- 打开只取头和索引，定位不发请求。每次按需取至多 64 KiB，传输层保留一个窗口；这是传输限制，不是总内存。另有索引、最多 16 MiB 的压缩包、解码临时存储和 RGBA 画面。跨窗错误不交付半帧或推进游标。授权撤销后，已有缓存和原授权不能再用。恢复同一对象时须由宿主重新批准并核对对象、长度和版本，用新授权重新打开，再定位到保存的位置。
- HTTP 仍要求 AVI 的响应类型，单张 `image/jpeg` 不合格。该入口不是摄像头 multipart 流、直播或自适应码率播放。只有选择分段 MJPG 才会在分段读取链路中引入现有图像解码依赖，DIB 读取包不反向依赖它。

### 图片与视频联合解码

[联合消费者](../tests/media_images/mixed_decode_test.cpp)显式依赖 `renderer` 与 `media-mjpeg`。它在一个进程中保持本地 MJPG 解码器打开，依次解码 PNG、损坏的 PNG、动画 GIF 和独立 JPEG，再跳至另一帧并回放。检查容器内外同一 JPEG 的 RGBA 逐字节一致、错误状态、早先返回的图片与帧时长。运行 `scripts/dev/test.ps1 --profile release -p tests/media_images`（Linux / macOS 改用 `scripts/dev/test.sh`）。只写临时样本，不要求设备、网络或外部媒体文件。联合消费不替代独立分段程序的链接与体积检查。

分段检查器的 `--images` 在分段测试之后单独运行该成员，不启用网络，也不将结果计入 9 或 12 个分段程序的导入报告。Phase G 手动触发时在 Windows / Linux 显式使用该选项。Phase H 的 macOS Debug 全工作区测试通过成员登记包含该程序。工作流配置不等于原机已运行。

### 一次验证四个分段读取成员

在仓库根目录执行 [分段读取检查](../scripts/ci/media_range_smoke.py)。脚本按顺序独立运行四个成员，自动生成本地 DIB 样本，检查 9 个程序的名称、数量和完成标记。多程序成员的标记必须紧跟各自的成功行；单程序成员若由 mcpp 直接输出，则必须依次出现相邻的 `Running bin/<程序名>`、完成标记和同名成功行。不会打开视频窗口或音频设备。常规运行不创建套接字：

```sh
python -B scripts/ci/media_range_smoke.py --profile release
```

明确加 `--loopback` 时，脚本从两次 HTTP 测试各自新生成的编译数据库定位程序，不搜索旧构建目录。随后分别在临时的 `127.0.0.1` 端口验证 9 个 WAV 和 8 个 AVI 请求。一次退出成功、缺样本、重复日志或其他测试的标记都不足以通过。Phase G 的 Windows / Linux 以及 Phase H 的 macOS 仅在手动触发工作流时执行该回环检查。托管环境或本机的回环结果不代替实际获准的 HTTPS 服务。

加 `--mjpeg` 才追加两个成员，共 12 个程序。它不隐含网络许可。生成独立的 `sync-mjpeg.avi` 后，[内存回调](../tests/media_range_mjpeg/range_mjpeg_test.cpp)覆盖跨窗失败、取消、撤销、损坏和格式互拒，[文件回调](../tests/media_range_mjpeg/range_mjpeg_sync_test.cpp)与本地解码对照 150 对音视频样本、100 次非整帧定位和双轨结束。另加 `--loopback` 才会运行第三组[私有回环](../scripts/ci/media_mjpeg_loopback.py)，共 19 次 GET。三个桌面的手动工作流使用扩展组。

- 前 11 次验证解码器遇到过期响应时同位重试、撤销后显式重新授权并重读元数据，以及拒绝错误 MIME。
- 后 8 次验证[会话](../tests/media_http_mjpeg/session.hpp)在 1.002230 秒首次打开、挂起、撤销及重新授权。两次有效打开各读三段元数据和第 25 帧所在窗口，不读第 0 帧。旧授权恢复和重开均须失败，不允许额外请求或输出尝试。用双声道假输出消费 1,920 个采样帧，核对进度增加 40 ms 和图像切换到第 26 帧。它不测真实设备时钟、扬声器或面板。

```sh
python -B scripts/ci/media_range_smoke.py --profile release --mjpeg --loopback --audit-imports
```

### 分段读取的直接依赖

在四成员检查上加 `--audit-imports` 可以单独离线核对依赖，也能与 `--loopback` 一同使用：

```sh
python -B scripts/ci/media_range_smoke.py --profile release --audit-imports
```

[检查器](../scripts/ci/size_tools/media_range_imports.py)从各成员本次的编译数据库确定程序。Windows 用同工具目录的 dumpbin，Linux 用 readelf 的 NEEDED，macOS 解析 arm64 Mach-O 并核对导入符号所属库。基本组为六个非 HTTP 和三个 HTTP 程序；加 `--mjpeg` 后分别是八个和四个。前者不得直接依赖 WinHTTP 或 libcurl，后者应仅引入对应平台的一个动态传输库。所选组的全部程序须来自同一配置，检查后复核文件身份和摘要，全部通过才在末行输出 JSON（配置、文件字节、SHA-256、直接依赖）。不把不同测试程序的体积差当成启用功能的净成本，也不推断传递依赖、动态加载或实际网络行为。

第 844 版在 Windows x64 以 Release、`--mjpeg --loopback --audit-imports` 从空构建目录运行，六成员 12/12。WinHTTP 向三个私有回环分别发送 9、8、19 次 GET。八个非 HTTP 程序只直接导入 kernel32.dll，四个 HTTP 程序另有 winhttp.dll。MJPG 的后 8 次请求验证工作线程从保存位置打开、挂起、撤销及重新授权，输出设备为测试替身。未覆盖远端 HTTPS、实际扬声器或系统睡眠。

另用[隔离规则](../scripts/ci/size_tools/media_http_policy.py)检查默认消费者：Windows Studio 组和 Linux 体积实验禁止选入分段包的对象，即使对象被放进已有组件。PE 直导入、ELF NEEDED 和 [macOS 四程序](#macos-直接导入核对)均排除这些 HTTP 库。只核对实际纳入相应报告的程序，Linux 的 SVG 对照没有独立播放器。

## macOS 本地播放

实现分为三个可选包，不改变通用会话、Windows 和 Linux 的依赖。只用于 macOS 桌面，不能据此推断 iOS 可用。

- [media-audiofile](../include/cgpui/media/audiofile.hpp)：播放器将非 `.avi` 文件交给 AudioToolbox。只接受可信、路径稳定、可定位的本地普通文件，WAV / AIFF / CAF，8–192 kHz 整数采样率、单或双声道交错有符号 PCM16，最长 7 天、最大 8 GiB。检查数据区和帧数，按绝对采样帧定位，读取不超过 40 ms 一块。同步原生调用只能在返回后检查取消。不是通用 AVFoundation 视频或流媒体后端。
- [media-coreaudio](../include/cgpui/media/coreaudio.hpp)：打开时解析默认端点或明确指定的 UID。AUHAL 只启用输出，按设备整数采样率（8–384 kHz）接收单或双声道分平面 Float32。工作线程提交和回收[八槽 PCM 队列](../src/media/coreaudio/pcm.cpp)，每槽至多 1 MiB。回调线性插值，支持 0.5–2 倍变调，缺数据时补零但不推进源时钟。不是保调或高质量带限重采样。暂停保留相位与缓冲；复位清空队列。设备失效、采样率改变或有积压且连续 3 秒无进展时报告输出不可用，不以墙钟模拟播放。
- [media-coreaudio-devices](../include/cgpui/media/coreaudio_devices.hpp)：独立播放器用它枚举和订阅。Studio 只链接视频读取器与默认输出路径，固定静音。播放计数以 HAL 请求消费的**源采样帧**为准，不扣除扬声器和系统缓冲延迟；没有设备欠载计数时显示 `unavailable`，不记为零。

[无设备时钟回归](../tests/media_render/pcm_timing_test.cpp)比较 48 → 32 kHz 整块与分块提交。回调恰好取完一包、下次及时补包时保留小数相位；实际补零或采样步长超过剩余帧时丢弃未满足的步长，不扣后续数据。超时只统计运行中确实有积压的时段，暂停和空闲不计入，继续提交不能掩盖停滞。

在 macOS 上先执行 12 个离线检查，自动生成临时样本、检查解码、PCM 队列和只读设备快照，不打开播放流。若要继续测真实端点，另在新目录生成两份样本，逐条显式授权：

```bash
python3 -B scripts/ci/media_macos.py --profile release
python3 -B scripts/dev/media_fixture.py --output sync-fixture
python3 -B scripts/dev/media_fixture.py --mjpeg --output mjpeg-fixture
export CGPUI_MEDIA_FIXTURE="$PWD/sync-fixture" CGPUI_MJPEG_FIXTURE="$PWD/mjpeg-fixture"
bash scripts/dev/build.sh --release -j 2 -p examples/media -p tests/media_player
CGPUI_TEST_AUDIO=1 bash scripts/dev/test.sh --profile release -p tests/media_player coreaudio
CGPUI_TEST_AUDIO=1 bash scripts/dev/test.sh --profile release -p tests/media_player output_
CGPUI_TEST_AUDIO=1 mcpp run --release -p tests/media_player lab_media_probe -- metal
CGPUI_TEST_AUDIO=1 mcpp run --release -p tests/media_player lab_media_probe -- metal --mjpeg
CGPUI_TEST_AUDIO=1 mcpp run --release -p tests/media_player lab_media_captions -- metal --fullscreen
```

[会话验收](../tests/media_player/coreaudio_session_test.cpp)要求 WAV、DIB、MJPG 各一组暂停、恢复、100 次非整帧定位和 288,000 帧顺播记录。分别检查 44.1 kHz 单声道、48 kHz 双声道、变速、重开、指定输出与监听；不能把其他平台分支的 SKIP 当作通过。[窗口验收](../tests/media_player/native.cpp)要求同一 Cocoa 窗口、Metal 设备、像素读回、一个解码器和两次输出打开。验证的是关闭媒体和取消窗口关闭请求，不签收接受原生关闭、最小化、真实按键、拔插或物理声画同步。另在 [Studio](studio.md#回归和原生探针) 复验隐藏暂停和恢复。

字幕测试默认只读合成静帧，显式授权后必须有 `sync.avi`，不能退回静帧。确认输出 `source=AVI output=CoreAudio muted=1`、七次字幕读回、`enter=ok`、`restore=ok` 和 `extra_uploads=0`。探针按 Metal 图层找到本窗口，等 [AppKit 全屏切换完成通知](../tests/media_player/caption_surface_macos.mm)，再核对视口和帧缓冲，不能仅凭样式位推断动画完成。此项暂停预缓冲，不验证连续播放。离线 CI 中的[乱序和过早通知测试](../tests/media_player/caption_transitions_test.cpp)不创建窗口。

仅 `lab_media_captions -- … --fullscreen` 对应的全屏探针把单张 RGBA8 读回上限从 64 MiB 提至 128 MiB，覆盖 6016 × 3384 和 7680 × 4320；按实际帧缓冲而非逻辑尺寸计。不是显存保证，其他探针和应用的默认预算不变。

### macOS 直接导入核对

在同一份干净源码中以同版本工具链构建四个 Release 消费者，保留该次构建的 `build.ninja`、对象、链接参数和未移除符号表的可执行文件。在原机或复制到本地后指定**同一个** `bin` 目录：

```bash
bash scripts/dev/build.sh --release -j 2 -p examples/hello_window -p examples/component_lab -p examples/media -p examples/studio
python3 -B scripts/ci/check_media_macos.py /absolute/path/to/release/bin
```

[检查器](../scripts/ci/check_media_macos.py)只读取薄 arm64 macOS Mach-O 文件。按[符号表、未定义符号区间和依赖序号](../scripts/ci/size_tools/macos_imports.py)核对来源，不按二进制里的字符串猜测。两种空窗不得直接依赖三个音频框架，播放器和 Studio 须有音频输出导入；只有独立播放器可有音频文件解码、设备监听导入。打印各自字节、SHA-256 和媒体直接导入，不执行被测程序。

只支持保留双层命名空间和标准符号表的构建；缺表、来源不明或格式不支持时拒绝报告。不是全量依赖闭包、实际链接对象、死代码、动态加载或可归因净增的证明。原机结果、链接输入、签名包和安装体积仍须另验。

### macOS Release 显式链接输入

在独立干净目录的 Apple Silicon 原生终端中，可用[同一次构建检查](../scripts/ci/media_macos_release.py)代替上面的两条命令。在有需要的 SDK 和 mcpp 的环境中执行，勿并发改动源文件或复用其他进程的输出目录：

```bash
MACOSX_DEPLOYMENT_TARGET=26.0 python3 -B scripts/ci/media_macos_release.py -j 2 > media-release.json
```

只接受成功返回的完整 JSON。脚本经 `scripts/dev/build.sh` 请求四个 Release 成员，不启动应用或音频。按本次构建返回的目标目录和四个产物，先后两次检查直接导入；其间核对 [Ninja 的显式响应文件输入](../scripts/ci/size_tools/darwin_edges.py)、[编译数据库、构建历史和 arm64 macOS 对象](../scripts/ci/size_tools/darwin_inputs.py)。不把工作区内其他程序的编译行或 order-only 文件算作链接输入，不保存包含宿主环境的原始构建事件。

[媒体来源和所属包](../scripts/ci/size_tools/media_darwin.py)须同时匹配。两种空窗均不应链接媒体实现；Studio 与播放器均需基础媒体、控件、DIB、MJPG 和 Core Audio 输出。只有播放器应有 AudioToolbox 文件读取和设备监听两个额外包。报告列出程序字节与摘要、对象输入顺序和摘要、媒体包计数及图、日志、编译数据库摘要。Phase H 手动触发时在单独的 Release 作业中打印程序汇总；合成测试不触发 Release。

仅支持识别的 mcpp 链接规则和常规 Mach-O 对象，不支持任意工具链包装或 LTO 位码。Ninja 历史可包含增量复用；显式输入不证明每个对象都留下了机器码，仍需逐符号映射、等功能对照和签名包实测，不能按输入文件大小求和估算安装增量。

## Linux 本地播放

需有 C++ 构建环境、Vulkan 和图形会话。播放有声文件还需要 PulseAudio 兼容服务。编译时检测 `pulse/pulseaudio.h` 与 `sndfile.h`，首次打开对应后端时才解析 `libpulse.so.0` 与 `libsndfile.so.1`；编译时没有头文件或运行时没有对应库，该后端返回 `Error::unavailable`，不回退到假时钟。无声 AVI 不打开音频设备。示例只处理可信本地文件。

```bash
python3 -B scripts/dev/media_fixture.py --output sync-fixture
export CGPUI_MEDIA_FIXTURE="$PWD/sync-fixture"
# 可选：用同一份 WAV 生成无损压缩对照；没有此文件时明确跳过 FLAC。
flac -s -o "$CGPUI_MEDIA_FIXTURE/sync.flac" "$CGPUI_MEDIA_FIXTURE/sync.wav"
bash scripts/dev/build.sh --release -j 2 -p examples/media -p tests/media_player
bash scripts/dev/test.sh --profile release -p tests/media
export CGPUI_RENDERER=vulkan CGPUI_LINUX_BACKEND=x11  # 或 wayland
mcpp run --release -p examples/media lab_media -- "$CGPUI_MEDIA_FIXTURE/sync.avi" examples/media/sync.srt
# 以下命令明确启用默认输出并保持静音；测试不改变系统音量。
export CGPUI_TEST_AUDIO=1
bash scripts/dev/test.sh --profile release -p tests/media_player
mcpp run --release -p tests/media_player lab_media_probe -- vulkan
mcpp run --release -p tests/media_player lab_media_captions -- vulkan --fullscreen
```

- [media-avi](../include/cgpui/media/avi.hpp) 独立于 UI 和操作系统解码器。单段 AVI 1.0，单路 24/32 位 BI_RGB，允许没有音轨或单/双声道 PCM16。支持倒排、行填充、重复帧、分数帧率、不同起点与轨道长度。扩展 PCM 只接受未指定或标准单声道中央、双声道左右布局；掩码位数错误和不支持的布局分别报错。不支持压缩视频和多段 AVIX。按 `movi` 的实际块边界[重建索引](../src/media/avi/index.cpp)，不信任 idx1 偏移；每轨最多 524,288 项，不把所有像素和 PCM 读入内存。
- [media-sndfile](../include/cgpui/media/sndfile.hpp) 只解码可定位的本地单段音频。接收普通文件描述符，不跟随末端符号链接；最多 8 GiB、7 天、1–2 声道、8–192 kHz。浮点音频显式限幅再转 PCM16。独立示例将 `.avi`（不区分大小写）交给 AVI，其余文件交给 libsndfile；Studio 只链接 AVI 和音频输出。已比较 WAV、FLAC 的完整 PCM、非整帧定位及尾端，不声称支持所有系统编解码器。
- [media-pulse](../include/cgpui/media/pulse.hpp) 在会话工作线程驱动非阻塞主循环，禁用自动启动服务。保留原 PCM 直到服务端读游标越过；变速按新采样率重建流，改增益时重新提交尚未消费部分。请求 25 ms 服务端缓冲，不代表总延迟。正在播放且有积压时连续 3 秒无进展报设备不可用；暂停不按此超时。短暂有进展的慢速输出不等于完全断线。

### Motion JPEG AVI

Linux 和 macOS 的独立播放器与 Studio 用 [`open_avi_mjpeg`](../include/cgpui/media/mjpeg.hpp) 打开可信本地 AVI。应用显式依赖 `cgpui.media-mjpeg`，复用渲染器现有的 [JPEG 解码器](../src/renderer/image_decode_stb.cpp)，不再嵌入一份 stb。只需 DIB 时仍用 `cgpui.media-avi` 的 `open_avi`，不链接渲染器；Windows 示例仍走 MF，不自动切换解码器。

- 限单段 AVI 1.0、单路 `MJPG`、正高度、24 位、`##dc` 块，音频与 DIB 路径相同。每个非空块最多 16 MiB，包含一张自带量化表和 Huffman 表的 8 位基线 JPEG，单扫描、1 或 3 分量，图像尺寸须与 AVI 一致。暂不支持省表、渐进、多场拼接、重启标记或其他视频编码。不是通用 JPEG 校验器。
- 索引保存经 RIFF 边界验证的块头偏移和长度，仍为每帧 8 B。零长度块沿用上一张图，首帧不能为空。按需读取，不根据 `biSizeImage` 分配。解码前后检查取消；不能中断正在进行的单张图片解码。包结构或尺寸错误时 `next()` 报错，不推进轨道，可定位到其他帧。
- 仅有起止标记不够：静态图片解码器可能把缺失的尾部数据补零。[扫描检查](../src/media/mjpeg/jpeg_scan.cpp)按采样因子逐块核对 Huffman 码长、系数游程、`FF 00` 转义和末尾补位，每个 MCU 行检查取消。提前结束、额外整字节和非法游程均拒绝，不为校验分配第二张图片。这会增加 CPU 工作量，尚未测量长播开销。
- 以下测试只使用本地文件，不打开窗口或音频设备。[无声视频会话](../tests/media_mjpeg/mjpeg_session_test.cpp)通过实际工作线程检查连续定位、失败重开、播放到结尾和关闭释放。不设置 `CGPUI_MJPEG_FIXTURE` 时，6 秒样本测试明确跳过；[Linux 离线检查](../scripts/ci/media_offline.py)会生成新样本，要求四个测试各有一条成功记录。

```sh
python3 -B scripts/dev/media_fixture.py --mjpeg --output mjpeg-fixture
export CGPUI_MJPEG_FIXTURE="$PWD/mjpeg-fixture"
bash scripts/dev/test.sh --profile release -p tests/media_mjpeg
# 需要 Linux 图形会话和可用的音频输出：
mcpp run --release -p examples/media lab_media -- "$CGPUI_MJPEG_FIXTURE/sync-mjpeg.avi" examples/media/sync.srt
```

[`sync-mjpeg.avi`](../scripts/dev/media_tools/mjpeg.py) 为 6 秒、128 × 80、25 fps 的 4:2:0 图像和 48 kHz 双声道 PCM16，音频与原样本相同。顶部琥珀色块逐秒前进，中部八格按低位在左标出帧号，右侧闪块每秒点亮一帧。[解码测试](../tests/media_mjpeg/mjpeg_sync_test.cpp)按 PTS 检查 150 帧和 288,000 个采样帧，再执行 100 次非整帧定位，检查图像剩余时长和音频取整。另测 [4:4:4 与重复帧](../tests/media_mjpeg/mjpeg_test.cpp)、[错误及限制](../tests/media_mjpeg/jpeg_packets_test.cpp)。解码通过不能证明实际扬声器与屏幕同步。

**Linux 带声验证**需明确允许打开实际默认端点。沿用上方 `CGPUI_MJPEG_FIXTURE`，以下命令仅对单个进程授权并固定零增益，不更改系统音量：

```sh
CGPUI_MEDIA_FIXTURE= CGPUI_TEST_AUDIO=1 bash scripts/dev/test.sh --profile release -p tests/media_player pulse_session
CGPUI_TEST_AUDIO=1 CGPUI_RENDERER=vulkan CGPUI_LINUX_BACKEND=x11 \
  mcpp run --release -p tests/media_player lab_media_probe -- vulkan --mjpeg
# 在 Wayland 会话另跑一次，将 x11 改为 wayland。
```

- 两个入口都要求[样本特征](../tests/media_mjpeg/sync_picture.hpp)一致（1,214,058 B、`vidsMJPG`、压缩格式、首个 `00dc` 及 JPEG 起点），不拿改名的 DIB 作压缩视频。生成文件 SHA-256 为 `8eb99c3a5a98180ed47b7a6d15b504a8b9ee8ea84d462d8a894af92a25209553`。
- [无窗会话](../tests/media_player/pulse_session_test.cpp)检查实际暂停、恢复、100 次逐次确认的定位和顺播。要求 `media.pulse mjpeg` 与 `file=sync-mjpeg.avi` 两行，核对采样总量、图像计数、欠载、丢帧与时钟偏差。若同时设置了普通样本目录，还会先跑 WAV、可选 FLAC 和 DIB；跳过不算通过。
- [窗口探针](../tests/media_player/native.cpp)需同时有第 0 和 25 帧 `mjpeg_readback=ok`、一个解码器、两次输出打开和 `decoder=AVI/MJPG` 的成功记录。每帧核对 13 处色块，颜色传递曲线在同帧内必须一致。操作为程序注入，读回不是面板出光；[合成测试](../tests/media_player/mjpeg_probe_test.cpp)只检查判据，不能代签上述两项。

### 重新打开输出

`MediaSession::reopen_output()` 用当前工厂重开输出，不改变系统设置。初始工厂使用默认路由，显式选择后重试同一 ID。播放或暂停中按 **O** 保留播放意图、文件、字幕、倍率、音量和静音。旧设备先释放；保留原解码器，在最近发布的位置重新定位并预缓冲。代际增加、源 ID 不变，拒绝旧代际的按钮和迟到结果。打开成功并非同步保证。设备丢失时停止自动播放，显示 **Retry**；空格、O、点击或无障碍操作重试，成功后仍暂停。解码或定位失败不显示音频重试。

[输出测试](../tests/media_player/output_reopen_test.cpp)在 Windows MF/XAudio2、Arch WSL2 AVI/PulseAudio 默认输出上均以零增益边播放边重开、暂停再重开，验证一个解码器、三次输出打开、末帧 5.96 s 和消费总量。第 343 轮重开的播放/暂停位置分别为 250,000 / 520,000 和 259,895 / 519,790 µs。另有[断线测试](../tests/media_player/pulse_offline_test.cpp)仅让当前进程两次连接不可用地址，恢复原设置后重开默认输出，暂停提交 9,600 帧、消费 0。不是实物热拔。

### 指定音频输出

`mcpp run --release -p examples/media lab_media -- --outputs sync-fixture/sync.avi examples/media/sync.srt`

`--outputs` 在识别到音轨后用独立线程订阅设备变化并获取列表。普通窗口按 **D**、点击底栏或调用 **Next audio output** 无障碍动作，依次选择各端点，最后回到 **System default**。底栏显示请求的目标，打开情况看右上状态。默认启动、Studio 和可复用控件本身不枚举。无声视频和全屏时不显示切换栏。带此参数的首帧冒烟还要求有声文件拿到非空列表。

- [Windows](../include/cgpui/media/xaudio.hpp)：`xaudio_devices()` 只列活动渲染端点；`open_xaudio_device` 校验 UTF-8、实际 ID、状态和方向，使用指定的 mastering voice，不接受别名或默认回退。默认工厂仍由系统路由。
- [Linux](../include/cgpui/media/pulse.hpp)：枚举和具名打开额外依赖 [media-pulse-devices](../packages/media-pulse-devices/mcpp.toml)。`pulse_devices()` 使用当前服务的 sink 名称，`open_pulse_device` 禁止移动并核对服务返回名称；重置、变速和增益重建仍使用同一目标。
- [macOS](../src/media/coreaudio/selection.cpp)：`coreaudio_devices()` 列出活动且有输出声道的端点。按 UID 打开时核对实际 UID，不用名称或列表序号兜底。默认设备改变不迁移已打开的 AUHAL；使用默认工厂时按 O 重新解析。
- ID 仅在同一后端与设备环境中有意义，不按列表顺序或显示名持久化。上限 256 项、ID 1,024 字节；显式空 ID 不代表默认设备。宿主用 `session.select_output([id](Format f) { return open_pulse_device(f, id); })` 替换工厂；返回真表示已接收，之后的重试和新源沿用它。要回默认，显式调用 `session.select_output(open_pulse)`。工厂与请求一起捕获，过期结果不覆盖新代际。见[并发切换](../tests/media/session_select_output_test.cpp)与[控件测试](../tests/media_player/output_picker_test.cpp)。

第 366 / 377 轮 Windows XAudio2、Arch WSL2 PulseAudio 各枚举到 **1** 个输出。[具名端点测试](../tests/media_player/output_device_test.cpp)拒绝无效和不存在的 ID，复位、1.25 倍速后消费全部 9,600 个零采样帧。[会话实测](../tests/media_player/output_reopen_test.cpp)从默认播放切到指定 ID、暂停后切回默认，再续播到 5.96 s 的末帧；两端均只开一次解码器、三次音频输出。这不是两台实体设备间切换。

### 设备变化通知

选中的设备消失时，[选择栏](../examples/media/output_picker.cpp)显示 **Missing**，不按旧下标或同名设备替换。按 **D** 才改回系统默认；按 **O** 仍然重试原 ID。原 ID 回来可更新名称，但不会自动重开或续播。列表为空显示 **No audio outputs**；订阅、连接或枚举出错显示 **List unavailable**，每 2 秒重试发现服务，不代替播放重试。默认路由仍由操作系统决定。

- [MMDevice](../src/media/xaudio/watch.cpp) 和 [PulseAudio](../src/media/pulse/pulse_watch.cpp) 分别通过 `watch_xaudio_devices()`、`watch_pulse_devices()` 建立订阅。先订阅再枚举，避免漏掉第一次枚举期间的变化。创建、等待、销毁由同一工作线程负责。`OutputWatch::wait(0ms…60s, stop)` 返回真表示快照可能失效，假表示超时；可跨线程请求停止。通知可以合并，不是设备增删的逐条日志。
- [Core Audio](../src/media/coreaudio_devices/watch.mm) 的 `watch_coreaudio_devices()` 订阅系统硬件列表和默认输出改变，不单独监听重命名。通知只使快照失效，不改选、不启动播放。
- [列表刷新](../examples/media/output_monitor.cpp)只保留一份待处理快照，使用[窗口绑定的单次 I/O 回调](runtime-lifecycle.md#async-resource-retirement)。正常超时不轮询枚举，不改变会话代际。暂停时没有播放器计时器也可刷新；重复通知且列表未变不重画。[TestApp 回归](../tests/media_player/output_refresh_test.cpp)验证同名异 ID、重排、更名、丢失和恢复、断服重订阅及带未派发通知关闭。
- 第 393 / 394 轮 WSLg 和 Windows 各在实际服务完成四轮注册、超时、跨线程打断及注销，[探针](../tests/media_player/output_watch_test.cpp)均未遇到真实插拔。第 394 / 395 轮 Win32 DX12、Vulkan，WSLg X11、Wayland 软件 Vulkan 均通过 `--outputs` 的 WAV 和 AVI + SRT 暂停首帧检查。不是物理设备热拔验收。

### Linux 离线与虚拟输出回归

```bash
# 需要 libsndfile 和 PulseAudio 的开发头、pkg-config、flac
python3 -B scripts/ci/media_offline.py --profile release
# 另需 pulseaudio、pactl；不依赖用户的音频服务或图形会话
python3 -B scripts/ci/media_routing.py --profile release
```

[离线检查](../scripts/ci/media_offline.py)创建新样本，清除继承的真实音频开关，要求 AVI、WAV、FLAC 解码与输出拒绝的实际日志，不接受跳过。授权字幕探针时缺少样本目录会退出 2，不回退到合成静帧。

[独立服务](../scripts/ci/media_private_pulse.py)不加载系统启动脚本，仅在临时目录开 Unix socket；用该 socket 上的 `pactl` 建立两个 null sink。不改动用户音频服务的默认设备和配置。[探针](../tests/media_player/virtual_route.cpp)以零增益静音播放，先 A 再 B；[驱动](../scripts/ci/media_routing.py)通过服务端流的 sink ID 核对唯一去向，仅卸载刚创建的 B 模块。播放中应自行报告失效；完全暂停时不轮询，下次播放请求应报告失效且位置不变。重试 B 必须失败，再选 A 必须同源暂停，主动续播后再查服务端并确认关闭不留流。

第 375 轮及第 377 轮连续五次通过播放中移除，第 381 轮分别通过播放中和暂停中移除。这里只验证**虚拟设备移除**。两条命令已接入 Linux CI，默认 `dev-lines`；本地验证使用 Release，未运行托管 CI。

同一条路由命令还会启动两套独立的临时服务。第 392、394 轮在 Arch WSL2 各流程累计通过四次：

1. [通知探针](../tests/media_player/virtual_watch.cpp)在第一次等待前卸载 B，接着只靠通知发现同名不同描述的 B，再停服务并检查后续等待仍报不可用。全程不打开播放流。
2. [播放器联合探针](../tests/media_player/virtual_picker.cpp)使用实际 AVI、PulseAudio 和 TestApp 窗口。按 D 选 B，暂停时移除；不手动绘制或推进计时器，检查无障碍值更新。重试 B 失败后即使同 ID 回来，[驱动](../scripts/ci/media_watch.py)仍要求服务端没有流；只有显式按 O 后才可恢复，唯一流必须在 B，保持同源、静音、暂停、零消费。关闭后不留流。输入与窗口是测试替身，服务与路由检查是真实的。

## 接入边界

以下名称指 mcpp 工作区源码包，不表示相应头库已作为可选 SDK 发布。

- `cgpui.media` 不链接平台或渲染库。[Waveform](../include/cgpui/media/waveform.hpp) 按预期采样帧总数和显示列数增量计算每通道 PCM16 极值，最多双声道、65,536 列。支持任意整帧分块，不存原始音频。不处理时轴空洞；宿主须先明确缺口策略。
- [MediaSession](../include/cgpui/media/session.hpp) 使用注入的解码和输出工厂。UI 线程发命令、读不可变视频帧和一致的播放快照；工作线程负责打开、解码、定位、增益和输出资源的销毁。关闭立即清空可见状态，析构等待线程退出。打开或定位递增代际并请求停止，迟到帧不能覆盖新请求。打开、预缓冲期间的播放意图在启动设备前重新检查。错误单独报告，不伪装成结束。
- [Decoder](../include/cgpui/media/decoder.hpp) 逐个返回 PCM16 音频块、RGBA8 视频帧或 End，时间为微秒。音轨先结束时用 `audio_finished()` 指示不再有音频，避免在寻找下一包 PCM 时读尽并丢弃后续视频。音轨仍活跃时以设备已消费采样帧为主钟，设备停顿不靠墙钟抢跑；无音轨或音轨耗尽后改用单调时钟。
- `cgpui.media-xaudio` 的 [open_xaudio](../include/cgpui/media/xaudio.hpp) 在 Windows 默认端点创建输出。停止保留队列，定位通过销毁旧语音再重建来清空；异步回调只更新原子标志，PCM 释放、分配和提交由工作线程执行。设备异常返回错误，尚不自动迁移到新端点。
- `cgpui.media-player` 的 [Player](../include/cgpui/media/player.hpp) 需要独占非零图像 ID，并且宿主会话应比控件活得久。视频等比绘制，暂停重复绘制不上传；更换图像或明确调用 `request_upload()` 后重新上传。提供按钮和滑块语义。示例只在准备、播放或未完成状态切换时定时刷新，静止暂停时取消定时器。
- Windows 桌面另选 `cgpui.media-win32`。[open_mf](../include/cgpui/media/mf.hpp) 以本地字节流打开可信普通文件，不接受网络 URL。必须在能初始化 COM MTA 的同一工作线程创建、使用和销毁。Media Foundation 选首个音频和视频流，输出 PCM16 交错采样与顶行优先的不透明 RGBA8。只保留本次样本，不使用硬解作为验收条件。
- 仅支持已知时长、单或双声道 8–192 kHz。PCM 块最多 1 MiB，图像单边 ≤8192、≤16 Mi 像素。换格式、过大、无法解码与取消均返回显式错误。原生 ReadSample、系统打开和定位可能阻塞，停止请求在调用边界检查，不保证硬实时中断。可用格式受操作系统组件影响，尚未验证压缩媒体。
- [Windows 测试](../tests/media/mf_test.cpp)在工作线程解码到双流结束、跳到 3 秒再读到尾、回到 0 重读，并验证取消和越界。没有设置 `CGPUI_MEDIA_FIXTURE` 时不跑真实样本，非 Windows 也不跑此后端。Linux 可执行 `bash scripts/dev/test.sh -p tests/media waveform` 验证中立波形算法。

### 重新授权后从保存位置打开

[`MediaSession::open_at(file, target)`](../src/media/session_open.cpp) 是一次新的打开请求，不是给旧解码器续权。它适用于宿主已从可信来源重新取得访问许可、确认仍是同一个对象和版本，并希望直接从保存的位置预缓冲的情况。若对象、长度或强 ETag 改变，不沿用此前的位置。

1. 保存已发布的 `position`；撤销旧授权并关闭会话，或在已挂起、输出已释放时换源。撤销本身不能停止已经交付给设备的样本。
2. 让解码工厂对新的本地别名只返回刚批准的授权。别名不是凭证，不将用户输入当作网络地址，也不能借重新打开绕过旧授权的撤销。若工厂按值捕获了旧授权，应创建使用新授权的会话；不要在工作线程读取时原地修改授权。
3. 调用 `session.open_at(approved_alias, saved_position)`。空路径或负偏移返回 `false`，不会替换当前请求。返回 `true` 只代表已接收，需继续查看 `status()`。格式未知时不发布目标位置；工作线程核对时长，越界报 `Error::seek`。非零位置须先定位才申请输出，不会先从零预缓冲；目标为零时允许直接打开不能定位的解码器。
4. 新请求生成新的 `source`，由宿主按新源重新绑定字幕。成功后默认暂停，由用户决定是否播放；等于总时长时到达结尾。输出丢失时，已确认的目标可用于[重开输出](#重新打开输出)，但权限或定位失败不能用端点重试代替。单纯[挂起和恢复](#显式挂起和恢复)不换源。

离线验证使用 [`tests/media session_open_at`](../tests/media/session_open_at_test.cpp) 和 [`tests/media_range range_session`](../tests/media_range/range_session_test.cpp)。前者检查设备进度、静音、阻塞中挂起、换源、定位拒绝和输出重试；后者对照先打开再定位与直接打开 6 秒位置时的读取窗口，验证旧令牌失效，新授权重读头部与目标窗口。使用内存回调和假输出，不代替用户授权或真实设备恢复。

同一路径可能已指向另一份媒体。工作线程不会为定位、重开端点或恢复已接受的源而再次按路径打开。如果这些命令与解码器退出[发生竞争](../tests/media/session_source_test.cpp)，新命令找不到原解码器时会报告 `Error::unavailable`，不标为设备失效。宿主须重新核对来源，显式调用 `open` 或 `open_at`，以新源标识重新绑定字幕等内容。

### 显式挂起和恢复

独立播放器用 **B** 挂起，再按一次恢复。只有无修饰键、非重复按下且没有指针捕获时才生效。普通暂停会保留设备和缓冲；最小化仍沿用原策略，不会自动挂起。Studio 暂时隐藏面板仍使用暂停。应用可以在自己的生命周期回调中显式调用 [MediaSession](../include/cgpui/media/session.hpp) 的 `suspend()` / `resume()`，并在接受请求后通知视图更新。

- [挂起](../src/media/session_suspend.cpp)在打开、缓冲、播放或暂停时接受一次，递增代际，撤下已发布画面，请求取消正在执行的读取。返回 `true` 代表已受理。原生调用可能仍在返回途中，先观察 `Phase::suspending`，到 `Phase::suspended` 才表示工作线程已释放音频输出、清空待播队列并停止轮询。外部持有的快照不会被强制销毁，已打开的解码器及其内部缓存可继续驻留。
- 位置使用最近发布值，不把后台时间计入进度。挂起期间保留来源、字幕和播放意图；可预设音量、静音和倍率，不接受播放、暂停、定位或更换输出。换源和关闭会覆盖挂起。播放结束或出错后不自动恢复。
- 恢复可在挂起尚未完成时请求。已发布格式的来源复用原解码器，先定位，成功后才重新获取所选输出并缓冲；原先暂停的不会自动播放。若分段读取授权已撤销，定位返回 `Error::cancelled`，即使所选设备也已离线，仍不会申请设备或显示音频重试。旧端点失效后若定位被解码器拒绝，同样不再沿用输出丢失标志。
- 尚未发布格式时，恢复从打开工厂开始，宿主必须重新核对授权和版本。即使首次输出仍在返回途中、工作线程未见中间的挂起状态，也不把这次恢复变成对未接收解码器的 `seek(0)`。指定端点不可用则报告输出丢失，不改用其他设备；[显式重试](#重新打开输出)以暂停状态恢复。

离线回归分别运行 `tests/media session_suspend`、`tests/media_range range_session` 和 `tests/media_player scene_suspend`（用 `scripts/dev/test.ps1 -p` 或 `bash scripts/dev/test.sh -p`）。[会话测试](../tests/media/session_suspend_test.cpp)使用可控时钟和输出工厂；[分段读取](../tests/media_range/range_session_test.cpp)阻塞 6 秒位置的请求，取消后故意迟交，再测重新读取与撤销；[播放器测试](../tests/media_player/scene_suspend_test.cpp)用 TestApp 检查按键、语义、画面重传和刷新。三者不验证系统休眠、音频设备、物理按键或真实断网恢复。

得到真实音频测试授权后，在 Windows、Linux 或 macOS 设置 `CGPUI_MEDIA_FIXTURE` 与 `CGPUI_TEST_AUDIO=1`，运行 `-p tests/media_player output_suspend`。[静音端点探针](../tests/media_player/output_suspend_test.cpp)分别在暂停的 1.234 秒处和播放中挂起 150 ms，先确认输出已析构、旧帧释放、时间不变，再要求恢复取得新帧、设备进度和原播放意图。必须看到 `media.suspend` 的单解码器、3 次输出打开及 3 次释放；没有授权时的 SKIP 不是通过。此项不使系统进入睡眠，不验证物理热拔或扬声器时延。

## 时间线与资源边界

系统 WAV 读取给出完整 288,000 个双声道采样帧；AVI 视频为 150 帧，时间戳间隔 40 ms，按显示坐标检查像素、朝向和进度。**本机 Windows 的 AVI 读取在文件起点少给了 96 个 PCM 帧（2 ms）**，首块 PTS 为 2 ms，实际返回 287,904 帧。改变流头的等价时间基或交错顺序未消除它。测试只允许从零开始时无缺失或这一已知缺口，并按原 PTS 检查每个剩余样本；不平移波形、不声称无损。

直接跳转也出现过相同缺口。[定位实现](../src/media/win32/mf_read.cpp)改成最多提前 40 ms 解码，再按时间和通道完整帧裁剪。跳到 3 秒现在精确返回后半段的 144,000 帧，零点没有更早数据可预取。抽查直接 PE 导入时，播放器、窗口探针和使用 MF 的测试程序需要 mfplat.dll 和 mfreadwrite.dll；波形、会话、控件的中立测试、空窗、普通工作台、PDF 和地图都不直接导入 MF。XAudio2 由 SDK 运行时加载，在开关测试中另验。

播放会话按绝对时间戳折算 PCM 采样帧，起点 2 ms 空洞以 96 帧显式静音补齐，并计入 `silence_frames`，不假装恢复了原声。超过 2 秒的空洞报错，重叠部分裁剪计数。波形随解码填入 256 个混合峰值列，未读区不代表已解码静音。

- 输出最多 8 个槽，单次最多 40 ms，约 200 ms 预缓冲。暂停预览遇到音频先行时，除当前块外最多再暂存 32 包且合计 ≤1 MiB。
- 待显示视频最多 6 帧且合计 ≤64 MiB，按向量容量计算。队列满时优先停止拉取，必须继续寻找音频时可能舍弃超额帧。当前帧、外部快照、绘制副本、设备和系统解码缓冲不计入这个队列上限。
- `played` / `submitted` 在定位后重新计数，掉帧、客户端队列欠载 `underruns`、补静音等为当前媒体累计值。`output_starvations` 单列后端报告欠载且仍有未写 PCM 的通知次数，每次定位或重开归零；未提供的后端为空，不是零次。PulseAudio 测试故意停泵 200 ms，客户端队列仍非空且收到一次通知。应用帧 PTS 与音频消费时钟的差值不包含显示器扫描和声学输出延迟。
- [轨道边界](../tests/media/session_tail_test.cpp)：视频先结束时不把残帧留到音轨末尾，顺播、重开输出和直接定位结果一致；视频覆盖总时长则保留最后一帧。已知视频起点晚于零时，交互模式仍从零暂停；只有 `CGPUI_EXIT_AFTER_FIRST_FRAME` 探针主动定位到 `Format::video_start`，仍要求真正上传首帧。

### 按变化刷新

[独立播放器和 Studio 共用的刷新计时器](../src/media/player/refresh.cpp)在布局后调用 `Player::update_refresh(cx)`，隐藏前调用 `cancel_refresh(cx)`。每次到点先在会话锁内[比较可见状态](../src/media/presentation.cpp)，不复制波形，不在锁内请求重画。新画面、错误和控制回执立即触发下次重画，仅进度变化时合并不足 50 ms 的媒体时间；字幕开启时不合并进度。未变化只重新设单次计时器，暂停且控制已确认后停止。自管计时器的宿主可使用 `Playback::needs_poll()`；音量和静音是请求值，`gain_pending` 清除前不能假定设备已接受。见[暂停后阻塞增益测试](../tests/media_player/paused_gain_test.cpp)。

第 340、344 轮 Arch WSL2，私有 Xvfb、llvmpipe、PulseAudio，固定[播放、暂停、定位、重传、重开和关闭流程](../tests/media_player/native.cpp)各三次，观察到的窗口帧数从 **132 / 132 / 132** 到 **64 / 64 / 64**，视频上传从 50 / 49 / 49 到 51 / 51 / 51；均无队列欠载和掉帧。Win32 Intel DX12 / Vulkan 第 341、345 轮各一次，窗口帧数从 80 / 70 到 51 / 53，上传分别保持 40 / 42，最小化、恢复及关闭通过。这是减少无变化重画的对照，不是每帧耗时、GPU 上传量或实际声画延迟减半。采样帧集合改变，不拿窗口 P95 代替无窗连续时钟观测。

`play_pending` 同样等到工作线程回执才清除。例如设备的 Start 阻塞期间撤回播放，UI 即使仍显示暂停也会继续检查错误，不因未变化而重复绘制。纯音频播放默认每 50 ms 检查一次，开启字幕即换成 16 ms 的单次计时器，关闭后恢复；[短字幕测试](../tests/media_player/audio_caption_poll_test.cpp)覆盖 60–82 ms 片段的出现和清除，不保证低刷新率下任意短字幕都可见。

## 倍速、字幕和全屏

- [会话](../include/cgpui/media/session.hpp)接受 0.5–2 的有限倍率，`set_rate` 返回请求是否改变，不是设备回执。`Playback::rate` 是请求值，暂停中也要刷新到 `rate_pending` 清除或失败；已结束或关闭时保存偏好供重播或下次打开。[设备](../include/cgpui/media/output.hpp)默认只接受 1×，不显示可用的变速操作。XAudio2 通过 `SetFrequencyRatio` **变速并变调**，不做保调伸缩。控件轮换 0.5、0.75、1、1.25、1.5、2×；程序设置的其他倍率按两位小数显示。
- [时钟](../src/media/stream_clock.cpp)始终用已消费源采样帧除以源采样率，不乘第二次倍率。无音轨或音轨耗尽才按单调时间推进，并保留不足一微秒的余量。定位重建语音后重新应用倍率。过时的倍速拒绝不终止新请求；真正的设备故障仍报错。见[时序回归](../tests/media/session_rate_pending_test.cpp)。
- [SRT](../include/cgpui/media/subtitles.hpp) 提供 `Subtitles::parse_srt` 与 `at(position)`。输入不超过 1 MiB、10,000 条；可有文件头 BOM，使用 LF 或 CRLF，编号从 1 连续递增，无前导零。时间行格式为 `00:00:00,000 --> 00:00:01,000`，小时 00–99，区间非空、按时间排序且不重叠。每条 1–2 行，每行至多 512 字节，条间一个空行。仅显示纯文本，不解释标签或实体。拒绝无效 UTF-8、控制字符、空行正文和超限输入。解析持有内容，查询按左闭右开区间二分，返回借用的字符串视图。
- 在 `session.open(...)` 后给 `player.set_subtitles(...)` 传入共享的只读轨道或用空指针清除。拖动预览不提前切换字幕；定位保留轨道，重新打开同一路径也会解绑。按已显示的播放时间投影，不在缓冲、失败或结束状态保留文字。长行按字素缩略，语义节点保留全文。[控件](../src/media/player/captions.cpp)不读文件，[独立示例](../examples/media/subtitle_file.cpp)才加载显式给定的本地文件。
- `Player::set_immersive` 只管理视频区域和控件叠层，不操作宿主窗口。[示例](../examples/media/fullscreen.cpp)延迟发出原生请求，以生命周期确认切换。关闭按钮和窗口管理器行为由平台决定。音频文件没有视频，保留波形及控制条。Studio 只转发变速，仍在输出端强制静音；不在停靠面板内抢占宿主全屏。

### 2026-12-22 回归

第 292 轮 Windows Release，使用[独立端点测试](../tests/media_player/output_rate_test.cpp)和原始 6 秒 AVI。音量设为零且静音；每段先预热至少 150 ms，再从设备消费增量和实际墙钟求比值，表中的 P95 是应用采样时钟与当前图像 PTS 绝对差。不是声学或面板时延。

| 操作 | 请求倍率 | 实测倍率 | 测量区间 ms | P95 ms |
|---|---:|---:|---:|---:|
| 开始播放 | 1 | 1.014 | 808.6 | 30.00 |
| 播放中减速 | 0.5 | 0.503 | 825.2 | 35.02 |
| 暂停再恢复 | 0.5 | 0.499 | 811.8 | 35.02 |
| 播放中加速 | 2 | 1.992 | 823.4 | 35.02 |
| 跳到 2 秒后继续 | 2 | 1.996 | 811.8 | 20.02 |

五段统计内掉帧、欠载均为零；最后一次定位后消费 192,000 帧，末图 PTS 为 5.96 秒。另跑 100 次逐次等待的 seek 和 100 次独立开关，后者空闲 3 秒后为 258 个句柄、私有提交 4,407,296 B。这一轮没有复现旧高点，不证明无泄漏。第 293 轮 DX12 / Vulkan 原生最小化分别持续 258 / 260 ms，期间设备继续消费，恢复后有新图像。

[字幕探针](../tests/media_player/native_captions.cpp)在 0、1、2、3 秒及开关字幕、变速时检查七次窗口读回；再进入全屏读回双行字幕，恢复后复核窗口和媒体代际。第 298 轮四项均通过。每项共上传 4 次视频帧，全屏往返不增加上传。检查的是每行区域亮点、语义字符串和布局，不等于逐字字形对照。

| 后端 | 来源 | 帧缓冲：窗口 → 全屏 → 恢复 |
|---|---|---|
| Win32 Intel DX12、Vulkan，150% | MF AVI + XAudio2 暂停静音 | 1350×990 → 2560×1600 → 1350×990 |
| WSLg X11、Wayland，100% | llvmpipe Vulkan，合成静帧，无音频 | 900×660 → 2560×1600 → 900×660 |

Win32 另核对 HWND、显示器边界和窗口样式。Wayland 第 291 轮卡在进入，第 294 轮卡在恢复，修复见[已确认配置后的重绘](frame-readiness.md#wayland-configure-and-idle-views)。所有按键均为程序注入。这不是 Linux 原生解码播放，也不覆盖独立 Linux 桌面、macOS、异 DPI 双屏、拔屏或物理输入。

### 可选解析器的链接成本

第 297 轮 [B4](../scripts/ci/size_tools/studio_maps.py) 复核 Windows Release 11 个程序重链接、map 哈希和直接导入。相对第 274 轮仅播放器 2,017,792 B（+31,232 B）、Studio 3,100,672 B（+7,680 B）变化，直接导入全部不变。SRT 解析与查询拆为两个对象，仅 `lab_media` 保留解析器；其他十项若出现解析对象或入口，检查失败。这是功能增长，不是等功能瘦身或安装包大小。记录位于 `build/devtools/r5/r2-studio-linked-297.json` 和 `r2-pe-maps-297/`。

第 319、347 轮同口径再核对 11 份 PE 和 map。加入手动重开、轨道边界和刷新策略后，第 347 轮相对 297 仅播放器 **2,020,352 B（+2,560）**、Studio **3,103,744 B（+3,072）** 变化，直接导入不变。两者均未链接 Linux 适配器。Linux 侧按[各自的对象清单](../scripts/ci/size_tools/svg_elf_graph.py)验归属；动态加载的库不在直接依赖表里，不说明部署时不需要这些库。

### 设备选择的链接成本

第 388 轮：Windows x64 Release 的 11 个程序均完成 PE 校验和 map 重链，较第 370 轮直接导入不变，播放器 2,076,672 B（+34,816），Studio 3,106,816 B（+1,536）。Arch WSL2 Release 同验 11 个 ELF 的对象、符号和动态依赖，较第 376 轮播放器 10,299,336 B（+42,592），Studio 11,883,920 B（+5,416）。两端只有播放器保留设备监听入口、监听器和选择栏；[ELF 检查](../scripts/ci/size_tools/svg_elf_graph.py)要求可选包恰好提供枚举和订阅两个对象。体积变化含公共 I/O 记录回收，不是监听器独占大小。证据：`build/devtools/r5/r2-studio-linked-388.json` 和 `c8-linux-elf-388.log`。

- Windows 第 370 轮比 347，独立播放器 2,041,856 B（+21,504），Studio 3,105,280 B（+1,536），其余九项不变。11 个 PE 重链验证与 map 哈希一致，直接导入均未变。[守卫](../scripts/ci/size_tools/studio_maps.py)拒绝独立播放器以外保留枚举、具名打开和选择控件入口。包含会话及刷新改动，不能将差额都归给控件。
- Arch WSL2 默认 Release 第 371 轮，Studio 没调用枚举仍保留 `pulse_devices()`。第 376 轮拆包后，单独播放器 10,256,696 → 10,256,744 B，Studio 11,887,312 → 11,878,504 B（−8,808），Studio 探针 11,944,496 → 11,939,784 B（−4,712）。核对[对象归属](../scripts/ci/size_tools/svg_elf_graph.py)、`nm -C` 和 `readelf -d`：仅独立播放器保留枚举、具名打开、选择控件和枚举符号字符串。三个 ELF 均无 libpulse / libsndfile 直连依赖；不是安装包或段回收预设的数字。

### Linux 播放记录

2026-12-22，Arch WSL2、GCC 16.2.1 Release、WSLg PulseAudio RDPSink，固定静音。[第 343 轮](../tests/media_player/pulse_session_test.cpp)顺播六秒 WAV / FLAC / AVI，墙钟分别 6,002 / 6,012 / 5,996 ms，各提交并消费 288,000 采样帧，未补静音或裁剪。AVI 100 次逐次确认定位共 416 ms，随后从零播完，核对 150 个不同时间码；290 次进度变化的应用时钟与帧 PTS 绝对差 P95 为 34,895 µs。峰值 6 个音频槽和 1,382,400 B 待播视频。三组客户端和输出端计数均为零；第 339 轮 FLAC 曾收到一次输出端欠载通知，当时客户端未空。未测扬声器发声时间。

WSLg X11 / Wayland，llvmpipe 软件 Vulkan。第 348 / 349 轮分别通过 AVI + PulseAudio 暂停字幕、全屏往返及 Studio 隐藏恢复。**独立播放器在 WSLg 桌面的带声顺播仍不稳定**：第 328 轮 X11 曾通过，随后 Wayland 在 30 秒截止时只消费 63,500 帧；第 346、348 轮出现输出失败。第 330 轮单用 `pacat` 向同一默认端点投递六秒全零 PCM，五次各约 6.02 秒；第 334 轮不启动 CGPUI，改为与 Vulkan SDK 的 `vkcube` 同跑，在 Wayland 和 XCB 均超过 12 秒。说明超时并非 CGPUI 独有，不能据此判定根因或跳过真实桌面回归。Xvfb 通过只覆盖私有显示环境。上述窗口输入均为程序注入。

第 373 轮私有 Xvfb + WSLg 默认音频通过带 `--outputs` 的普通 / 延迟首帧 AVI + 字幕、三次顺播探针和 Studio。反向对照，第 379 轮同一版程序在 WSLg 桌面保留图形路径，改为独立 PulseAudio null sink，X11 和 Wayland 各两次过顺播、暂停、定位、重开和关闭。第 380 轮换回 WSLg 默认端点，X11 在消费 63,020 帧后失败，Wayland 在首帧准备阶段失败。隔离一侧后可通过，不等于知道是哪一侧导致停顿。记录见 `c8-window-private-路径-序号-379.log` 和 `c8-native-路径-380.log`。

## 播放测试

以下命令假设已生成样本并设置 `CGPUI_MEDIA_FIXTURE`，在独立 PowerShell 会话运行。真实端点测试固定静音，不修改系统音量。

```powershell
$env:CGPUI_TEST_AUDIO = "1"
$env:CGPUI_TEST_MEDIA_CYCLES = "1"
./scripts/dev/test.ps1 --profile release -p tests/media -p tests/media_player
$env:CGPUI_RENDERER = "dx12"
mcpp run --release -p tests/media_player lab_media_probe -- dx12
mcpp run --release -p tests/media_player lab_media_captions -- dx12 --fullscreen
$env:CGPUI_RENDERER = "vulkan"
mcpp run --release -p tests/media_player lab_media_probe -- vulkan
mcpp run --release -p tests/media_player lab_media_captions -- vulkan --fullscreen
```

Linux 可用 `CGPUI_LINUX_BACKEND=wayland CGPUI_RENDERER=vulkan mcpp run --release -p tests/media_player lab_media_captions -- vulkan --fullscreen`，或换成 `x11`。两端均可省去 `--fullscreen` 只测窗口模式。全屏探针要求窗口管理器接受请求且屏幕宽高均大于初始窗口。测试从源码树读取[固定字幕](../examples/media/sync.srt)。

开关测试默认进行完整会话。分组复查时单独运行以下命令，确保解码、输出、完整会话各在新进程中执行 100 次；分别保留每轮结束后的进程句柄、默认堆、私有提交、工作集等。仅输出组投递全零 PCM，解码组不打开音频设备。

```powershell
foreach ($mode in "decode", "decode-held", "output", "paused", "session") {
    $env:CGPUI_MEDIA_CYCLE_MODE = $mode
    ./scripts/dev/test.ps1 --profile release -p tests/media_player output_cycles
    if ($LASTEXITCODE) { throw "media.cycles failed: $mode" }
}
```

不设置开关时，设备测试显示 SKIP。中立测试使用可控输出时钟，覆盖迟到打开、定位取消、播放意图变化、短音轨、重叠和空洞、失效输出、进度预览及复用。Windows 真端点测试每次等定位后对应的时间码、像素、代际与暂停时钟均正确才继续；单独从零播至结束。窗口探针使用程序事件和局部读回，不是物理键鼠、扬声器或面板端到端测量。

### 本地记录 · 2026-12-21

- Windows 11，MSVC Release，真实 MF + XAudio2 默认端点，增益为零。[顺播和定位测试](../tests/media_player/output_session_test.cpp)先验证 WAV 进度、暂停与恢复，再对 AVI 完成 100 次往返定位，含非整帧目标。这轮 100 次共 1,553 ms（包括源语音重置、预缓冲和轮询，不是单次解码耗时）。从终点重播 6 秒共 150 帧、消费 288,000 个 PCM 帧，其中静音补齐 96 帧。325 个不重复进度样本的绝对时差 P95 为 30 ms，掉帧和欠载均为 0。待显示视频峰值 1,382,400 B，输出峰值 6 槽。25 fps 的帧间隔为 40 ms，此处比较的是当前播放位置和当前帧起始时刻。
- [窗口探针](../tests/media_player/native.cpp)跑在 Intel Graphics、150% 缩放，DX12 和 Vulkan 均验证前两段颜色与闪块、暂停后不重复上传、显式重传、原生最小化至少 250 ms、恢复后同一窗口显示新一帧，以及原生关闭请求。最小化期间直接取工作线程快照验证音频消费进度，恢复后还要求画面 PTS 和上传数增长。最初两个后端都在空尺寸 resize 失败；修正点在[共享运行时](frame-readiness.md)，没有放松渲染器的尺寸检查。
- [100 次独立开关](../tests/media_player/output_cycles_test.cpp)每次都创建会话，等输出消费且有视频帧时关闭，析构等待线程退出。记录进程而非系统设备内存。第 10–100 次每十次抽样，句柄均为 258；第 80、90、100 次私有提交分别为 8,179,712 / 30,597,120 / 32,563,200 B，末次空闲到 3 秒未回落。进程工作集峰值 49,401,856 B。**内存增长原因尚未定位**，这不是零泄漏结论；需以解码单独运行、仅输出和完整会话分组，对照堆分配与后端释放。

#### 开关分组复查

下表为分别启动的三个进程，100 次开关后自然空闲 3 秒时的快照。解码组每轮读取约 200 ms 的交错数据，输出组投递 200 ms 零采样，完整会话组等真实时钟和图像均有进展再关闭。三者的工作量相近但不完全相同，不能按相减得到某个组件的独占成本。

| 分组 | 进程句柄 | 默认堆已分配 B | 进程私有提交 B | 峰值工作集 B |
|---|---:|---:|---:|---:|
| 仅 MF | 221 | 543,510 | 3,911,680 | 23,564,288 |
| 仅 XAudio2 | 243 | 526,936 | 3,129,344 | 15,151,104 |
| 完整会话 | 269 | 573,954 | 33,116,160 | 49,295,360 |

进程私有提交和默认堆已分配不是同一个指标。完整会话从第 90 次到第 100 次，私有提交增加 28,213,248 B，默认堆已分配仅增加 20,860 B。尚不能证明来自具体分配点、缓存或泄漏。可额外设置 `CGPUI_MEDIA_CYCLE_TRIM=1`，让该独立测试进程在采集全部自然样本后仅对自身默认堆调用一次 `HeapOptimizeResources` 并另记结果；播放器不调用此操作。

两次独立干预对照在第 100 次后未复现 33 MB 高点，自然空闲后私有提交为 7,299,072 / 7,929,856 B，干预后为 4,272,128 / 4,206,592 B，默认堆已分配均未变。这只说明部分空间可回收；高点仍需在复现时采集分配栈和内存区域，不能用这两次回落替高点解释归因。

#### 高点复现与驻留帧对照

2026-12-22。设置 `CGPUI_MEDIA_CYCLE_REGIONS=1` 在测试进程内用 [VirtualQuery](../tests/media_player/cycle_regions.hpp) 汇总私有区域，不读取其他进程。第 318、325 轮完整会话第 90→100 次私有提交分别增加 25,874,432 / 23,773,184 B。第 325 轮 3 秒后仍为 **32,133,120 B**；仅在测试进程对默认堆做一次上述干预后为 **4,079,616 B**。前后私有区域已提交从 30,265,344 降到 2,211,840 B，保留量增加同样的 28,053,504 B，默认堆已分配仍为 524,780 B，句柄均 259。高点的大部分可以回收，但不是具体分配点的证据，也不应在播放器中强制整理堆。

第 335 轮再跑四个独立进程，各 100 次。[decode-held](../tests/media_player/cycle_video.hpp) 与 decode 都读取前五个视频帧和至少 9,504 个采样帧，只改变是否同时保留五张 RGBA。完整会话计的是待播队列，不含当前画面；每次析构并等待工作线程退出后还检查当前帧的弱引用，100 次全部失效。

| 分组 | 观察到的图像峰值 B | 空闲 3 秒私有提交 B | 默认堆干预后 B |
|---|---:|---:|---:|
| decode | 230,400 | 3,915,776 | 3,379,200 |
| decode-held | 1,152,000 | 5,603,328 | 3,444,736 |
| output | — | 3,133,440 | 3,055,616 |
| session | 1,152,000 | 9,043,968 | 4,313,088 |

本组没有复现上轮高点。区域和弱引用不能替代分配栈，也没有证明零泄漏。证据：`build/devtools/r5/c8-regions-分组-{318,325,335}.log`（325 仅 session）。

#### 本程序的大额分配

Windows x64 [独立探针](../tests/media_player/allocation_probe.cpp)只替换该 EXE 的普通 C++ new/delete，记录 ≥128 KiB 的请求；不含直接 malloc、显式对齐分配、系统 DLL 或所有堆提交。固定容量表按指针配对，支持跨线程归还。`stacks` 只保留本程序的返回地址偏移，溢出、截断或缺栈均判定结果不完整。启动前先用 `check` 验证阈值前后及跨线程释放。手动测量沿用上方开关测试的环境变量：

```powershell
$env:CGPUI_MEDIA_CYCLE_REGIONS = "1"
foreach ($mode in "check", "paused", "session") {
    foreach ($trace in "counts", "stacks") {
        mcpp run --release -p tests/media_player lab_media_allocations -- $mode $trace
        if ($LASTEXITCODE) { throw "$mode $trace failed" }
    }
}
```

第 357、359 轮每格独立进程 100 次开关。下表为进程私有提交的**最高采样值 / 末次空闲 3 秒**（B），不是分配累计量。`paused` 打开真实设备并预缓冲，但不启动消费。

| 状态 | 原测试（无替换） | 只计数 | 计数与栈 |
|---|---:|---:|---:|
| paused | 8,318,976 / 8,318,976 | 6,180,864 / 6,180,864 | 7,737,344 / 7,110,656 |
| session | 8,835,072 / 8,835,072 | 9,396,224 / 4,837,376 | 7,909,376 / 5,488,640 |

带计数的两种模式中，暂停组各 500 次申请、500 次归还，播放组各 600 次申请、600 次归还。每次 join 后存活数均为零；六组共 600 次末帧弱引用均失效。第 358 轮重链，仅屏蔽时间戳后逐字节一致。两组栈的同一串返回地址按 map 最近符号近似对应 [Reader::video_frame](../src/media/win32/mf_samples.cpp) → Reader::next → Stream::fill → tick → 会话工作线程。每笔 230,439 B 与 320×180 RGBA 加分配开销相符，不代表知道系统解码器内部的分配。未复现 32 MB 高点，**不能据此解释高点或证明无泄漏**。记录：`build/devtools/r5/c8-alloc-{summary-359,relink-358}.log`。

### 30 分钟连续时间码

macOS 也可用同一 `--long` 样本和以下探针，设 `CGPUI_MEDIA_FIXTURE` 为长样本目录并显式授权 `CGPUI_TEST_AUDIO=1`。须单独记录 `AVI/CoreAudio`、45,000 个解码帧、86,400,000 个源采样帧及退出后的帧释放。[Darwin 进程统计](../tests/media_player/long_resources_macos.hpp)为本进程 physical footprint、驻留与峰值字节，不同于 Windows 私有提交或 Linux 匿名驻留。此路径未做原机长播。

Windows x64 Release，2026-12-21。独立[长播探针](../tests/media_player/long_session.cpp)运行真实 MF 解码和 XAudio2 默认端点，固定零增益；不跳转、不循环、不替换时钟。生成样本需要约 1.5 GiB 可用空间，目录必须不存在。可先在另一个新目录用生成器和探针各自的 `--seconds 6` 做冒烟，不能计为长播。

```powershell
python -B scripts/dev/media_fixture.py --long --output media-long
$env:CGPUI_TEST_AUDIO = "1"
$env:CGPUI_MEDIA_FIXTURE = (Resolve-Path ./media-long).Path
./scripts/dev/build.ps1 --release -j 2 -p tests/media_player
mcpp run --release -p tests/media_player lab_media_long
```

- `long.avi` 为 128 × 72、25 fps、双声道 48 kHz PCM，1,591,920,332 B。SHA-256：`0149f1ee8224b379a0b0af487a722d0aff96a714d416ef5c1c4bc6bd943d9762`。[文件检查](../tests/ci/media_long_fixture_test.py)另行核对全长索引、逐帧二进制计数、每秒首末帧文字、闪块和脉冲。
- 实时 1,800,265 ms，消费与提交均为 86,400,000 个采样帧，含起始补静音 96 帧，无裁剪。解码 45,000 帧；从返回的 RGBA 像素核对了 45,000 个不同时间码。94,052 次时钟推进观测中，已消费音频时钟与当前帧 PTS 的绝对差 P95 为 **30 ms**。会话统计掉帧 0、欠载 0。
- 音频缓冲最多 6 槽，视频待播峰值 184,320 B，进程峰值工作集 28,217,344 B。结束至工作线程退出后，句柄从 389 降到 261，私有提交从 6,049,792 B 降到 3,219,456 B，末帧弱引用失效。单次长播不能解释上面 100 次开关的内存高点。

**Linux 第 350 轮未通过。** 同一长文件，Arch WSL2 无窗口、WSLg PulseAudio 默认输出。使用第 343–344 轮版本（早于 `play_pending` 与指定设备支持）。22 分钟采样时已核对 33,001 个时间码，P95 38,854 µs，输出端一次欠载。墙钟 1,354,731 ms 时因设备不可用退出 1，媒体位置 1,325,988,854 µs，提交 63,657,600、消费 63,647,465，客户端欠载 0、输出端欠载 32、掉帧 0。线程已退出、末帧弱引用失效。最后阶段有 Windows 窗口和端点测试重叠，不能据此定因。见 `build/devtools/r5/c8-linux-long-350.log`。

**Linux 第 383 轮再次未通过。** 对同一长文件复核 SHA-256，重跑期间未并行启动其他音频或图形窗口探针，存在构建和无声测试负载。第 18 个媒体分钟落后墙钟 48,511 µs，输出端欠载 0；第 19 个媒体分钟落后 76,632,920 µs，输出端欠载 1,053。最终在墙钟 1,381,757 ms、媒体位置 1,149,034,895 µs 报设备不可用，退出 1。消费 55,153,675 帧、提交 55,163,520 帧，核对 28,726 个时间码；时钟与帧 PTS 差 P95 仍只有 38,854 µs，但输出端欠载 **1,776**、实际进度落后 232.72 秒。客户端欠载和掉帧均为 0，工作线程已退出，末帧弱引用失效。见 `build/devtools/r5/c8-linux-long-383.log`。因此不能仅根据音视频相对偏差判断实时性，端点与图形探针并发也不是这类失败的必要条件。

第 391 轮起，探针每 60 秒**墙钟**及终态输出[工作线程分段统计](../tests/media_player/long_pacing.hpp)：`max_poll_us` 为运行中一次输出 status 调用的最大耗时，`max_gap_us` 为调用间最大空档，`max_cursor_gap_us` 为两次观测到消费推进间的最长时间（含初次等待与未完成停顿），另列各自达到 25 ms 的调用数和间隔数。只装饰真实输出，未用墙钟推进媒体、未改长播时限。第 393 轮 WSLg 默认端点三次 6 秒样本耗时 6,034 / 6,017 / 6,016 ms，输出欠载均为零，最大调用空档 5,889 µs。这是短测，不能冲抵长播失败。

#### 短样本与其他进程同时绘制

第 396 / 397 轮，使用同一个 `lab_media_long --seconds 6` 和 150 帧短样本。图形负载为单独进程运行 Vulkan SDK 1.4.341.1 的 `vkcube --width 320 --height 240 --wsi wayland` 或 `--wsi xcb`，使用 llvmpipe。探针本身不绘图。下表按执行顺序记录，时长为探针墙钟，不是设备延迟。

| 输出 | 图形进程 | 墙钟 ms | 消费帧 / 288,000 | 输出欠载 | 结果 |
|---|---|---:|---:|---:|---|
| WSLg 默认 | 无 | 6,014 | 288,000 | 0 | 通过 |
| WSLg 默认 | Wayland | 66,006 | 211,915 | 158 | 超时 |
| WSLg 默认 | XCB | 3,020 | 0 | 1 | 设备不可用 |
| WSLg 默认 | 无，紧接上轮 | 3,007 | 0 | 未建立流 | 打开失败 |
| 私有 null sink | Wayland | 7,254 | 288,000 | 0 | 通过 |
| 私有 null sink | XCB | 7,287 | 288,000 | 0 | 通过 |

Wayland 超时组前 60 秒轮询 11,704 次，单次最长 82 µs，最大空档 7,542 µs，消费游标最长间隔 960,261 µs。客户端仍有 PCM 且这次没有超过 25 ms 的工作线程轮询空档。移除绘制负载后服务也没有立即恢复，不能把后续组当成独立冷启动，或据此认定服务内部根因。未改系统音频设置、增大默认缓冲或用墙钟绕过停顿。记录：`build/devtools/r5/c8-linux-{graphics-396,privategfx-397}.log`。

长播探针不创建窗口，未测显示器扫描输出或扬声器发声。设备热拔、真实声画校准同步、其他操作系统原生长播仍待验。倍速、字幕、全屏、压缩格式矩阵、硬解与流媒体不在本次结果内。
