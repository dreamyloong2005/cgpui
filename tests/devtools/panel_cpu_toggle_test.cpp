#include "../../examples/inspector/panel.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <string>

namespace {
using namespace cgpui;
using namespace inspector;

std::string labels(Panel& panel) {
  PaintList list;
  panel.paint(list, {840, 588});
  std::string output;
  for (const auto& command : list.commands()) {
    if (command.kind == PaintCommandKind::image) return {};
    if (command.kind == PaintCommandKind::text) output += command.text.content + "\n";
  }
  return output;
}
} // namespace

int main() {
  Session session;
  session.root = {10};
  session.other = {20};
  auto& log = session.timeline;
  TestApp app;
  auto tool = app.open_window(WindowOptions{}.size(840, 588), std::make_unique<Panel>(session));
  tool.draw_frame();
  auto& panel = *tool.root_view_as<Panel>();
  const auto key = [&](std::uint32_t code) { tool.dispatch_keystroke(KeyboardKey{.key_code = code}); };
  key(119);
  key(120);
  if (log.cpu_detail() || log.active()) return 1;
  key(118);
  FrameSample frame{.key = {.window = session.other}, .resource_revision = 37};
  auto& renderer = frame.statistics.renderer_frame.emplace();
  renderer.timings = {451, 2'500, 0, 4'000, 6'100, 9'333, 22'384};
  for (int i = 0; i < 10; ++i) {
    ++frame.key.present_sequence;
    if (i == 8) frame.ui_timings = UiTimings{7'000, 0, 90'000, 890};
    else frame.ui_timings.reset();
    if (!log.record(frame)) return 2;
  }
  key(40);
  const auto summary = labels(panel);
  if (!log.paused() || log.offset() != 1 || !summary.contains("F8: CPU stages") ||
      !summary.contains("Frame 9    r37") || !summary.contains("Draws:")) return 3;
  key(119);
  const auto detail = labels(panel);
  if (!log.cpu_detail() || !log.paused() || log.offset() != 1 || log.entries().size() != 10 ||
      !detail.contains("GPU time: N/A") || !detail.contains("F8: summary") ||
      !detail.contains("Frame 9   pace <1 us   prep 2 us   acquire N/A") ||
      !detail.contains("Rev 37   record 4 us   submit 6 us   present 9 us") ||
      detail.contains("Draws:") || detail.contains("Frame 10")) return 4;
  tool.dispatch_keystroke(KeyboardKey{.key_code = 119, .action = KeyAction::released});
  if (!log.cpu_detail()) return 5;
  key(120);
  const auto ui = labels(panel);
  if (!log.cpu_detail(CpuView::ui) || log.cpu_detail() || !log.paused() || log.offset() != 1 ||
      !ui.contains("Frame 9   build 7 us   layout <1 us") || !ui.contains("Rev 37   paint 90 us   forward <1 us") ||
      !ui.contains("Frame 8   build N/A   layout N/A") || ui.contains("pace ") || !ui.contains("F9: summary") ||
      log.entries().size() != 10 || ui.contains("Frame 10")) return 9;
  tool.dispatch_keystroke(KeyboardKey{.key_code = 120, .action = KeyAction::released});
  if (labels(panel) != ui) return 10;
  key(120);
  if (labels(panel) != summary) return 11;
  key(120);
  key(119);
  if (labels(panel) != detail) return 12;
  key(119);
  if (log.cpu_detail() || labels(panel) != summary) return 6;
  key(32);
  key(119);
  if (log.paused() || !log.cpu_detail() || !labels(panel).contains("Frame 10   pace")) return 7;
  key(27);
  if (log.cpu_detail() || log.active() || !log.entries().empty()) return 8;
  return 0;
}
