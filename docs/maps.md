# 离线地图 · C7 预览

```powershell
./scripts/dev/build.ps1 --release -j 2 -p examples/maps -p tests/maps -p tests/maps_archive
mcpp run --release -p examples/maps lab_maps
./scripts/dev/test.ps1 --profile release -p tests/maps
./scripts/dev/test.ps1 --profile release -p tests/maps_archive
```

默认是[程序生成的虚构群岛](../examples/maps_scene/offline.cpp)，从东经 179.5°、北纬 10°、缩放 3 开始。选中海洋保护区、跨反经线航线或港口；拖动平移，Esc 取消拖动，滚轮或双击按指针缩放。方向键平移，PgUp / PgDn 缩放，Home 回起点，R 重试。底图和覆盖层分开，不请求任何网络服务。

地图获得焦点后，按 **N** 选下一个可见要素，**Shift+N** 选上一个，**Esc** 清除选择。可以直接从保护区、航线依次选到三个港口，再回绕到保护区。选中项有外框，底部显示类型、业务 ID 和名称。Tab 仍由宿主切换焦点。

可改用自己的 **可信、已获授权** 目录：`mcpp run --release -p examples/maps lab_maps -- --tiles DIR --attribution "Source and license"`。需有当前位置对应的瓦片。仅读取相对目录下的 `z/x/y.png`，XYZ 的 y 从北往南；每张 256 × 256，编码文件不超过 1 MiB。缺图显示错误，不请求公共服务，不擅自填入演示数据；切到真实目录时不绘制虚构标记。目录不是文件系统隔离环境。署名参数不能代替数据许可。

## 本地 XYZ 归档

有既有瓦片时，选择 **ZIP 的存储模式**，直接把 `z/x/y.png` 放在包根下，不要套目录、写目录项或再次压缩 PNG。使用与目录相同的瓦片定义和授权要求。也可以生成一份有 320 张色块、完全不含地图数据的独立样本：

```powershell
python -B scripts/dev/map_fixture.py build/maps/coordinates.zip
mcpp run --release -p examples/maps lab_maps -- --archive build/maps/coordinates.zip --attribution "Synthetic XYZ test tiles"
```

示例仅读取本地文件，打开真实数据时不绘制虚构标记。样本只覆盖 Z3、Z4，按 PgUp 再 Home 可验证缩放和复位，其他层级会缺图。生成器不会覆盖已有文件。

已有获准离线使用的瓦片时，可用[打包器](../scripts/dev/pack_map.py)创建新文件：

```powershell
python -B scripts/dev/pack_map.py build/tiles build/maps/survey.zip --attribution "Source and license"
mcpp run --release -p examples/maps lab_maps -- --archive build/maps/survey.zip --attribution "Source and license"
```

输入须为受信任、内容固定的纯 XYZ 目录。工具拒绝符号链接或重解析点、非规范地址、无瓦片或过大的输入。按数字排序，检查 PNG 头和声明尺寸，不代替完整解码。署名以 UTF-8 写入 ZIP 注释，查看时仍须显式给出获准显示的署名，不自动信任文件元数据。输出必须在输入目录外、文件系统支持硬链接；先写入同卷临时文件，成功后才创建目标，不替换已存在的路径。Python `zipfile` 的非 ZIP64 写入上限可能低于读取器上限，大包请按范围拆分。[测试](../tests/ci/map_fixture_test.py)核对顺序、署名、拒绝覆盖、错误时不发布部分归档和 320 张 RGB 图像。

- [ArchiveSource](../include/cgpui/maps/archive.hpp) 是独立的 `TileSource`；嵌入时显式添加 [cgpui.maps-archive](../packages/maps-archive/mcpp.toml) 依赖并包含 `cgpui/maps/archive.hpp`。只用程序源或目录源的应用仍只依赖 `cgpui.maps`。构造时[同步读取目录](../src/maps/archive_index.cpp)，示例在开窗前构造；运行中的应用可在工作线程构造后再交给视图。目录只读，不预解码。传入错误路径、空署名或不支持的目录抛 `std::invalid_argument`。
- 只支持单卷 ZIP32，文件至多 4,294,967,295 B，中央目录至多 8 MiB、1–65,534 项。仅支持存储方式 0、需要的解包版本不高于 2.0、标志为空或仅有 UTF-8 位。允许注释；拒绝加密、数据描述符、ZIP64、替代文件名、重复项、绝对路径、前导零、越界坐标及重叠。各记录须连续且无前缀。不是通用 ZIP 解包器，也不是 MBTiles 或 PMTiles。
- [按需读取](../src/maps/archive.cpp)每次独立打开文件，对照索引中的长度、局部头、文件名和 CRC-32，每 32 KiB 检查停止请求，沿用[目录源的解码限制](../src/maps/tile_png.cpp)。不把条目路径传给文件系统，不解压写盘。缺项、本地记录损坏或图像无效均返回单瓦片错误。索引、文件句柄和解码器开销不属于 Q1 位图驻留字节。
- 仅用于受信任且读取期间不变的文件。CRC 可发现当前项的意外损坏，不认证来源，也不主动监视其他条目；替换归档后应重建源和池。分发前按[资源清单](resource-manifest.md)逐项核查授权和归档字节。

## 本地矢量瓦片

```powershell
./scripts/dev/build.ps1 --release -j 1 -p examples/maps_vector -p tests/maps_vector
./scripts/dev/test.ps1 --profile release -p tests/maps_vector
python -B scripts/dev/vector_map_fixture.py build/maps/survey
mcpp run --release -p examples/maps_vector lab_maps_vector -- build/maps/survey --attribution "Synthetic MVT survey"
mcpp run --release -p examples/maps_vector lab_maps_vector -- build/maps/survey --attribution "Synthetic MVT survey" --night
```

[生成器](../scripts/dev/vector_map_fixture.py)只创建新目录。320 张合成瓦片（共 61,632 B）覆盖 Z3 / Z4，交替使用 4096 和 8192 两种 extent，包含港口、多边形孔和跨瓦片航线。按 PgUp，航线按缩放级别变色；Home 回到反经线。东西两侧的陆地颜色来自 `shore` 字符串属性。示例[样式](../examples/maps_vector/survey.cpp)面向这些图层；其他数据需按实际的图层名、属性和值定义规则。文件和署名不自动授权分发。

- 只给消费者添加 [cgpui.maps-vector](../packages/maps-vector/mcpp.toml)，包含 [cgpui/maps/vector.hpp](../include/cgpui/maps/vector.hpp)。`VectorSource(root, credit, style)` 保存不可变样式快照，仅读取可信、固定目录的 `z/x/y.mvt`。外部提供字节时可直接调用 `render_vector_tile(id, bytes, style, stop)`。换样式时用新源、新池，不沿用旧图像键。
- 支持[Mapbox Vector Tile v2](https://github.com/mapbox/vector-tile-spec/tree/master/2.1) 的**未压缩子集**。每张 ≤1 MiB，零字节代表合法空瓦片；要求每层显式给出 version=2 和 extent 1–65536。支持乱序字典、拆分的 packed 和 unpacked 字段、多点、多线、多面及孔。检查命令、标签索引、UTF-8、面积、外环和孔的绕序及孔的包围盒，不验证任意自交或凹多边形的完整拓扑。只接受已知几何类型，拒绝重复层、重复属性键及 group 字段。损坏或超额的瓦片整张失败，即使对应图层没有匹配样式也不静默跳过。
- 每层最多 8192 个键和 8192 个值，层名与键各 ≤1024 B，字符串值 ≤64 KiB；单要素 ≤4096 顶点、64 个标签，整数坐标在 [−extent, 2×extent] 内。整张最多 64 层、4096 个要素、32768 顶点和 32768 个标签。每次读取、解码、绘制均检查停止请求，不承诺抢占单个文件系统或绘图库调用。
- `VectorStyle` 按数组顺序绘制至多 64 条规则；`*` 匹配任意层，缩放范围是闭区间。非空 key 要求字符串值精确相等，样式值至多 4096 B，数字与布尔属性不转字符串。线宽和点半径按 256 像素瓦片计，必须大于 0 且不超过 64。透明或缩放范围外的规则不消耗绘制预算。[绘制前检查](../src/maps_vector/style.cpp)限制匹配记录 ≤8192、累计顶点 ≤65536、估算工作量 ≤8,388,608。大圆按外框、线按长度和宽度、环按外框和周长估算，含越界部分；不是实际像素计数或耗时保证。
- 复用已有 [PlutoVG](../third_party/VENDORED.md) 在后台 CPU 栅格化，孔使用非零绕序，每个任务独立画布，输出 256² 直通 alpha RGBA8。复用地图的 Q1 工作集、上传和邻级占位。1 MiB 是输入上限，不含字典、路径、绘图库临时内存。不是 GPU 矢量管线、全套 Mapbox Style、文字排版或底图要素拾取，未支持 gzip 和在线 MVT。

## 授权 HTTP 瓦片

[可选包 cgpui.maps-http](../packages/maps-http/mcpp.toml)提供 [HttpSource](../include/cgpui/maps/http.hpp)。适用于应用已获准在线取图、内存缓存并按期刷新的静态 PNG 服务。没有默认服务器，程序、目录、ZIP、矢量源均无网络回退。配置应由应用可信代码提供，不能直接来自文档、瓦片或不受信输入。示意中的保留域名仅说明格式：

```cpp
using namespace cgpui::maps;
HttpGrant grant{.prefix = "https://tiles.example/survey/",
                .attribution = "Replace with the actual credit",
                .cache_seconds = 300, .access = TileAccess::https};
Map map({700}, std::make_shared<HttpSource>(grant));
```

- 授权默认关闭；每个实例限定一个 HTTPS DNS 主机、443 端口和以 `/` 结束的简单 ASCII 路径。拒绝凭据、查询参数、片段、转义字符、点路径及不规范的地址。仅 `TileAccess::loopback_test` 允许明文 `http://127.0.0.1:非特权端口/`。不跟随重定向，不附认证、Cookie 或代理，不关闭 TLS 校验。没有凭据管理、动态授权、持久缓存或离线下载。显式声明不等于取得数据许可。
- GET 固定追加 `z/x/y.png`，要求成功状态 200、`Content-Type: image/png`、明确且匹配的 Content-Length、原始响应头 ≤16 KiB、正文 ≤1 MiB，沿用 PNG 尺寸和解码校验。只接受明确的 `max-age`（可带 public、immutable），减去 Age 后至少覆盖申请的期限。拒绝 no-store、private、no-cache、压缩、分块、内容范围、Vary、Set-Cookie 等不支持的语义。这是[受限静态服务契约](../src/maps_http/headers.cpp)，不是完整 HTTP 缓存。
- 来源期限 1–86400 秒，应用可通过 `ImageLimits.cache_lifetime_ms` 缩短。默认只取可见瓦片，获准后才可显式打开一圈预取。整池按[固定快照到期](resources.md#快照到期)，当前可见时到期会触发刷新请求，错误可按 R 重试；并非每次移动都重试仍可见的失败瓦片。没有后台循环补取或断网后继续展示已过期缓存的策略。应用需根据服务频率上限配置并发和期限。
- [Windows](../src/maps_http/win32.cpp) 用系统 WinHTTP，缺少要求的选项时报告失败。5 秒单阶段超时，并在阻塞调用间检查整体时限及取消，不保证 5 秒内抢占同步调用。[Linux / macOS](../src/maps_http/curl.cpp) 选择系统 libcurl ≥7.85，需要异步 DNS 和线程安全初始化，传输设 5 秒超时。见[依赖](platform-dependencies.md)。只在目标平台运行过的路径才计入验证。

```powershell
./scripts/dev/test.ps1 --profile release -p tests/maps_http
./scripts/dev/build.ps1 --release -j 1 -p tests/maps_http
python -B scripts/dev/map_http_fixture.py PATH_TO_LAB_MAPS_HTTP_PROBE
```

[本地 HTTP/1.1 样本](../scripts/dev/map_http_fixture.py)只在 IPv4 回环随机端口临时监听。[探针](../tests/maps_http/loopback.cpp)验证成功图像的全部像素、拒绝跳转、错误类型、过短有效期、禁止缓存、截断、超限、损坏和缺图，再通过 Map 和 TestApp 的时钟确认同一 XYZ 在 999 ms 时复用、1000 ms 时重新获取，蓝通道从 64 变为 208。服务端独立校验 12 次 GET 的顺序、路径和请求头。这是真实本地 HTTP 传输和模拟时钟，不是公网 HTTPS、实测证书或商业服务验收。

第 42 轮 Windows WinHTTP 与 Arch WSL2 libcurl 8.21.0 均通过上述 12 次请求。日志 `build/devtools/r5/c7-http-fixture-42.log`、`build/devtools/r5/m4-linux-05/c7-http-fixture-42.log`。TLS 路径只检查授权参数与未发送的配置，未接入实际 HTTPS 服务。

## 嵌入

- 显式依赖 `cgpui.maps`，参看[场景](../examples/maps_scene/scene.cpp)。传给 [Map](../include/cgpui/maps/map.hpp) 的第一个图像 ID 给覆盖层，紧随其后的 slots 个 ID 留给瓦片。每个源应支持并行读取，提供非空署名并响应停止请求。不同源使用不同池。
- [MapCamera](../include/cgpui/maps/camera.hpp) 使用 Web Mercator，纬度裁到约 ±85.051129°，经度环绕，缩放 0–20。投影选离中心最近的世界副本。按缩放整数部分取瓦片，小数部分等比显示。多次出现的同一 XYZ 只取一次。
- [OverlayLayer](../include/cgpui/maps/overlay.hpp) 接受非零、唯一业务 ID。相邻点走短弧，整个路径再平移到可见副本。区域是最多 256 顶点的简单无孔环。支持拾取与可见节点，标注碰撞只隐藏文字，不删除语义项。与图表共用可选的 [CPU 批绘](../include/cgpui/raster/batch.hpp)。相机和内容不变时复用位图。变化时整层重新栅格化，非 GPU 矢量瓦片。
- 瓦片缓存复用 [ImagePool](resources.md)，优先可见，再取一圈邻居。默认 96 个需求、2 个并行任务、128 槽、32 MiB CPU 位图、每帧 ≤12 次且 ≤4 MiB 上传。覆盖层另计，最大 8 Mi 像素。可见需求超上限或视口不在支持范围时布局失败。缩放等待时可裁用已上传的父级，或拼接已有的下一级，不计入本级就绪。
- 程序、目录和 ZIP 默认不过期；另有[可选 MVT](#本地矢量瓦片)及[受限 HTTP 来源](#授权-http-瓦片)。无定位、导航和地理编码。

## 键盘浏览与选择

[选择顺序](../src/maps/map_selection.cpp)与覆盖层一致：先区域、后线、再标记，同类按添加顺序。一个 ID 的多个世界副本只占一步，每个副本保留独立的语义按钮和选中外框。没有名称、标签因碰撞被隐藏或要素重名都可以选择。瓦片中已经绘成像素的地物不在此列表里。

键盘、单击和辅助功能调用共享同一选择。稳定的地图节点报告当前序号、可见总数及快捷键。平移使选中项离屏时保留 ID 并报告离屏，下次从当前可见列表的首项或末项开始，不移动相机。列表为空时不截获 N。按键重复、窗口或地图失焦、指针捕获、输入法预编辑、Ctrl / Alt / ⌘ 组合键也不触发切换。

拖动中按 Esc 只撤销平移，按住不放不会顺带清掉选择。停止拖动后再按一次 Esc 才清除；没有选中项时 Esc 交还宿主。选中要素覆盖整个视口时，外框沿地图内缘绘制，不被地图自身的裁剪吞掉。

[键盘用例](../tests/maps/map_keyboard_test.cpp)检查选择、语义树和绘制命令；[移窗用例](../tests/maps/map_owner_test.cpp)检查切换选择时不重复上传覆盖层、满屏区域仍有选框，清空重加同一 ID 后的旧按钮不激活新要素。均为 TestApp 验证，不替代原生读屏或真实键鼠验收。

## map.offline

[相机](../tests/maps/camera_test.cpp)、[叠加](../tests/maps/overlay_test.cpp)、[瓦片](../tests/maps/tiles_test.cpp)及[控件](../tests/maps/map_test.cpp)测试覆盖几何、反经线、高纬度、重复世界、文件错误、旧任务故意迟到、模拟断网和超时、错误重试、邻级占位和重传。锚点在测试坐标下按经纬度误差 < 1e-9 度检查，不是全域浮点精度承诺。

运行 `lab_maps_probe dx12` 或 `lab_maps_probe vulkan` 前将 `CGPUI_RENDERER` 设为相同后端。[探针](../tests/maps/native.cpp)用程序注入，检查首屏海面和标记的回读像素、署名、跨反经线拾取、拖动、锚点、复位和闲帧上传。首个本级瓦片、可见本级齐全和等待阶段分别计数。空白帧统计只问视口内是否发出任一本级或邻级瓦片绘制命令，不能证明逐像素无空洞。

## 长时间回访

`lab_maps_revisit dx12|vulkan|metal` 配合相同的 `CGPUI_RENDERER`。这个[实窗探针](../tests/maps/revisit.cpp)只用两组不相交的 Z6 色块，每处四张，禁预取。西侧红色、东侧绿色，东侧静置 128 帧后回西侧。三次均核对同一呈现帧的四个象限、绘制计数、静帧零上传及来源加载次数。地图[覆盖层](../src/maps/map_paint.cpp)不占瓦片名额，另验同尺寸、同相机久置和移窗。

第 731 轮修正前，Win32 Intel DX12 / Vulkan、Arch WSLg llvmpipe X11 / Wayland 上回访均报告地图就绪，但两个连续帧累计丢弃 8 个图像绘制，读回匹配 **0/4**。改用[图像池帧龄检查](resources.md#长时间未绘制后的回访)后，上述四条路径和 WSLg dzn 两条路径均为 **4/4**，累计加载 4 → 8 → 8，上传 4 → 8 → 12，静帧无额外上传。没有关闭渲染器淘汰，也没有重新取图。属于程序驱动的帧读回，不代表物理屏幕、Metal 或独立 Linux。

## 离线漫游压力

构建 `tests/maps` 后运行 `lab_maps_pressure 4096`，批数限 1–4096。常规 [pressure_test](../tests/maps/pressure_test.cpp) 只跑两批。这里把 CPU 缓存和异步任务与窗口渲染隔开；上面的回访探针才使用实窗和 GPU。

把程序标准输出单独保存为日志（不混入构建输出），确认进程退出 0 后，运行 `python -B scripts/dev/map_pressure_report.py 路径.log`。[汇总器](../scripts/dev/map_pressure_report.py)检查样本顺序、每步累计计数、过期字节增量、销毁结果和平台字段，输出各项进程水位的范围与首尾中位数；[夹具](../tests/ci/map_pressure_report_fixture_test.py)覆盖缺行、重复、混用平台及伪造计数。不能从日志反推退出码。

[固定路线](../tests/maps/pressure_run.cpp)始终使用一个 TestApp、一个窗口和同一个池。Z10 赤道上每批 16 步，64 步绕行一次，跨反经线。每步先访问一个不相交视区，尚未派发完成就改变需求，再向东移动一列。各视区有 4 张可见、12 张一圈预取；相邻两区恰好共用 12 张。每帧限 2 张、512 KiB。逐步核对加载、命中、过期、淘汰与驻留等式；检查两帧补齐、平移复用和静帧零上传。每次稳定后任务记录为 0、组记录为 1；最后再启动两个任务立即销毁地图，先验登记表归零，再等提供器释放与工作线程排空。

第 731 轮，两端各 **65,536 步，1,441,794 个工作池作业**（含关闭前两个）。关闭前均为 1,441,792 张票据，131,072 次取消且全部结算为过期，786,432 次命中、1,310,688 次淘汰、393,216 次上传命令，峰值 16 排队、2 并发。每批末 32 个槽、8,388,608 B 位图。每端各 65,536 次池重画通知，并非显示帧或系统唤醒次数。

| 进程点样本 | 开始 B | 前 / 后各 256 批中位 B | 最高批末 B | 关闭并排空 B | 漫游期间句柄 / fd |
|---|---:|---:|---:|---:|---:|
| Windows 私有提交 | 2,297,856 | 12,271,616 / 12,271,616 | 12,271,616 | 3,244,032 | 149 |
| Arch WSL2 匿名 RSS | 733,184 | 13,795,328 / 13,795,328 | 16,941,056 | 3,571,712 | 4 |

从开始析构到确认排空的一次样本分别为 678 / 374 μs。被取消时已返回的像素累计分别有 10,523,246,592 / 584,843,264 B，和工作线程实际抢到的执行时间有关，不是驻留量。整次用时 11.77 / 32.15 秒，是高频周转测试，不是长达数小时的用户会话。进程样本含运行时与分配器，两个平台口径不同；不证明零泄漏、系统内存压力自适应或 GPU 长期占用。原始数据见 `build/devtools/r5/q1-731/latest-pressure-{win,linux}.log`，共核对 8,192 个批末样本。

## map.archive

[归档测试](../tests/maps_archive/archive_test.cpp)使用独立生成的双瓦片 ZIP，覆盖并发、取消、同长度替换、局部头和索引损坏、1 MiB 边界、CRC 正确但 PNG 损坏等情况。运行 `lab_maps_archive_probe vulkan build/maps/coordinates.zip` 或替换为 `dx12`，同时设置同名后端。[窗口探针](../tests/maps_archive/archive_native.cpp)使用上面的 [Python zipfile 样本](../scripts/dev/map_fixture.py)，在反经线两侧分别从 RGB 读出 x、y 和缩放级别，三次检查署名、真实呈现帧和图像上传量。必须是目标层级的瓦片，不能以邻级占位、虚构标记或一张重复图片通过。

2026-12-22 第 30 轮 Win32 150% Intel Graphics，DX12 / Vulkan 分别 12 / 22 帧。Z3 → Z4 → Home 三次各核对 15 处样本，累计上传 18 → 36 → 36 张；空闲帧、返回首页新增上传都为零。并发任务峰值 2，池内 CPU 位图峰值分别 20 MiB 和 15.5 MiB。日志 `build/devtools/r5/c5-lab_maps_archive_probe-*-30.log`。这是注入按键和渲染读回，不是实体输入或网络服务测试。

第 32 轮 WSLg 100% X11 / Wayland（llvmpipe 软件 Vulkan）分别 27 / 22 帧，三阶段各 15 个样本，累计上传同为 18 → 36 → 36；并发峰值均为 2，CPU 位图峰值分别 9.25 / 14.5 MiB。日志 `build/devtools/r5/m4-linux-05/c5-archive-*-32.log`。不是独立 Linux 硬件测试；各次异步完成顺序可不同。

## map.vector

[行为测试](../tests/maps_vector/vector_tile_test.cpp)以手工编码的消息验证分段字段、属性类型、图层顺序、直通透明度、多线与多面；另验[错误与预算](../tests/maps_vector/vector_invalid_test.cpp)及[目录并发](../tests/maps_vector/vector_source_test.cpp)。[Python 样本测试](../tests/ci/vector_map_fixture_test.py)另行读取所有 320 个文件。窗口用独立生成的数据，不是第三方地图服务或第三方编码器互操作认证。

令 `CGPUI_RENDERER` 与第一个参数一致，运行 `lab_maps_vector_probe vulkan build/maps/survey` 及其 `--night` 版本。与 ZIP 探针共用[呈现帧、按键及预算检查](../tests/maps/xyz_probe.hpp)，[像素期望](../tests/maps_vector/native.cpp)独立于样式函数。取反经线两侧完整可见的瓦片，在每张上读 9 处：外部背景、孔、陆地、内外线、两处港口和两侧边缘的航线。要求帧键一致、署名可见、本级齐全、没有邻级替代、无虚构标注。

2026-12-22 第 42 轮 Windows Intel Graphics 150%，DX12 日 / 夜分别 11 / 13 帧、Vulkan 23 / 24 帧。各次 Z3 → Z4 → Home 每阶段各验 36 个样本，累计上传 18 → 36 → 36；静帧及回首页新增上传均为零。并发峰值 2，CPU 位图峰值分别为 DX12 20 MiB、Vulkan 11.25 MiB。普通地图、ZIP、两种独立示例和 Studio full 同轮通过。证据 `build/devtools/r5/c7-vector-*-42.log`。均为程序注入，不是物理键盘或鼠标验证。

同轮 Arch WSLg 100% llvmpipe 软件 Vulkan，X11 日 / 夜 43 / 43 帧、Wayland 31 / 31 帧。三个阶段同样各 36 个样本，累计上传 18 → 36 → 36，CPU 位图峰值 X11 均 9 MiB，Wayland 9.75 / 9.5 MiB。普通地图、ZIP、两个独立示例和 Studio full 均通过。记录 `build/devtools/r5/m4-linux-05/c7-vector-*-42.log`。非独立 Linux 或硬件 GPU 验证。

## 矢量与网络按需链接

基础地图和 [Studio](studio.md) 都不引入新的可选来源；地图 CLI 的窗口运行器仅由两个独立 CLI 编译。[B1 检查](../scripts/ci/size_tools/studio_links.py)除校验原有 11 项程序的对象包与库外，也拒绝误归到基础包的 `src/maps_vector/` 和 `src/maps_http/` 对象。没有把独立矢量示例加入原对照名单。第 42 轮 Windows MSVC Release 同一次链接图：

| 程序 | 文件 B | MVT 对象 | HTTP 对象 | ZIP 对象 |
|---|---:|---:|---:|---:|
| lab_maps | 2,170,368 | 0 | 0 | 2 |
| lab_maps_vector | 2,155,520 | 8 | 0 | 0 |
| lab_maps_http_probe | 1,005,056 | 0 | 4 | 0 |
| lab_studio | 3,047,424 | 0 | 0 | 0 |

记录 `build/devtools/r5/c7-size-42.log`，8 个程序中只有回环探针链接 winhttp.lib。HTTP 探针使用 TestApp，不能用它的文件大小估算窗口版的体积。共享图像池新增的到期能力及地图策略也有开销，不能把不同功能或不同链接顺序的文件大小差额当作可选包的独占成本。

同轮 Arch WSL2 GCC Release，用宿主 glibc、未剥离 ELF。地图 CLI 10,243,576 B、矢量 CLI 10,234,728 B、回环探针 9,532,856 B、Studio 11,733,312 B。四者的三类可选对象数与上表一致；8 个 ELF 中只有回环探针有 `libcurl.so.4` 直接依赖及 `HttpSource::load` 全局定义。两个矢量消费者以外未找到 `VectorSource::load`、`render_vector_tile` 全局定义。记录 `build/devtools/r5/m4-linux-05/c7-{b1,size}-42.log`。

**增量构建。** Arch WSL2、GCC 16.2.1、mcpp Release，先后对 `tests/maps`、`tests/maps_vector` 执行 `scripts/dev/build.sh --release --configure-only -p …`，在同一个源目录下对比 Ninja 中 1,111 个同路径的 C++ 对象。直接为矢量包再声明一次 PlutoVG 会调换 LunaSVG 和 PlutoVG 的 `-ffile-prefix-map` 顺序，947 个共享对象的本地编译设置发生变化。改为复用 renderer → LunaSVG 已导出的 PlutoVG（保留头路径和静态宏）后只剩 12 个；两次比较均无参数集合差异。只看编译数据库会漏掉这组映射。此对照不等同于计时或二进制收益。原始记录 `build/devtools/r5/m4-linux-05/c7-dependencies-41.log`。 第 42 轮复核新增样例共同构建时，与基础地图共享的 1,116 个对象设置全部一致。另见[11 个消费者的重链接记录](studio.md#2026-12-22--可选矢量与网络来源复核)。

## 归档按需链接

[基础地图包](../packages/maps/mcpp.toml)保留目录源、PNG 校验和相机等，排除 `archive*.cpp`。[归档包](../packages/maps-archive/mcpp.toml)只提供 ZIP 索引与按需读图，单向依赖基础包。Studio 和程序源探针依赖[地图场景](../examples/maps_scene/mcpp.toml)，不依赖 CLI。只有[独立入口](../examples/maps/mcpp.toml)和[归档探针](../tests/maps_archive/mcpp.toml)显式选择 ZIP，原有 `lab_maps --tiles` 和 `--archive` 参数不变。

2026-12-22 第 34 轮，同一系统、同一 Release 配置、相同功能，分别在拆分前后构建。表内是**未打包的文件字节**。Linux 用 Arch WSL2 主机 glibc，未剥离符号；Windows 为 MSVC x64。两列不作跨系统比较。

| 程序 | Windows PE 前 → 后（差值 B） | Linux ELF 前 → 后（差值 B） |
|---|---:|---:|
| Studio | 3,044,352 → 3,042,304（−2,048） | 11,768,432 → 11,718,528（−49,904） |
| 程序地图探针 | 2,118,144 → 2,116,608（−1,536） | 10,230,016 → 10,180,144（−49,872） |
| 地图 CLI | 2,166,784 → 2,166,784（0） | 10,232,480 → 10,232,480（0） |
| ZIP 探针 | 2,202,112 → 2,202,112（0） | 10,239,512 → 10,239,512（0） |

拆分前两个不读 ZIP 的程序也有归档对象输入，Linux 的 `nm -C --defined-only` 能找到 `ArchiveSource::load` 的全局定义。拆分后这两个 ELF 已无该符号，两个消费者保留。Windows 的 Studio 链接对象从 1,428 降到 1,426，两个错误文案在拆分前已不存在，不能据此推算 ZIP 代码在 PE 中的独占字节。对象顺序、路径和对齐均可能影响文件大小。Windows 与 Linux 的[链接检查](../scripts/ci/size_tools/studio_links.py)要求地图示例恰好各有一个读取和索引对象，拒绝旧路径回流。原始记录：`build/devtools/r5/c7-size-{before,after}-34.log`、`m4-linux-05/c7-size-{before-joint,after}-34.log`。拆分后四条窗口路径的地图两个探针、ZIP 示例及 Studio full 均通过；不是安装包或硬件输入验收。
