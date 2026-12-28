当前基线 f98762ff 加未提交工作区。已有 FrameStatistics、RenderRecord 和 RendererFramePixels；自定义效果需要贯通 PaintCommand 与 RenderFrame，不应把着色器入口塞进平台层。
Theme 已有应用/窗口覆盖和重绘；AccessibilityTreeSnapshot 不含稳定测试键。request_pixel_capture 只在成功 present 发布，last_frame_pixels 是可能留有旧帧的借用指针，必须按窗口和请求配对。
主窗口 after_render 在 layout 前，附加窗口单独维护；两者汇入 render_view。应共用按请求采集的帧事务而不是接管应用回调。UI 的子目录需显式增加 mcpp 源码 glob。
ViewInputState 已有焦点、悬停、捕获；PaintMetadata 仅有 opacity 和 transform。GridElement::layout_grid 会重新算布局，调试器应在实际布局过程中旁路采样。后端计时缺失时不能显示为 GPU 0 ms。

Makepad 按组件族组织，多项为默认特性；其 small profile 独立于普通发布。CGPUI 已有字形与图片缓存、Windows 双后端、独立 SDK 打包与工作区 CRT 策略，体积实验要比较同口径的最终消费者而非静态库总和。
已核实 Makepad Dock 拖放/恢复、按需取格、行情图、日期范围、Markdown 源码共用、PDF 首屏流式输送、Map View 和 Media 入口；局部重绘在其源码中注明默认关闭且只面向 Vulkan/GLES。不能把十亿逻辑单元格样例、复制速率探针或特定后端支持当成全平台实测收益。
依据 Makepad app_main! 的目标条件区分 iOS/tvOS、Web 与桌面默认字体。CGPUI 的 PaintCommand 并列存储多类负载，uniform_list 的通用遍历与 TreeView 的定高范围走不同路径，值得先量化再决定优化。
首轮 R0：原有 SliderElement 处理释放点击，不直接支持拖拽，故场景用 WidgetTreeBuilder + 受控捕获、焦点及 range 语义。真实窗口的成功帧由 after_frame 回调计数。mcpp 2026.12.13.2 的 Windows 本机构建用 configuration.triple、profile 和 artifacts 识别消费者，不记录 launch.env。
两次单独构建即使 EXE 长度一致，也出现哈希和 ZIP 字节不同。为防止混用，双后端改为一次构建、复制同一探针、串行运行，按后端分目录保存原始记录。
Vulkan 全量 glyph 批次含缓存历史，实际暂存只处理 plan.upload_commands。旧统计把 4,630 B 重复记为进度场景每帧上传；同一文本第二次呈现的回归原先退出 42，改为统计成功暂存的增量命令、保留饱和合并后通过。驱动调用与实际传输路径未改变。
M1：直接在 WidgetNode 常驻 optional<ElementKey> 的试验使未观测进度场景的 DX12 每帧请求字节 P50 从 202,511 变为 207,871。已撤下该字段，改为显式按帧登记，静态节点共用。最终 DX12 / Vulkan 的分配次数与字节 P50 均与 R0 相同；不宣称所有场景零成本。
架构套件限制根 mcpp.toml 不超过 100 行；将 ui 与 ui-testing 的包和测试条目分别并列后为 99 行，未放宽守卫。首次两轮链接期间工作区新增并行 Grid 翻译单元，mcpp 再发现后原命令通过，未修改 Grid 实现。
