#include "../../examples/inspector/live_progress.hpp"
#include "../renderer-neutral/effect_fixture.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace {
using namespace cgpui;
using namespace cgpui::devtools;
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

bool painted(TestAppWindow& window, Color background, Color fill) {
  PaintList list;
  window.root_view_as<lab::Progress>()->paint(list, {400, 240});
  auto same = [](Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; };
  bool surface = false;
  for (const auto& command : list.commands()) {
    if (command.kind != PaintCommandKind::solid_rect) continue;
    const auto& rect = command.solid_rect;
    if (rect.rect.size.width == 400) surface = same(rect.color, background);
    if (rect.rect.size.width == 75 && rect.rect.size.height == 20) return surface && same(rect.color, fill);
  }
  return false;
}
} // namespace

int main() {
  TestApp app;
  auto host = app.open_window({}, std::make_unique<Host>());
  host.draw_frame();
  auto& runtime = *host.root_view_as<Host>()->runtime;
  FrameObserver observer(runtime);
  auto first = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto second = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  constexpr Color black{0, 0, 0, 1}, white{1, 1, 1, 1}, red{1, 0, 0, 1}, green{0, 1, 0, 1};
  runtime.set_app_theme(Theme{}.set_color(theme_token("demo.surface"), black)
                              .set_spacing(theme_token("demo.gap"), 8));
  runtime.set_window_theme(second.runtime_id(), Theme{}.set_color(theme_token("demo.surface"), white)
                                                       .set_spacing(theme_token("demo.gap"), 4));
  inspector::LiveProgress preview(runtime.app_theme());
  for (auto* window : {&first, &second}) {
    window->dispatch_pointer_button(MouseButton::left, true, {150, 155});
    window->dispatch_pointer_button(MouseButton::left, false, {150, 155});
    window->dispatch_keystroke(KeyboardKey{.key_code = 39});
    window->draw_frame();
    if (!painted(*window, window == &first ? black : white, green)) return 1;
  }
  const auto before = observer.latest(first);
  auto apply = [&](std::uint64_t rev, std::string_view json) {
    return preview.apply(runtime, observer, {rev, parse_live_config(json, preview.schema())});
  };
  const auto edited = R"({"schema":1,"scene":"progress",
    "theme":{"colors":{"demo.surface":"#00ff00"},"spacing":{"demo.gap":20}},
    "parameters":{"fill":"#ff0000"}})";
  if (apply(2, edited) != Commit::applied || preview.revision() != 2) return 2;
  const auto changed = observer.latest(first);
  const auto other = observer.latest(second);
  if (!before || !changed || !other || before->resource_revision != 0 ||
      changed->resource_revision != 2 || other->resource_revision != 2 ||
      !painted(first, green, red) || !painted(second, white, red)) return 3;
  const auto& slider = changed->nodes.at(2);
  if (slider.key != "demo/slider" || !slider.focused || slider.value != "75%" ||
      slider.element_id != before->nodes.at(2).element_id ||
      slider.bounds->origin.y != 158 || other->nodes.at(2).bounds->origin.y != 142 ||
      changed->nodes.at(1).bounds->size.width != 100) return 4;
  if (apply(1, "{") != Commit::stale || preview.error() ||
      apply(3, R"({"schema":1,"scene":"progress","theme":{"spacing":{"demo.gap":1}},
                    "parameters":{"fill":"invalid"}})") != Commit::rejected ||
      !preview.error() || preview.revision() != 2 || !painted(first, green, red)) return 5;
  if (apply(2, edited) != Commit::stale || !preview.error() ||
      apply(4, std::string("  ") + edited) != Commit::unchanged || preview.error() ||
      observer.latest(first) != changed || observer.latest(second) != other) return 6;
  (void)second.dispatch_platform_event(WindowCloseRequested{});
  if (apply(5, R"({"schema":1,"scene":"progress"})") != Commit::applied ||
      !painted(first, black, green) || second.active() || observer.latest(second)) return 7;
  const auto reset = observer.latest(first);
  if (reset->resource_revision != 5 || reset->nodes.at(2).bounds->origin.y != 146 ||
      !reset->nodes.at(2).focused || reset->nodes.at(2).value != "75%") return 8;
  // The TestApp renderer has no effect pipeline. A rejected candidate must
  // not partially install its theme, colors, revision or view handle.
  const auto program = EffectProgram::load(effect_test::package());
  if (!program || preview.apply(runtime, observer, {6, parse_live_config(edited, preview.schema())},
                                 *program) != Commit::rejected ||
      !preview.error() || preview.revision() != 5 || preview.effect() ||
      observer.latest(first) != reset || !painted(first, black, green)) return 10;
  return changed->resource_revision == 2 && changed->nodes.at(2).bounds->origin.y == 158 ? 0 : 9;
}
