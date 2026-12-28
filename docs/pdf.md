# PDF 阅读器 · C6 预览

[Reader](../include/cgpui/pdf/reader.hpp) 是可选包 `cgpui.pdf` 的单页及连续阅读器。它接收生成新 [PdfDocumentProvider](../include/cgpui/pdf/provider.hpp) 的工厂，不依赖特定解码器。示例另外选择 `cgpui.pdfium`。默认消费者不查找、下载、链接或安装 PDFium。

## 离线运行

从工作区根目录执行。先自行准备受信任、匹配架构的 PDFium 动态库。**只打开可信文件**：本适配器在应用进程内执行，无文档沙箱。不要将第三方文档提供的路径用作解码库路径。

```powershell
./scripts/dev/build.ps1 --release -j 2 -p examples/pdf -p tests/pdf
mcpp run --release -p examples/pdf lab_pdf -- --create-fixture atlas.pdf
mcpp run --release -p examples/pdf lab_pdf -- --create-outline chapters.pdf
$env:CGPUI_PDFIUM = (Resolve-Path 'C:\your-approved-runtime\pdfium.dll').Path
$env:CGPUI_PDF_FIXTURE = (Resolve-Path ./atlas.pdf).Path
mcpp run --release -p examples/pdf lab_pdf
./scripts/dev/test.ps1 --profile release -p tests/pdf
$env:CGPUI_RENDERER = 'dx12'
mcpp run --release -p tests/pdf lab_pdf_probe -- dx12
mcpp run --release -p tests/pdf lab_pdf_outline_probe -- dx12
mcpp run --release -p tests/pdf lab_pdf_thumbnail_probe -- dx12
```

生成[原创 300 页 Solar Atlas](../examples/pdf/fixture.cpp)不需要加载 PDFium；只创建新文件，已有文件不会覆盖。可直接传入自己的文件名代替环境中的样本。Home / End 首末页，左右或 PgUp / PgDn 翻页，C 切换单页 / 连续阅读，F3 查找，+/- 缩放，单页模式滚轮缩放、放大后拖动平移，Esc 撤回拖动，R 顺时针旋转，0 复位，F5 重试。Linux 使用构建和测试脚本的 .sh 版本，导出绝对库路径及样本路径，选择 vulkan。没有配置环境变量时，提供器测试只验证后端不可用路径；真实渲染探针会拒绝运行。

## 连续阅读

按 **C** 切换视图。连续模式里滚轮、↑ / ↓ 或鼠标拖动可连续跨页。精确滚轮按逻辑像素移动，普通滚轮每格 72，方向键每步 48。Esc 取消拖动并恢复起点。PgUp / PgDn、← / →、Home / End 切到目标页中心。按 0 恢复 100%、无旋转并居中，仍保留当前模式。打开新文件恢复单页。

- 接入方调用 `Reader::set_continuous(true)`，布局后可用 `scroll_by(逻辑像素)`，正值向后，改变后请求重画。`status().page` 是离视口中心最近的页，从 0 开始；`page_offset` 是相对页中心的偏移量，按页槽步长计，范围为 `[-0.5, 0.5)`。正好一半时归入后一页。
- [等高页槽](../src/pdf/reader_flow.cpp)高度为视口高度乘缩放比例，间距 12。每页在自己的槽内等比适页并居中，横竖混排可能留白，不是按纸张物理尺寸无缝拼接。改变尺寸、旋转和缩放保留相对锚点并钳制到首尾可滚范围。只查锚页和相邻两页，无需先扫描整本文档尺寸；未解码完成不改变槽位。
- [按需绘制](../src/pdf/reader_flow_paint.cpp)只绘制与视口相交的页槽。锚页先上传，`ready` 和 `page_bounds` 只表示锚页；`images.visible`、`images.ready` 分别为所有可见图像及已可绘制的数量，含打开的缩略图。可见页未齐时不阻塞 UI。切回单页可以复用相同尺寸的位图，无需按模式再缓存一份。
- [几何测试](../tests/pdf/flow_test.cpp)覆盖十万页文档的微滚动、首尾和半页边界。[混排测试](../tests/pdf/reader_flow_test.cpp)用位图标签匹配绘制命令，验证跨页拖动取消、两页及三页同框、共享上传额度耗尽、恢复时每帧一张且不重解码、旋转和切换文档。

## 跨页搜索与高亮

独立阅读器宽度至少 320 且文档打开后，**Ctrl / Cmd+F** 或 **F3** 打开标题栏内的查找框。Enter 或 F3 查找下一处，Shift+Enter 或 Shift+F3 查找上一处。Esc 先取消输入法预编辑，再关闭面板并回焦页面。可在结果页单击后继续 F3。输入框与 Markdown 共用 [SearchField](../include/cgpui/ui/search_field.hpp)，不改变页面可用尺寸。关闭后同一文档保留查询，换文件清空字段及其历史。Studio 嵌入 Reader，不接管独立示例的查找栏。 [回调关闭测试](../tests/pdf/search_panel_test.cpp)验证剪贴板读取期间同步关闭查找栏，即使实时焦点尚未切回页面，也不会写入已经关闭的输入框。

- 接入方调用 `reader.find(query, previous)`，返回 true 仅表示接受，再请求渲染。区分大小写，单行 UTF-8，1–4,096 字节。按提供器的文字顺序查找，不折叠空白、不跨页拼接或做 Unicode 规范化。首次从当前页开头 / 末尾查，重复查询按上次命中的起始字节继续，可重叠并回绕一次。相同方向的在途重复请求合并。换词、有效翻页或滚动、拖动、换源、挂起或 `clear_search()` 可取消。
- `status().search` 独立于位图状态。`scanned` 是已完成批次查过的不同页数；`match` 的 `page` 和 `byte_offset` 分别指从 0 起算的页序号和该页所提取 UTF-8 文本内的字节偏移，不是 PDF 文件偏移。无命中区分 `not_found` 和全书未提取到文字的 `no_text`；权限、损坏或超限等错误单列 `error`，不把未能查完当作查无结果。
- [批次扫描](../src/pdf/reader_search_scan.cpp)一次最多八页，逐页取文本，单页超过 4 MiB 拒绝搜索。双向 KMP 使用 8 KiB 前缀表，回绕只留起始页候补位置，不缓存全书文本或命中列表。只挂一个[低优先级搜索作业](../src/pdf/reader_search.cpp)，每批完成后唤醒当前窗口；查找期间不新增相邻页预取。图像和文本作业在工作线程上串行进入同一提供器，已进入的批次可能推迟渲染。切文件等旧任务排空，迟到结果不覆盖新查询。
- 有几何支持时，[PDFium](../src/pdf/pdfium_text.cpp)只为命中范围再次读取文字层，复用文本解码规则映射 UTF-8 与 PDFium 字符下标，按内置旋转和裁剪框换算。可选 `text_bounds` 返回至多 256 个归一化矩形，阅读器再按用户旋转和实际页框[叠加高亮](../src/pdf/reader_highlight.cpp)。放大时尽量把第一个框移至视口中央。旋转、缩放不重新搜索；缺符号、矩形不可用或几何超限时仍可定位到页，`rectangles` 为零。扩展了提供器虚表，旧的 C++ 提供器实现需重编。高亮不是自由选区或复制。
- [扫描用例](../tests/pdf/search_scan_test.cpp)、[强制交错](../tests/pdf/reader_search_test.cpp)、[查找栏](../tests/pdf/search_panel_test.cpp)、[几何回退](../tests/pdf/search_highlight_test.cpp)和[可选符号夹具](../tests/pdf/pdfium_text_test.cpp)分别验证边界、取消与迟到、预编辑和焦点、四方向的单页/连续投影、代理对及权限。关闭前调用 `close()` 并继续布局以在工作线程释放文件；直接析构空闲阅读器时，最后一份文档可在调用线程上释放。

## 文字选择与复制

阅读器取得焦点后按 **T** 从平移切换到选字。单击纸面选中最近的有框字符，拖动包含首尾两个字符，可从后向前选。连续模式支持跨可见页拖选，按住鼠标时也可用滚轮跨页；没有自动翻页。松开并等待高亮后按 **Ctrl / Cmd+C** 复制。Esc 取消选区，再按 T 恢复平移。翻页、切文档、开始查找或挂起会清除选区。放大和旋转保留已完成选区。

- 接入方调用 `set_text_selection(true)`，检查 `status().selection`；只有 `ready` 时 `selected_text()` 才有内容。返回的是借用的 UTF-8 视图，跨状态更改使用前请复制。无权限、不支持字符几何、超限和损坏走错误分支；无文字为 `no_text`。这些状态及加载中不写剪贴板。
- [已绘页命中](../src/pdf/reader_hit.cpp)使用实际纸面、裁剪和用户旋转。端点按逻辑像素距离选择当时可见的字框，避免 400% 放大后单击空白复制到屏外文字。提供器 [text_layer](../src/pdf/pdfium_layer.cpp) 按复制权限读取，复用文字解码与内置旋转投影。[范围](../src/pdf/reader_selection_range.cpp)按文档文字顺序而非屏幕坐标排列，保留中间空白，跨页另加一个 LF。相邻同排字符可合并高亮。没有字框的空格不是端点，最近字框选择不等价于段落或分栏语义识别。
- 一个[拖选作业](../src/pdf/reader_selection_tasks.cpp)运行期间只保留最后一个新端点，同次手势复用重叠页的文字层。最多连续 8 页，每页最多 1 MiB UTF-8 与 65,536 个框，最终文字含分隔符不超过 1 MiB，高亮最多 4,096 框。按页释放提供器锁；结束手势后不保留整页文字缓存。这些 CPU 数据不计入位图预算。
- [输入测试](../tests/pdf/selection_input_test.cpp)在 TestApp 内存剪贴板验证正反选、跨页、四向旋转和复制；[取消测试](../tests/pdf/reader_selection_test.cpp)强制旧提取迟交、挂起和换源。常规窗口探针只核对 `Page 1`、字框位置与清除结果，不改系统剪贴板。

### 键盘选字

按 **T** 进入选字模式。例如，按 **Ctrl / Cmd+A** 选当前页，按 **Shift+PgDn** 扩到下一页末，等两页高亮后用 **Ctrl / Cmd+C** 复制。**A 只选当前页，不是全文**。Esc 先清选区，T 返回平移。

| 选字模式中的按键 | 结果 |
|---|---|
| → / ← | 没有选区时从本页首框 / 末框开始，否则从活动端前进 / 后退一个字框，越过页边界后随动。 |
| Shift+→ / ← | 固定起点，移动活动端。反向拖选后也能继续用键盘调整。 |
| Shift+Home / End | 扩展或收缩到活动页首框 / 末框。 |
| Shift+PgUp / PgDn | 逐页向前 / 后扩选；反向可逐页收回。最多连续 8 页，抵达上限不翻页，也不丢失原选区。 |
| 不加 Shift 的 PgUp、PgDn、Home、End | 仍为普通翻页和首末页跳转，离开当前页清除选区。 |

[键盘端点](../src/pdf/reader_selection_keyboard.cpp)按提供器的文字层顺序移动，而不是按字框横坐标排序。单个字框可以覆盖多个字符，不能把它等同于 Unicode 字素。外端点取有框字符，中间的空白照原样复制，页间另加一个 LF。键盘可选择屏外字框并把活动端移入视口；鼠标仍只命中可见纸面。阅读器语义提供页范围、活动页和框序号，不把选中文字写入节点。查找框获得焦点后，选全和复制只作用于查找框。

键盘与拖选共享有界后台提取、权限和大小检查。文档打开后，键盘选字不需要等页面纹理上传。刚松开鼠标时，方向键等待拖选端点解析；若可见纸面没有字框，则从本页首框或末框开始执行排队的移动。**Ctrl / Cmd+A** 改为选择当前页，取代仍在执行和等待的移动。正在提取时，复制不会写入旧选区。

连续按键复用相交页；未完成时至多排队 32 次离散移动，自动重复最多排队一次。清选、换源、挂起或移交窗口时撤销未完成请求；窗口失焦也释放文字层缓存。参见[移动与高亮](../tests/pdf/selection_keyboard_test.cpp)、[迟交和焦点](../tests/pdf/selection_keyboard_tasks_test.cpp)及[真实 PDFium 样本](../tests/pdf/selection_pdfium_keyboard_test.cpp)。后者使用上方两个环境变量，按独立提取的 9 页文字核对结果，只写 TestApp 的内存剪贴板。

### 独立剪贴板验证

此前独立应用只处理了复制按键，没有像 TestApp 那样为运行时挂接服务。现在 PDF 和 Studio 在启动前调用 [enable_text_clipboard](../include/cgpui/app/text_clipboard.hpp)。接入代码：

```cpp
#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/ui/window_runtime.hpp"

cgpui::AppRunnerOptions options;
// Pass these options to Application::run after configuring the window.
cgpui::enable_text_clipboard(options);
```

[应用层适配](../src/app/text_clipboard.cpp)不改变未选用它的程序。第一次读写才调用工厂，同一运行时的多个窗口共享服务；保留原有 setup 并允许它覆盖服务。传递的文本必须为有效 UTF-8 且无内嵌 NUL，避免写出半截却当作剪切成功。已有服务可直接通过 `WindowRuntime::set_clipboard` 借用，宿主负责生命周期。用例见[延迟创建和跨窗口](../tests/ui/app_text_clipboard_test.cpp)。Wayland 默认工厂目前是进程内回退，不代表系统选区已成功转交。

Linux 有独立的 [X11 探针](../tests/pdf/clipboard_x11.cpp)，需要 Xvfb、xauth、Python 3 和可用 Vulkan 后端。使用前述生成的 300 页样本和受信任库，两个环境变量都必须是绝对路径。不要直接对桌面运行探针。

```bash
bash scripts/dev/build.sh --release -j 1 -p tests/pdf
# BIN is the bin directory of this mcpp Release configuration.
bash scripts/dev/pdf_clipboard_x11.sh "$BIN/tests-pdf/lab_pdf_clipboard_probe"
```

[包装器](../scripts/dev/pdf_clipboard_x11.sh)使用单独授权文件，禁用 X11 TCP，验证本地显示套接字属于本次新建的 Xvfb，再在子进程中切换显示；启动失败不复用桌面。第 61 轮 Arch WSL2、llvmpipe Vulkan 跑了 9 帧：独立 XCB 客户端先写入中文标记，未选中时 Ctrl+C 不改它；从数字反向拖到 P，第二个客户端实际读回 `Page 1` 的 6 字节；替换成含 emoji 的文本，再按 Esc 和 Ctrl+C，仍读回替换值。运行时走 PDFium、控件、按键路由、平台剪贴板与跨连接传输，未用内存剪贴板模拟对端。记录 `build/devtools/r5/m4-linux-05/c5-clipboard-61.log`。这是私有显示、注入事件与软件绘制，不是实体输入、Windows / macOS 剪贴板、Wayland 系统选区或应用退出后持久化验证。

第 62 轮再跑 3 次，每次仍为 9 帧，合计 4 次通过（同目录 `c6-clipboard-{1,2,3}-62.log`）。另在 Win32 DX12、Win32 Vulkan、WSLg X11、WSLg Wayland 逐项运行 DataGrid、日期、Markdown、PDF、Studio 共 20 个首帧，并运行常规 300 页 PDF 探针，依次为 69、98、101、84 帧。搜索、高亮、选区、换源、链接确认框与取消通过，静止帧零上传。常规探针不写系统剪贴板，也不打开浏览器；帧数随异步任务完成顺序变化。

## 缩略图侧栏

独立示例按 **P** 显示缩略图。方向键逐页跳转，PgUp / PgDn 跳一屏，Home / End 到首末页，也可以单击缩略图。滚轮在侧栏内只滚预览，在正文中仍按当前阅读模式操作。正文锚页变化时侧栏跟随；图像到达不会打断独立浏览。P 或 Esc 回到正文，B、F3 分别切到目录、查找。最小窗口 320 × 320；窄窗覆盖纸面而不缩小正文。切换侧栏保留缩放、锚页及相对偏移。

- 宿主在 `layout` 前调用 `set_thumbnails(first, count)`，从零计页，最多五张，越过文档末尾截断。传 0 张关闭。先 `reader.paint`，再用 [thumbnail(page)](../src/pdf/reader_thumbnails.cpp) 返回的可见图像描述符[等比绘制](../examples/pdf/thumbnails_paint.cpp)。挂起时不暴露图像，换文档重置请求。不要缓存描述符跨帧使用。
- [调度](../src/pdf/reader_pages.cpp)共用原文档、单个工作线程通道、八个图像槽和一帧一张的上传预算。锚页与可见正文优先，侧栏打开时不再预取正文邻页。每张预览由提供器单独栅格化，最长边 256 像素，跟随旋转，不随正文缩放、DPI 或窗口尺寸变化。键最高位与正文隔离。预览失败不影响正文，F5 重试。
- [预算](../src/pdf/reader_raster.cpp)：每张预览最多 256 KiB。仅 50% 和 75% 可能同时露出三页正文，这两档正文每页最多 15.5 MiB，三页加五张预览最多 47.75 MiB；其余档位正文每页仍为 16 MiB。上限只取决于栅格键，不因侧栏开关重建正文。缓存仍是 48 MiB。关闭侧栏保留可淘汰的缓存，`status().thumbnails` 分列可见范围、就绪、失败和所有驻留预览的条目数、容量；`thumbnail_residency` 写出键、槽位 ID、容量。图像总计减去预览子集才是正文。
- [工作线程测试](../tests/pdf/reader_thumbnails_test.cpp)强制三页正文与五张预览争用同一额度、在途预览被正文抢占、快速滚动后换书且旧任务仍交回同键像素；另验零授权、恢复、重试、挂起再换窗。[面板测试](../tests/pdf/thumbnail_panel_test.cpp)验证键鼠、无障碍调用、首尾、失焦、窄窗和焦点恢复。

2026-12-22 第 19 轮：[三色 PDF 探针](../tests/pdf/thumbnail_native.cpp)在 Win32 Intel 150% DX12 / Vulkan 以及 WSLg 100% X11 / Wayland 软件 Vulkan 各完成 11 / 14 / 18 / 17 帧。每次先看蓝色首页，End 到红色末页，再点击绿色中页。每次同帧检查正文与三张预览的绘制资源和页色，三张独立预览各 198 × 256、202,752 B，共 608,256 B，静帧新增上传均为 0。键、图像 ID 和帧序号见 `build/devtools/r5/c6-lab_pdf_thumbnail_probe-*-19.log` 及 `m4-linux-05/c6-thumbnail-*-19.log`。这是程序输入和渲染读回，不是物理设备验证。

第 30 轮在 Vulkan 文字绘制及裁剪统计改动后重跑 Windows Release。DX12 / Vulkan 的 300 页、目录及缩略图探针分别通过 69 / 98、12 / 13、13 / 14 帧；三张缩略图仍共 608,256 B，正文与预览不共用纹理。见 `build/devtools/r5/c5-lab_pdf*_probe-*-30.log`。

第 32 轮 WSLg 100% X11 / Wayland 软件 Vulkan 分别通过 105 / 100 帧（300 页）、18 / 18 帧（目录）、18 / 17 帧（缩略图）。蓝 → 红 → 绿的正文与三张预览同帧匹配，预览共 608,256 B，静帧不重传。日志 `build/devtools/r5/m4-linux-05/c5-{pdf,outline,thumbnail}-*-32.log`。帧数受调度影响，不用于比较平台快慢。

## 书签目录

独立示例打开 `chapters.pdf`，按 **B** 加载目录。↑ / ↓、Home / End、PgUp / PgDn 选择；← 折叠或回到父项，→ 展开或进入子项。单击标题或按 Enter 跳到本地目标页，无页码的组只切换展开。Esc 或 B 返回页面，F3 切到查找。窗口至少 320 × 320；宽窗复用缓存侧栏，窄窗覆盖在纸面上，不改变光栅尺寸。目录由现有 [TreeView](../include/cgpui/ui/tree_view.hpp) 虚拟化，展开时不为每个书签创建界面节点。

- [Reader](../src/pdf/reader_outline.cpp) 的 `request_outline()` 在打开后可用，按需请求并合并重复读取。检查 `status().outline`；`ready` 且 `bookmarks().empty()` 表示无目录，缺可选接口为错误。返回先序、零基深度和可选的零基页号，借用到 `clear_outline()`、挂起或换源。翻页不重读。
- [PDFium 目录](../src/pdf/pdfium_outline.cpp)迭代遍历并拒绝重复节点；最多 4,096 个书签、32 层、每标题 4,096 字节、合计 1 MiB UTF-8。解码 UTF-16 代理对，折叠换行、控制和方向覆盖符。仅直接目标与本地 GoTo 解析为页号；不执行 URI、远程目标或其他动作，不还原 PDF 指定的目标页内缩放与位置。
- [独立三页样本](../examples/pdf/outline_fixture.cpp)包含无目标分组、中文和非 BMP 字符、两类本地跳转和外部动作。生成时只创建新文件，不覆盖旧文件。[目录探针](../tests/pdf/outline_native.cpp)分别以键盘和指针跳转，读回绿、红两页，核对外部项不跳页及 Esc 回焦。大纲上限和窗口虚拟化由 [TestApp](../tests/pdf/outline_panel_test.cpp) 单独验证。

## 外部链接确认

独立阅读器获得焦点时按 **L**，然后单击实际纸面上的 URI 注解。窗口至少 320 × 320。只在确认框完整显示地址后，单独按 **O** 或单击 **Open link** 才向宿主请求打开。Enter、按键重复或原点击的抬起不会确认。Esc、失焦、切文档会取消。地址过长、无法完整显示、重叠目标、非支持协议均不提供打开动作。系统没有打开服务时显示失败，不尝试命令行回退。示例不把普通文字自动识别成链接。

- 组件只做[按点检查](../src/pdf/reader_link.cpp)，`inspect_link(position)` 接收窗口逻辑坐标，和选字共用逆旋转与纸面命中。只在 `status().links.phase == LinkPhase::confirm` 时可借用 `pending_link()`，不代表地址可信。调用 `clear_link()` 立即取消。每页最多 2,048 项，每项含末尾 NUL 不超过 8,192 字节，合计 1 MiB。与目录共用[一个元数据作业位](../src/pdf/reader_metadata_internal.hpp)，换源等待旧作业退出，同代取消也拒绝迟交。
- [语法策略](../src/pdf/reader_link_policy.cpp)仅接受最多 2,048 字节、小写 `https://` 前缀、多段 ASCII DNS 名与受限 ASCII 后缀；不接受凭据、端口、IP 字面量、IDN、控制字符等。它不查 DNS、不保证目标可信、不验证重定向。[确认与系统调用](../examples/pdf/link_prompt.cpp)只属于示例。Studio 未启用外部打开。X11 和 Wayland 当前平台服务返回不支持。
- [确认测试](../tests/pdf/link_prompt_test.cpp)在 TestApp 记录服务调用，Windows 和 Linux 的窗口探针只检查 Atlas 首页注解、完整地址和取消，不打开浏览器。

## 资源与取消

- [打开](../src/pdf/reader_open.cpp)在工作线程上创建提供器、读文件和查询页数。正在打开时多次换文件只保留最后一个待打开路径。页大小和栅格化也不在 UI 线程。一个 Reader 串行访问文档，不并行调用同一提供器。换源立即失效旧画面，取消旧工作，确认退出后才在工作线程释放旧文档、打开下一份。换源前即使旧预取已开始，也不能提交到新文档。
- 在窗口预留连续 8 个图像 ID。render 内 `layout` 后加入元素树；paint 只取本帧已上传的可见键并裁剪。修改状态后请求重画。按文档代次隔离 [Q1](resources.md) 工作集；键包含从 0 开始的页码、物理视口尺寸、DPI、25% 缩放档和 90° 旋转档。先锚页，再其余可见页，最后用相邻页补足最多三页。第一页不等待全书解析成位图，也不先取得所有页面的尺寸。
- [预览](../src/pdf/reader_pages.cpp) 50–400% 适页缩放，物理位图单边 ≤8192，单页 ≤16 MiB RGBA；必要时降低位图分辨率，逻辑缩放不变。缓存总量 ≤48 MiB，独立在途解码预约 16 MiB，一帧至多上传一页。缓存不含原文件、PDFium 内部堆、运行时任务记录或 GPU 资源。
- [PDFium 适配器](../src/pdf/pdfium_library.cpp)只接受受信任的绝对路径。支持 Windows x64、Linux x86_64 及为 macOS 64 位编写的分支。活动提供器共享同一库，所有 PDFium 调用串行化，不可同时由别处初始化。打开前限文件 256 MiB、100,000 页；逐 64 KiB 检查停止。解析调用本身只能前后检查，渲染使用 progressive pause。提供器直接调用的像素上限是 16 Mi **像素**，不同于 Reader 的 16 Mi **字节**。
- 后端区分缺库、IO、密码、损坏、超限和不支持。按复制权限提取 UTF-8 文本，扫描页无文字时返回空文本；URI 注解只返回不可信元数据。示例不自动执行链接、嵌入脚本、表单或附件。没有 OCR、编辑或签名。新加可选虚函数及状态类型后，C++ 提供器和使用方需要重新编译。

## 可重现的后端盘点

本地测试取自 [pypdfium2 5.15.2 的公开 wheel](https://pypi.org/project/pypdfium2/5.15.2/#files)，只加载其中的 `pypdfium2_raw` 库，未安装 Python 包。库版本文件为 159.0.8149.0、flags 为空。以下是对解出的文件实测，**不代表可发布的依赖闭包**。

| 文件 | 字节 | SHA-256 |
|---|---:|---|
| Windows x64 pdfium.dll | 7,835,648 | `42d87f68957d745ce9377dfb1d8d63691e19082a7ec29ff421d22779d3142b29` |
| Linux x86_64 libpdfium.so | 8,271,176 | `c76dc0f7839644bfa7c3e3107a6068df714e339c861bb7d4519907b821d427f9` |
| 合成 atlas.pdf | 1,249,154 | `fc2a47656d9e416b186d01ec6e54b0452cd2628c031e1a5aa96ebdcaa8487417` |

Windows 库的直接导入为 advapi32、gdi32、kernel32、user32；Linux NEEDED 为 libpthread.so.0、libm.so.6、libgcc_s.so.1、libc.so.6 和 ld-linux-x86-64.so.2。库与测试文档合计 Windows 9,084,802 B、Linux 9,520,330 B；不含 EXE、许可和平台依赖。PDFium 使用 BSD 三条款，预构建工具项目另有 MIT 声明；随 wheel 的 `dist-info/licenses/BUILD_LICENSES` 和 `LICENSES` 还含字体、图像、ICU 等第三方条款。再分发前必须逐项确认对应构建、授权与应附声明。本次只使用 [B3 盘点模式](resource-manifest.md)，标记为未审批，不将库、样本或 wheel 放入仓库、SDK 或默认应用。

## pdf.long

[提供器测试](../tests/pdf/provider_test.cpp)验证像素方向、文本、URI、越界、损坏、重开与多实例。[交错测试](../tests/pdf/reader_test.cpp)强制旧打开、相邻预取、旧页渲染迟到，检查代次、保护预算、旋转、重传和密码错误。[探针](../tests/pdf/native.cpp)检查真实 PDFium 首页蓝色、末页红色、回到缓存、放大旋转、空闲不重传，在提交第 150 页后切到两页文档并核对新首页。耗时从应用运行开始算到帧回调，不是屏幕物理呈现时间；实际取消次数依线程时序，不能用一次竞速代替受控迟到测试。

[连续阅读探针](../tests/pdf/flow_probe.hpp)在 100% 缩放对照第 299、300 页，在 50% 对照第 298–300 页。每组颜色从同一呈现帧读取，既检查较低位置的峰值柱，也检查相邻页页头。[搜索探针](../tests/pdf/search_probe.hpp)从首页输入 `CGPUI Page 300`，核对已扫 300 页及末页红色；换词后反查第 299 页、前进到末页再回绕首页，分别核对紫色和蓝色页头。对比首页首次、标记和关闭三帧的标题与对照区，再继续原来的切文件检查。

### 2026-12-21 · 四条呈现路径

同一份 300 页样本和上列 PDFium 库。各路径均通过 `flow_pixels=2+3`、`scanned=300`、`search_pixels=300,299,1`，静帧没有新上传。标题变化按 PDF 设计坐标逐点采样，低分辨率下多个采样点可能落在同一像素。对照区是同一页内除标题外的采样点；清除后所有采样点均须复原。

| 环境 | 帧数 | 驻留峰值 B | 标题改变样本 | 对照区改变 / 清除后改变 |
|---|---:|---:|---:|---:|
| Win32 Intel Graphics 150% DX12 | 58 | 32,957,744 | 5,133 | 0 / 0 |
| Win32 Intel Graphics 150% Vulkan | 86 | 32,957,744 | 5,133 | 0 / 0 |
| WSLg X11 100% llvmpipe Vulkan | 90 | 9,755,780 | 5,456 | 0 / 0 |
| WSLg Wayland 100% llvmpipe Vulkan | 88 | 9,755,780 | 5,456 | 0 / 0 |

这是注入事件与真实渲染读回；WSLg 使用软件 Vulkan，不代表独立 Linux 设备、物理输入或跨屏验证。原始日志位于 `build/devtools/r5/m4-table-flow-{dx12,vulkan}-10.log` 和 `build/devtools/r5/m4-linux-05/search-native-{x11,wayland}-10.log`。

### 2026-12-22 · 选区、目录和链接

保留上述 300 页样本和命中高亮检查，增加[真实文字反向拖选](../tests/pdf/selection_probe.hpp)与[注解提示取消](../tests/pdf/link_probe.hpp)。从数字 1 拖到 P，要求逐字节得到 `Page 1`，两个端点的字形区域都要发生变化，邻近对照区及 Esc 后全区差异均为零。另用新三个色块页面的独立文档验证六个书签、键盘跳绿页、鼠标跳红页、无目标外部项不跳页及回焦。帧数来自两次独立窗口运行，非性能基线。

| 路径 | 300 页 / 目录帧数 | 选区改变样本 | 对照区 / 清除后 | 注解提示与 Esc |
|---|---:|---:|---:|---|
| Win32 Intel Graphics 150% DX12（15） | 68 / 12 | 2,177 | 0 / 0 | 通过 |
| Win32 Intel Graphics 150% Vulkan（15） | 98 / 13 | 2,177 | 0 / 0 | 通过 |
| WSLg X11 100% llvmpipe Vulkan（17） | 103 / 18 | 2,224 | 0 / 0 | 通过 |
| WSLg Wayland 100% llvmpipe Vulkan（17） | 102 / 18 | 2,224 | 0 / 0 | 通过 |

第 15 轮 Windows、WSLg 均验证过三项功能。之后第 16 轮强化同代目录重读、借用选区或链接作为查找词、屏外字符和输入法迟交；第 17 轮修复[未绘制时的续画回调](resources.md#上传进度与重绘回调)。不同轮次的数据不视作同一构建。窗口探针不写剪贴板或打开外部 URL。日志：`build/devtools/r5/c6-lab_pdf{,_outline}_probe-*-15.log`、`build/devtools/r5/m4-linux-05/c6-{pdf,outline}-*-17.log`。
