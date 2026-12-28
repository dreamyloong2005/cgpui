#include "preview_host.hpp"
#include "preview_controls.hpp"
#include "../component_lab/progress.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace inspector {
namespace {
using namespace cgpui;

lab::Progress* scene(WindowRuntime& runtime, WindowRuntimeId id) {
  const auto* record = runtime.window_runtime_record(id);
  return record && record->active ? dynamic_cast<lab::Progress*>(runtime.find_view(record->root_view_id)) : nullptr;
}

bool matches(WindowRuntime& runtime, const FrameSample& frame, const lab::Progress& view, ProgressSeed state) {
  if (frame.resource_revision || progress_percent(frame) != state.percent || view.percent() != state.percent)
    return false;
  const auto controls = progress_controls(frame);
  if (!controls || controls->container || !controls->slider || controls->slider->focused != state.slider) return false;
  const auto id = frame.key.window;
  const auto input = id == runtime.root_window_runtime_id() ? runtime.input_state()
                                                           : runtime.window_runtime_record(id)->input;
  if (input.pointer_captured || input.pointer_down_element_id || input.dragging) return false;
  return state.slider ? input.keyboard_focus_element_owner == controls->slider->element_id
                      : !input.keyboard_focus_element_owner;
}
} // namespace

Reply PreviewHost::handoff() {
  if (!transfer_.enabled || request_.window != a_.value) return finish("denied");
  auto* left = scene(runtime_, a_);
  auto* right = scene(runtime_, b_);
  const std::string_view command = request_.argument;
  auto pause = [&](bool value) {
    if (left) left->pause_input(value);
    if (right) right->pause_input(value);
    transfer_.paused = value;
    transfer_.mark.reset();
  };
  // An activation failure must not strand the old scene read-only, even if
  // it was minimized and no longer has a current presentation.
  if (command == "resume" && !transfer_.staged && transfer_.paused) {
    if (transfer_.held_generation != request_.generation) return finish("stale");
    pause(false);
    return finish("ok");
  }
  if (!left || !right) return finish("missing");
  const auto a = observer_.latest(a_), b = observer_.latest(b_);
  if (!a || !b || a->key.generation != request_.generation || live_.revision()) return finish("stale");
  auto valid = [&](const PreviewSeed& seed) {
    return seed.schema == (expected_seed_ ? expected_seed_->schema : 1) &&
           matches(runtime_, *a, *left, seed.a) && matches(runtime_, *b, *right, seed.b);
  };
  if (transfer_.staged) {
    if (command != "activate" || !expected_seed_ || !restored()) return finish("denied");
    if (!valid(*expected_seed_)) return finish("stale");
    transfer_.staged = false;
    pause(false);
    return finish("ok");
  }
  if (transfer_.paused) return finish("busy");
  if (command.starts_with("mark ")) {
    transfer_.mark.reset();
    const auto state = parse_preview_seed(command.substr(5));
    if (!state) return finish("schema");
    if (!valid(*state)) return finish("stale");
    transfer_.mark = PreviewHandoff::Mark{*state, a->key.generation, b->key.generation,
                                         left->edit_revision(), right->edit_revision()};
    return finish("ok");
  }
  if (command != "hold") return finish("argument");
  // Compare both published frames AND current models, then gate edits in
  // this same UI callback. No redraw, native call or event pump in between.
  const auto mark = transfer_.mark;
  transfer_.mark.reset();
  if (!mark || mark->generation_a != a->key.generation || mark->generation_b != b->key.generation ||
      mark->edits_a != left->edit_revision() || mark->edits_b != right->edit_revision() ||
      !valid(mark->state)) return finish("stale");
  transfer_.held_generation = request_.generation;
  pause(true);
  return finish("ok");
}

} // namespace inspector
