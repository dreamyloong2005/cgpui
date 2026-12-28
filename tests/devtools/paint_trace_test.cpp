#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "../../src/ui/observation/paint_trace_internal.hpp"
#include "../renderer-neutral/effect_fixture.hpp"

namespace {
using namespace cgpui;

bool command_boxes() {
  PaintList list;
  detail::PaintTrace::enable(list, 10);
  const auto box = [](float x) { return Rect{{x, 15}, {80, 24}}; };
  list.fill_rect(box(1), {});
  list.fill_rounded_rect(box(2), {}, {});
  list.draw_box_shadow(box(3), {});
  list.draw_backdrop_blur(box(4), {}, 3);
  list.fill_text(box(5), {}, "label");
  list.fill_text_selection(box(6), {}, {});
  list.fill_text_caret(box(7), {}, 0);
  list.draw_image(box(8), {.id = {7}});
  // Inspect two distinct effect draws without submitting a fixture to a renderer.
  auto program = EffectProgram::load(effect_test::package()).value();
  const std::weak_ptr<const EffectProgram> weak = program;
  list.draw_effect(box(9), program, {}, {});
  list.draw_effect(box(10), program, {}, {});
  FrameObserver::mark_paint(list, {1}, 0, PaintOrigin::scene);
  FrameSample frame{};
  detail::PaintTrace::finish(list, frame);
  program.reset();
  list.clear();
  if (!weak.expired() || frame.paint_samples_incomplete || frame.paint_samples.size() != 10) return false;
  for (std::size_t i = 0; i < frame.paint_samples.size(); ++i) {
    const auto& draw = frame.paint_samples[i];
    if (draw.index != i || draw.local_bounds.origin.x != float(i + 1) ||
        draw.local_bounds.size.width != 80 || (i >= 8 && draw.kind != PaintCommandKind::effect)) return false;
  }
  return true;
}

class Marked final : public View {
 public:
  ElementId owner;
  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder tree(cx);
    tree.add(tree.root(), WidgetNode{.bounds = {{0, 0}, {80, 80}}}, true, &owner);
    tree.install(cx);
    return {};
  }
  void paint(PaintList& list, Size size) override {
    list.fill_rect({{}, size}, {0, 0, 0, 1});
    list.push_clip({{8, 9}, {40, 40}});
    list.push_metadata({.opacity = .6f, .transform = {.translate_x = 7}});
    const auto first = list.commands().size();
    list.fill_rect({{2, 3}, {30, 10}}, {1, 0, 0, 1});
    list.fill_rounded_rect({{5, 6}, {18, 12}}, {0, 1, 0, 1}, {});
    FrameObserver::mark_paint(list, owner, first, PaintOrigin::window_theme);
    list.pop_metadata();
    list.pop_clip();
  }
};
} // namespace

int main() {
  if (!command_boxes()) return 6;
  TestApp app;
  auto w = app.open_window({}, std::make_unique<Marked>());
  {
    FrameObserver observer(app);
    w.draw_frame();
    auto f = observer.latest(w);
    if (!f || !f->paint_samples.empty() || f->paint_samples_incomplete) return 1;
  }
  std::shared_ptr<const FrameSample> retained;
  {
    FrameObserver observer(app, {.max_paint_commands = 1});
    w.draw_frame();
    retained = observer.latest(w);
    if (!retained || retained->paint_samples.size() != 1 || !retained->paint_samples_incomplete)
      return 2;
  }
  FrameObserver observer(app, {.max_paint_commands = 2});
  w.draw_frame();
  auto f = observer.latest(w);
  if (!f || f->paint_samples.size() != 2 || f->paint_samples_incomplete ||
      f->paint_samples.back().index != 2 || f->nodes.size() != 2) return 3;
  const auto& sample = retained->paint_samples.front();
  const auto& second = f->paint_samples.back();
  if (sample.local_bounds.origin.x != 2 || sample.local_bounds.origin.y != 3 ||
      sample.local_bounds.size.width != 30 || sample.local_bounds.size.height != 10 ||
      second.kind != PaintCommandKind::rounded_rect || second.local_bounds.origin.x != 5 ||
      second.local_bounds.size.width != 18) return 5;
  return sample.index == 1 && sample.owner == retained->nodes[1].element_id &&
         sample.origin == PaintOrigin::window_theme && sample.kind == PaintCommandKind::solid_rect &&
         sample.clip && sample.clip->origin.x == 8 && sample.metadata.opacity == .6f &&
         sample.metadata.transform.translate_x == 7 ? 0 : 4;
}
