# Progress：从实体按键到屏幕变色

这是 [T5 的首个用例](superpowers/plans/2026-12-18-makepad-devtools-alignment.md#6-自动化测试与物理验收)。
[离线复核工具](../scripts/dev/physical_progress_report.py)只读取本地文件，不启动应用、不注入输入、不截屏，也不上传录像。
它检查标注、校准记录和文件是否对应，**不能证明标注真实**。即使有 50 次有效观测，报告也固定为
`T5-review`、`physical=unverified`。目前只有合成夹具，没有签收任何实体设备。

## 采集

1. 构建并手动运行[独立交互入口](../tests/physical_progress/native.cpp)，保存这次运行的实际二进制文件和完整标准输出。它使用 [Component Lab](component-lab-baseline.md#复测) 的原始场景和窗口，预先聚焦滑块，不生成输入。
   记录本机系统、真实后端、驱动和显示模式。Windows 必须区分 DX12 与 Vulkan；X11、Wayland 用 Vulkan；Cocoa 用 Metal。
   软件适配器、远程桌面、合成事件、窗口读回及 present 时间都不能作为此处的物理证据。
2. 只采集获准的键盘和目标面板区域。用高速相机同帧记录右方向键与面板，或用同一采样时钟记录实体开关与光学传感器。
   事前约定按键起点（如首次闭合或行程标线）、色彩阈值和观察窗口。以外部参考校准频率，计入快门扫描、
   通道差、阈值及同步造成的剩余偏差上界。两路未同步、采样率可变、缺少校准或不能判定颜色时，不应推算延迟。
3. 预先将焦点放在下方滑块，确认显示 25%。测量目标是[上方 100×20 进度条](../examples/component_lab/progress_paint.cpp)，
   不是滑块。记录条外框在**该物理面板**上的左上角及尺寸，将条内逻辑点 (60,10) 映射到面板像素。
   按一次实体右方向键，确认[数值变为 75%](../examples/component_lab/progress_input.cpp)，采样点由蓝变绿。
   松开后用左方向键回到 25%，下一次动作前重新确认。复位不纳入采样片段。
4. 每次运行只用一个构建、键盘、面板、缩放、刷新率和共时钟采集组。更换条件另建文件，不拼接不同组的动作。
   保留原始记录，独立复核物理输入、实际后端、按键起点、颜色判定、校准和所有失败尝试。不要将录像、设备序列号或个人信息提交入库。

Windows 使用 PowerShell 7.4 以上，先构建，再将 `$binary` 指向本次构建的 `lab_progress_optical.exe`。
每次使用新目录和新的 `clock_id`（1–64 个英文字母、数字、下划线或短横线）。程序会打开可见窗口；
操作结束后请手动关闭，不要最大化、缩放、跨屏或切换设备。

```powershell
./scripts/dev/build.ps1 --release -j 1 -p tests/physical_progress
if ($LASTEXITCODE) { throw "build failed" }
python -B scripts/dev/verify_benchmark_lease.py $binary
if ($LASTEXITCODE) { throw "desktop lease check failed" }
python -B scripts/dev/verify_benchmark_lease.py $binary --invalid-args
if ($LASTEXITCODE) { throw "clock ID validation failed" }
if (Test-Path native.tsv) { throw "use a new run directory" }
& $binary run-A > native.tsv
if ($LASTEXITCODE) { throw "discard incomplete run" }
```

Linux、macOS 用 `bash scripts/dev/build.sh --release -j 1 -p tests/physical_progress` 后直接运行
`"$binary" run-A > native.tsv`，同样要求退出 0。不要将构建日志或标准错误合入凭据。
Windows 两项前置检查都持有桌面租约。合法标识应在租约冲突时退出 6；缺少、空白、含非法字符、过长或多余的参数应先退出 2。它们都不生成本次采集所需的原生凭据。
[会话检查](../tests/physical_progress/optical_session.cpp)要求实际系统、适配器、设备代次、缩放和视口稳定，无回退、漏绘或中断。
第一帧后及正常关闭时分别输出一行 UTF-8 记录；每帧核对元数据但不记录输入或图像。
[离线解析](../scripts/dev/physical_progress/native.py)要求两行匹配同一时钟标识、系统、后端、适配器及硬件标记。
比例按千分数记录，须在 100 到 32,000 之间；首帧为 1，末帧不得超过原生有符号帧计数上限 2,147,483,647。
先检查这些范围，再按缩放核对条尺寸（容差 1 像素），不能用取整后的尺寸为越界比例作证。
不能把环境变量、另一个进程或另一次运行的日志当作本次设备证据。
这些检测会影响运行负载，结果只描述该交互程序；窗口提交本身不能证明物理出光。

## 输入文件

以下数值只示范格式。所有标签均用非空短名称，不使用绝对路径。没有真实数据时保持待测。

`calibration.json` 保存本次校准，`source` 为 `high_speed_camera` 或 `synchronized_sensor`。
`sample_hz` 是同一时间轴上的固定采样率，不是面板刷新率。`clock_error_ppm` 是频率相对误差上界；
`skew_us` 是两路剩余的相对时差上界（微秒）。三项用整数，误差向上取整；无法界定时不填零冒充校准。
`method` 描述校准方法和两个判定阈值，`reference` 指向独立保存的校准凭据。

```json
{
  "schema": 1, "source": "high_speed_camera", "instrument": "camera-A", "clock_id": "run-A",
  "method": "reference pulses; key marker crossing; calibrated blue and green thresholds",
  "reference": "calibration-record-A", "sample_hz": 1000, "clock_error_ppm": 50, "skew_us": 120
}
```

`trace.csv` 由外部标注导出，按原始帧号或采样号排列，一行一次同步观测，以 LF 或 CRLF 结尾。
每次动作内逐帧标注，**不能只填变化点**。试次按 1 开始编号，整份记录的 tick 严格递增，
不同试次之间可以跳过复位时段。看不清的键或颜色标成 `unknown`，不要用前值填充。

```csv
trial,tick,key,bar
1,100,up,blue
1,101,up,blue
1,102,down,blue
1,103,up,blue
1,104,up,green
1,105,up,green
```

`session.json` 中 `actions` 按顺序列出**全部**尝试，含无完整记录的动作。
`focused` 为按键前滑块焦点，`before`、`after` 为独立确认的显示百分数；看不清填 `null`。
`window_ticks` 从按下算起，含截止点；每次最多 250,000 个采样点。像素数组分别为面板宽高、
条外框 x/y/宽/高、采样 x/y，左上角为原点。用 `Get-FileHash -Algorithm SHA256` 或
`shasum -a 256` 计算五份原件的摘要，以下占位符须替换为 **64 个小写十六进制字符**。

```json
{
  "schema": 1, "source": "high_speed_camera", "instrument": "camera-A", "clock_id": "run-A",
  "system": "win32", "backend": "dx12", "adapter": "device-A", "driver": "driver-version",
  "software": false, "input": "physical_right_arrow", "keyboard": "keyboard-A",
  "panel": "panel-A", "panel_px": [2560,1600], "refresh_millihz": 240000,
  "bar_px": [100,50,150,30], "sample_px": [190,65], "window_ticks": 500,
  "actions": [{"focused":true,"before":25,"after":75}],
  "sha256": {"build":"<binary>", "capture":"<recording>", "calibration":"<calibration.json>",
             "trace":"<trace.csv>", "native":"<native.tsv>"}
}
```

## 复核与解释

```powershell
python -B scripts/dev/physical_progress_report.py session.json --calibration calibration.json --trace trace.csv --native native.tsv --capture $recording --build $binary --output review.json
```

输出必须为新文件。对比延迟时加 `--require-50`。退出 2 表示输入或文件错误；退出 1 表示报告含失败、丢样或没有达到指定样本数；
退出 0 仅代表复核流程没有发现上述问题。请按动作检查 `trials`，不要只看百分位。

- [动作判定](../scripts/dev/physical_progress/edges.py)：要求至少两帧松开且为蓝色，随后单次按下。
  允许释放。首次绿色必须在截止点内，且至少再有一帧绿色确认。绿后回蓝、响应过晚、完整观察窗口内未响应或数值不符记失败。
  缺帧、未知状态、输入前已变绿、反复按下、记录过早结束、起点未确认等记为丢样。未列入清单的试次、重复或倒序 tick 直接拒绝。
- [时间区间](../scripts/dev/physical_progress/timing.py)：以首次绿色和首次按下相差的 tick 数估算。
  两个边沿都落在相邻样本之间，差值按 ±1 个采样周期计算，再以最快与最慢频率分别求下界和上界，
  加入剩余偏差并向外取整到微秒，下界不小于零。同一采样点变化不等于物理零延迟。
  单组至少 50 个有效动作才报告最近秩 P50、P95 及对应误差区间。保留慢样本、动作失败及丢样原因。不采用热更新或呈现耗时作为通过阈值。
