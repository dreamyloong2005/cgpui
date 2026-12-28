#include "../../examples/component_lab/progress.hpp"
#include "../../examples/inspector/live_progress.hpp"
#include "cgpui/devtools/selection.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace {
using namespace cgpui;
using inspector::Commit;

class Host final : public View {
 public:
  WindowRuntime* runtime = nullptr;
  AnyElement render(ViewContext& cx) override {
    runtime = &cx.runtime;
    return {};
  }
  void paint(PaintList&, Size) override {}
};

bool hint(TestAppWindow& window) {
  PaintList paint;
  window.root_view_as<lab::Progress>()->paint(paint, {400, 240});
  for (const auto& c : paint.commands()) {
    if (c.kind == PaintCommandKind::text && c.text.content == "Drag or use Left / Right") return true;
  }
  return false;
}

void click(TestAppWindow& window, float x) {
  window.dispatch_pointer_button(MouseButton::left, true, {x, 160});
  window.dispatch_pointer_button(MouseButton::left, false, {x, 160});
  window.draw_frame();
}
} // namespace

int main() {
  TestApp app;
  auto host = app.open_window({}, std::make_unique<Host>());
  host.draw_frame();
  auto& runtime = *host.root_view_as<Host>()->runtime;
  FrameObserver observer(runtime);
  auto first = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto other = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  inspector::LiveProgress preview(runtime.app_theme());
  auto apply = [&](std::uint64_t rev, std::string_view json) {
    return preview.apply(runtime, observer, {rev, devtools::parse_live_config(json, preview.schema())});
  };
  first.draw_frame();
  other.draw_frame();
  click(first, 250);
  click(other, 150);
  const auto a = observer.latest(first), b = observer.latest(other);
  auto hits_slider = [&](const FrameSample& frame, float x) {
    return devtools::pick(frame, {x, 160}, observer, runtime).exact == NodeHandle{frame.key, 2};
  };
  if (!a || !b || !hint(first) || !hits_slider(*a, 110)) return 1;
  const auto edited = R"({"schema":1,"scene":"progress",
    "layout":{"demo/slider":{"width":128,"action":"fine-adjust"},"demo/hint":{"visible":false}}})";
  if (apply(1, edited) != Commit::applied) return 2;
  const auto left = observer.latest(first), right = observer.latest(other);
  auto kept = [](const FrameSample& frame, const FrameSample& before, std::string_view value) {
    const auto& slider = frame.nodes.at(2);
    return frame.resource_revision == 1 && slider.key == "demo/slider" && slider.focused &&
           slider.element_id == before.nodes.at(2).element_id && slider.value == value &&
           slider.bounds->origin.x == 136 && slider.bounds->size.width == 128 &&
           frame.nodes.at(1).bounds->size.width == 100;
  };
  if (!left || !right || !kept(*left, *a, "75%") || !kept(*right, *b, "25%")) return 3;
  if (hint(first) || hint(other)) return 10;
  if (hits_slider(*left, 110) || !hits_slider(*left, 140) ||
      devtools::pick(*a, {140, 160}, observer, runtime).exact) return 11;
  if (apply(2, edited) != Commit::unchanged ||
      apply(3, R"({"schema":1,"scene":"progress","theme":{"spacing":{"demo.gap":2}},
               "layout":{"demo/hint":{"visible":true},"demo/slider":{"action":"other"}}})") != Commit::rejected ||
      !preview.error() || preview.revision() != 1 || observer.latest(first) != left ||
      observer.latest(other) != right || hint(first)) return 4;
  first.dispatch_keystroke(KeyboardKey{.key_code = 37});
  other.dispatch_keystroke(KeyboardKey{.key_code = 39});
  click(first, 110); // Removed from the actual pointer target too.
  if (first.root_view_as<lab::Progress>()->percent() != 70 ||
      other.root_view_as<lab::Progress>()->percent() != 30) return 5;
  click(first, 168);
  if (first.root_view_as<lab::Progress>()->percent() != 25) return 6;
  other.simulate_resize({150, 240}, {1});
  other.draw_frame();
  if (observer.latest(other)->nodes.at(2).bounds->size.width != 102) return 7;
  if (apply(4, R"({"schema":1,"scene":"progress"})") != Commit::applied || preview.error() ||
      !hint(first) || !hint(other) || observer.latest(first)->nodes.at(2).bounds->size.width != 200 ||
      !hits_slider(*observer.latest(first), 110)) return 8;
  first.dispatch_keystroke(KeyboardKey{.key_code = 39});
  return first.root_view_as<lab::Progress>()->percent() == 75 &&
         other.root_view_as<lab::Progress>()->percent() == 30 ? 0 : 9;
}
