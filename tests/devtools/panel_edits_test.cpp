#include "../../examples/component_lab/progress.hpp"
#include "../../examples/inspector/panel.hpp"
#include "cgpui/ui/test_app.hpp"

namespace {
using namespace cgpui;
using namespace inspector;

std::string labels(TestAppWindow& tool) {
  PaintList list;
  tool.root_view_as<Panel>()->paint(list, tool.viewport_size());
  std::string text;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind == PaintCommandKind::image) return {};
    if (cmd.kind == PaintCommandKind::text) text += cmd.text.content + "\n";
  }
  return text;
}
} // namespace

int main() {
  TestApp app;
  Session session;
  auto scene = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto second = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto tool = app.open_window(WindowOptions{}.size(840, 588), std::make_unique<Panel>(session));
  session.target = session.root = scene.runtime_id();
  session.other = second.runtime_id();
  session.tool = tool.runtime_id();
  session.observer = std::make_unique<FrameObserver>(app);
  session.observer->exclude_window(session.tool);
  session.ticket = session.observer->request_capture(scene);
  scene.draw_frame();
  tool.draw_frame();
  // TestApp cannot read pixels. Preserve this receipt, not a fabricated snapshot.
  const auto receipt = session.ticket.id();
  if (!receipt.request || session.ticket.status() != CaptureStatus::unsupported) return 1;
  const auto key = [&](std::uint32_t code) { tool.dispatch_keystroke({.key_code = code}); };
  const auto click = [&](Point point, MouseButton button = MouseButton::left) {
    tool.dispatch_pointer_button(button, true, point);
    tool.dispatch_pointer_button(button, false, point);
  };
  constexpr Point edit{765, 564}, back{750, 32};
  key(115);
  click(edit);
  if (session.editing || labels(tool).contains("Edit   F4")) return 2;
  session.editing_enabled = true;
  const auto tree = labels(tool);
  if (!tree.contains("Edit   F4") || !tree.contains("cannot capture pixels")) return 3;
  session.controls_locked = true;
  key(115);
  click(edit);
  if (session.editing) return 4;
  session.controls_locked = false;
  for (auto event : {KeyboardKey{.key_code = 115, .action = KeyAction::released},
                     KeyboardKey{.key_code = 115, .modifiers = {.alt = true}},
                     KeyboardKey{.key_code = 115, .modifiers = {.control = true}},
                     KeyboardKey{.key_code = 115, .modifiers = {.super = true}}}) {
    tool.dispatch_keystroke(event);
    if (session.editing) return 5;
  }
  click(edit, MouseButton::right);
  if (session.editing) return 5;

  key(115);
  const auto waiting = labels(tool);
  if (!session.editing || !waiting.contains("Live parameters") || !waiting.contains("Waiting for live") ||
      waiting.contains("Export") || waiting.contains("Frame inspector")) return 6;
  tool.dispatch_keystroke({.key_code = 115, .repeated = true});
  key(118); // F7 cannot open the timeline in the editor.
  key(116); // F5, Tab and the hidden fields must not affect the original session.
  key(9);
  key(40);
  key('E');
  click({703, 348});
  if (session.timeline.active() || !session.editing || session.edit_row || labels(tool) != waiting) return 7;
  click(back);
  if (session.editing || labels(tool) != tree || session.ticket.id() != receipt || session.target != session.root)
    return 8;

  key(118);
  key(115);
  click(edit);
  if (!session.timeline.active() || session.editing || !labels(tool).contains("Event timeline")) return 9;
  key(27);
  click(edit);
  if (!session.editing || labels(tool) != waiting) return 10;
  key(27);
  if (session.editing || labels(tool) != tree) return 11;
  click(edit);
  key(115);
  return !session.editing && labels(tool) == tree && session.ticket.id() == receipt ? 0 : 12;
}
