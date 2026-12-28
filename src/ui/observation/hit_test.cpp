#include "cgpui/ui/observation/observer.hpp"

#include "../runtime_window_lifetime_internal.hpp"
#include "cgpui/ui/element_tree.hpp"
#include "cgpui/ui/static_element_tree.hpp"

namespace cgpui {

std::optional<ElementId> FrameObserver::hit_test(
    WindowRuntime& runtime, FrameKey frame, Point point) const {
  const auto sample = latest(frame.window);
  if (!sample || sample->key != frame || !observes(runtime) ||
      !contains(Rect{{}, sample->viewport}, point)) return {};
  const WindowRuntime::RuntimeWindowCallbackScope scope(runtime);
  const auto* record = runtime.window_runtime_record(frame.window);
  if (!record || !record->active) return {};
  ElementId hit{};
  if (frame.window == runtime.root_window_runtime_id()) {
    hit = runtime.hit_test_target_for_event(PointerMoved{point}).value_or(ElementId{});
  } else if (const auto* tree = runtime.static_tree_for_record(*record)) {
    hit = tree->hit_test(point);
  } else if (const auto* tree = runtime.element_tree_for_record(*record)) {
    hit = tree->hit_test_root(point);
  }
  // A custom hit-test may itself invalidate the window.
  if (!hit.value || latest(frame.window) != sample) return {};
  return hit;
}

} // namespace cgpui
