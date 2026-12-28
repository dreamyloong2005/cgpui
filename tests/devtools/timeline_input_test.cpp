#include "../../examples/inspector/timeline.hpp"

#include <iostream>
#include <type_traits>

namespace {
using namespace cgpui;
using namespace inspector;
constexpr WindowRuntimeId a{1}, b{2}, tool{3};
static_assert(std::is_trivially_copyable_v<InputChange>);

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

bool matches(const InputOwners& owners, const ViewInputState& state) {
  return owners.focus == state.keyboard_focus_element_owner && owners.view == state.keyboard_focus_owner &&
         owners.capture == state.pointer_capture_owner && owners.window_focused == state.focused;
}

template <typename Observation>
bool change(const Timeline& log, WindowRuntimeId window, const ViewInputState& before,
            const ViewInputState& after) {
  const auto& rows = log.entries();
  if (rows.size() < 2 || rows[0].window != window || rows[1].window != window ||
      !std::holds_alternative<Observation>(rows[1].detail)) return false;
  const auto* entry = std::get_if<InputChange>(&rows[0].detail);
  return entry && entry->observed_at == rows[1].sequence && rows[0].sequence == rows[1].sequence + 1 &&
         matches(entry->before, before) && matches(entry->after, after);
}

bool transitions() {
  Timeline log;
  log.open(a, b);
  const EventDispatchRecord event{.sequence = 400, .event_kind = EventKind::pointer_button};
  const ViewInputState idle{};
  ViewInputState held{.focused = true, .pointer_captured = true,
      .pointer_capture_owner = PointerCaptureOwner::element({7}), .keyboard_focused = true,
      .keyboard_focus_owner = ViewId{8}, .keyboard_focus_element_owner = ElementId{7}};
  FrameSample frame{.key = {.window = b, .present_sequence = 80}};
  frame.input = held;
  CHECK(log.record(a, event, &idle) && log.record(frame) && log.entries().size() == 2);
  CHECK(!log.record(tool, event, &held));
  CHECK(log.record(Reload{Commit::applied, 4, 4, 0, 0}));
  CHECK(log.record(a, event, &held) && log.entries().size() == 5);
  CHECK(change<Dispatch>(log, a, idle, held));

  // Same numeric id, different capture namespace. B still owns its element.
  auto captured_view = held;
  captured_view.pointer_capture_owner = PointerCaptureOwner::view({7});
  CHECK(log.record(a, event, &captured_view) && change<Dispatch>(log, a, held, captured_view));
  frame.input = idle;
  ++frame.key.present_sequence;
  CHECK(log.record(frame) && change<Presented>(log, b, held, idle));
  frame.key.window = a;
  frame.input = captured_view;
  frame.input.pointer_position.x = 45;
  frame.input.hovered_element_id = ElementId{9};
  CHECK(log.record(frame) && log.entries().size() == 10);
  CHECK(std::holds_alternative<Presented>(log.entries().front().detail));
  auto state = captured_view;
  state.focused = false;
  CHECK(log.record(a, event, &state) && change<Dispatch>(log, a, captured_view, state));
  auto previous = state;
  state.keyboard_focus_owner = ViewId{11};
  CHECK(log.record(a, event, &state) && change<Dispatch>(log, a, previous, state));
  previous = state;
  state.keyboard_focus_element_owner.reset();
  CHECK(log.record(a, event, &state) && change<Dispatch>(log, a, previous, state));
  return true;
}

bool discontinuities() {
  Timeline log;
  log.open(a, b);
  const auto& rows = log.entries();
  const EventDispatchRecord event{};
  const ViewInputState idle{}, active{.focused = true};
  CHECK(log.record(a, event, &idle) && log.record(b, event, &idle));
  CHECK(log.record(a, event) && log.record(a, event, &active) && rows.size() == 4);
  CHECK(log.record(b, event, &active) && change<Dispatch>(log, b, idle, active));
  log.pause();
  CHECK(!log.record(a, event, &idle) && rows.size() == 6);
  log.pause();
  CHECK(log.record(a, event, &idle) && log.record(b, event, &idle) && rows.size() == 8);
  log.scroll(1);
  CHECK(log.paused() && !log.record(b, event, &active) && rows.size() == 8);
  log.pause();
  CHECK(log.record(a, event, &active) && log.record(b, event, &active) && rows.size() == 10);
  log.close();
  log.open(a, b);
  CHECK(log.record(a, event, &idle) && log.record(b, event, &idle) && rows.size() == 2);
  for (std::size_t i = 0; i < Timeline::capacity; ++i) {
    const auto& before = i % 2 ? active : idle;
    const auto& after = i % 2 ? idle : active;
    CHECK(log.record(a, event, &after) && change<Dispatch>(log, a, before, after));
  }
  CHECK(rows.size() == Timeline::capacity && rows.front().sequence == 2 + 2 * Timeline::capacity);
  for (std::size_t i = 0; i < rows.size(); i += 2) {
    const auto* entry = std::get_if<InputChange>(&rows[i].detail);
    CHECK(entry && entry->observed_at == rows[i + 1].sequence);
    CHECK(std::holds_alternative<Dispatch>(rows[i + 1].detail));
  }
  return true;
}
} // namespace

int main() {
  if (!transitions()) return 1;
  return discontinuities() ? 0 : 2;
}
