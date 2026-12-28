#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

namespace {
using namespace cgpui;

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

class CountedRow final : public FlexElement {
 public:
  explicit CountedRow(int& count)
      : FlexElement(FlexStyle{.justify_content = FlexAlign::space_between, .column_gap = 4}), count_(count) {
    set_key(ElementKey{"probed"});
    append_child(div().size(20, 10).build());
    append_child(div().size(30, 10).build());
  }
  LayoutOutput layout(LayoutInput input) const override {
    ++count_;
    return FlexElement::layout(input);
  }
 private:
  int& count_;
};

// A host first probes a compact arrangement, then puts the second item
// back in flow. The probe fits even when the final row exceeds the limit.
class Remeasure final : public StyledElement {
 public:
  Remeasure(int& calls, float width)
      : StyledElement(Style{}, std::make_unique<CountedRow>(calls)), width_(width) {}
  LayoutOutput layout(LayoutInput input) const override {
    const auto& row = static_cast<const CountedRow&>(*child());
    row.children()[1]->set_position(Position::absolute);
    input.constraints = {{60, 40}, {60, 40}};
    (void)row.layout(input);
    row.children()[1]->set_position(Position::relative);
    input.constraints = {{width_, 40}, {width_, 40}};
    const auto size = row.layout(input).size;
    row.place_layout({{13, 17}, size});
    set_layout_bounds({.size = {width_ + 13, 57}});
    return {.size = {width_ + 13, 57}};
  }
 private:
  float width_;
};

class Scene final : public View {
 public:
  int calls = 0;
  float width = 180;
  AnyElement render(ViewContext&) override { return std::make_unique<Remeasure>(calls, width); }
  void paint(PaintList&, Size) override {}
};

void verify(const FrameSample& frame, float width) {
  check(frame.flexes.size() == 1 && !frame.flex_samples_incomplete, "duplicate or missing final row");
  const auto& row = frame.flexes.front();
  check(row.node == 1 && frame.nodes[1].key == "probed" && !frame.nodes[1].element_id &&
        frame.nodes[1].source == NodeSource::owned_child, "owned row lost identity");
  check(row.content.origin.x == 13 && row.content.origin.y == 17 && row.content.size.width == width &&
        row.content.size.height == 40 && row.lines.size() == 1, "probe or unplaced content published");
  const auto& line = row.lines.front();
  check(line.bounds.origin.x == 13 && line.bounds.origin.y == 17 && line.bounds.size.width == width &&
        line.bounds.size.height == 40 && line.items.size() == 2, "wrong line extent");
  check(row.gap == 4 && line.free_space == width - 54 && line.spacing == width - 50 &&
        line.items[0].bounds.origin.x == 13 && line.items[1].bounds.origin.x == 13 + width - 30 &&
        line.items[1].bounds.origin.y == 17, "distributed gap or final item origin");
}

void remeasure() {
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(300, 150), std::make_unique<Scene>());
  auto& scene = *window.root_view_as<Scene>();
  scene.calls = 0;
  window.draw_frame();
  const int baseline = scene.calls;
  check(baseline >= 2 && !ObservationLimits{}.max_flex_items, "expected repeated layout and opt-in tracing");
  for (std::size_t budget : {0, 1, 2}) {
    FrameObserver observer(app, {.max_flex_items = budget});
    scene.calls = 0;
    window.draw_frame();
    const auto frame = observer.latest(window);
    check(frame && frame->nodes.size() == 4 && scene.calls == baseline, "observer changed layout or lost nodes");
    if (budget < 2) {
      check(frame->flexes.empty() && frame->flex_samples_incomplete == (budget != 0),
            "disabled trace or stale one-item probe escaped");
      continue;
    }
    verify(*frame, 180);
    scene.width = 220;
    scene.calls = 0;
    window.draw_frame();
    const auto next = observer.latest(window);
    check(next && !observer.resolve({frame->key, 1}) && scene.calls == baseline, "stale handle or extra layout");
    verify(*next, 220);
    verify(*frame, 180);
  }
}

class Siblings final : public View {
 public:
  AnyElement render(ViewContext&) override {
    auto parent = std::make_unique<FlexElement>(FlexDirection::row);
    parent->append_child(div().css_flex({.wrap = FlexWrap::wrap, .row_gap = 3}).w(100)
        .child(div().size(120, 10).flex_shrink(0))
        // Measuring the strut lays out this nested row, but it must not
        // consume the last item's quota or appear as a placed container.
        .child(div().css_flex().w(30).flex_item({.collapsed = true})
            .child(div().size(10, 20))).build());
    parent->append_child(div().css_flex().size(50, 30).child(div().size(20, 10)).build());
    return parent;
  }
  void paint(PaintList&, Size) override {}
};

void siblings(std::size_t budget) {
  TestApp app;
  FrameObserver observer(app, {.max_flex_items = budget});
  auto window = app.open_window(WindowOptions{}.size(250, 100), std::make_unique<Siblings>());
  window.draw_frame();
  const auto frame = observer.latest(window);
  check(frame && frame->nodes.size() == 7 && frame->flexes.size() == budget &&
        frame->flex_samples_incomplete == (budget == 1), "legacy row counted or budget not shared");
  const auto& row = frame->flexes.front();
  check(row.node == 1 && row.lines.size() == 2 && row.lines[0].items.size() == 1 &&
        row.lines[0].free_space == -20 && row.lines[0].items[0].bounds.size.width == 120,
        "lost overflow or charged collapsed item");
  const auto& strut = row.lines[1];
  check(strut.items.empty() && strut.bounds.origin.y == 13 && strut.bounds.size.height == 20 &&
        strut.free_space == 100, "empty line lost its collapsed strut");
  if (budget == 2)
    check(frame->flexes.back().node == 5 && frame->flexes.back().content.origin.x == 100, "sibling origin");
}

class Baseline final : public View {
 public:
  AnyElement render(ViewContext&) override {
    return div().css_flex({.align_items = FlexAlign::baseline}).w(100)
        .child(div().css_flex().size(30, 40).child(div().size(10, 10)))
        .child(div().size(10, 20)).build();
  }
  void paint(PaintList&, Size) override {}
};

void reused_baseline() {
  TestApp app;
  FrameObserver observer(app, {.max_flex_items = 3});
  auto window = app.open_window(WindowOptions{}.size(200, 100), std::make_unique<Baseline>());
  window.draw_frame();
  const auto frame = observer.latest(window);
  check(frame && !frame->flex_samples_incomplete && frame->flexes.size() == 2,
        "lost the fixed baseline layout reused at placement");
  const auto& child = frame->flexes.back();
  check(child.node == 1 && child.content.origin.y == 10 &&
        child.lines.at(0).items.at(0).bounds.origin.y == 10, "reused baseline has stale origin");
}
} // namespace

int main() {
  remeasure();
  siblings(1);
  siblings(2);
  reused_baseline();
}
