#include "inspector_structure.hpp"

using inspector_guard::check;

int main() try {
  check("examples/inspector/mcpp.toml", 40, {"timeline_presented.cpp", "panel_cpu.cpp"});
  check("examples/inspector/timeline.hpp", 85, {"timeline_presented.hpp", "toggle_cpu(CpuView", "cpu_detail(CpuView"},
        {"pacing_wait_nanoseconds", "struct Presented {"});
  check("examples/inspector/timeline.cpp", 110, {"row.set_stages(", "Timeline::toggle_cpu(CpuView",
        "cpu_detail_ = CpuView::summary", ".ui_timings = sample.ui_timings"},
        {"pacing_wait_nanoseconds", "cpu_lines(", "std::chrono"});
  check("examples/inspector/timeline_presented.hpp", 30, {"struct Presented", "RendererFrameTimings stages", "set_stages("},
        {"shared_ptr", "FrameSample", "std::string", "PaintList"});
  check("examples/inspector/timeline_presented.cpp", 35,
        {"Presented::set_stages(", "timings.saturated", "timings.total_nanoseconds", "ns > left", "left -= ns"},
        {"std::string", "PaintList", "FrameObserver", "set_after_", "timeline.hpp"});
  check("examples/inspector/panel_cpu.hpp", 20, {"struct Presented;", "cpu_lines("}, {"timeline.hpp", "duration("});
  check("examples/inspector/panel_cpu.cpp", 55, {"cpu_lines(", "duration(", "N/A", "presentation_nanoseconds",
        "ui_lines(", "build_ns", "layout_ns", "paint_ns", "submit_ns"},
        {"frame_time_ms", "set_stages(", "timeline.record(", "request_capture", "FrameSample"});
  check("examples/inspector/panel.cpp", 155,
        {"case 119:", "trace.toggle_cpu()", "case 120:", "trace.toggle_cpu(CpuView::ui)"}, {"cpu_lines("});
  check("examples/inspector/panel_timeline.cpp", 155, {"cpu_lines(", "log.cpu_detail()", "F8: CPU stages",
        "F9: UI stages", "ui_lines("},
        {"duration(", "request_capture", "pacing_wait_nanoseconds", "toggle_cpu("});
  check("examples/inspector/smoke.cpp", 135, {"cpu_toggle=ok", "key(119)", "cpu_detail()", "key(120)", "ui_toggle=ok"});
  check("tests/devtools/mcpp.toml", 60, {"timeline_cpu_test.cpp", "panel_cpu_test.cpp", "panel_cpu_toggle_test.cpp"});
  check("tests/devtools/timeline_cpu_test.cpp", 125, {"TestApp", "maximum", ".stages", "saturated"});
  check("tests/devtools/panel_cpu_test.cpp", 65, {"cpu_lines(", "N/A", "<1 us", "saturated"});
  check("tests/devtools/panel_cpu_toggle_test.cpp", 85, {"key(119)", "key(120)", "labels(panel)", "log.offset()", "PaintCommandKind::image"});
  check("tests/devtools/shader_timeline.hpp", 65, {"same_stages(", "presentation_nanoseconds", "a.total_nanoseconds",
        "row.ui_timings != frame.ui_timings"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
