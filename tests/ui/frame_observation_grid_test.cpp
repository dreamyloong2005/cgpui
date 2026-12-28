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

class Counted final : public Element {
 public:
  explicit Counted(int& count) : count_(count) {}
  LayoutOutput layout(LayoutInput input) const override {
    ++count_;
    return Element::layout(input);
  }
 private:
  int& count_;
};

// Simulate an ancestor probing its child before the final allocation. Only
// the second result is placed, and its origin is unknown during both passes.
class Remeasure final : public StyledElement {
 public:
  Remeasure(AnyElement inner, float width) : StyledElement(Style{}, std::move(inner)), width_(width) {}
  LayoutOutput layout(LayoutInput input) const override {
    input.constraints = {.max_size = {120, 40}};
    (void)child()->layout(input);
    input.constraints.max_size.width = width_;
    const auto size = child()->layout(input).size;
    child()->place_layout({{13, 17}, size});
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
  AnyElement render(ViewContext&) override {
    auto inner = grid().grid_template({
        .columns = {GridTrack::px(24), GridTrack::px(36)}, .rows = {GridTrack::px(40)},
        .column_names = {{"left"}, {"middle"}, {"right"}}, .column_gap = 6,
        .justify_content = GridDistribution::space_between})
        .w_pct(100).h(40).child(std::make_unique<Counted>(calls)).build();
    inner->set_key(ElementKey{"probed"});
    return std::make_unique<Remeasure>(std::move(inner), width);
  }
  void paint(PaintList&, Size) override {}
};

void verify(const FrameSample& frame, float width) {
  check(frame.nodes.size() == 3 && frame.grids.size() == 1 && !frame.grid_samples_incomplete,
        "probe did not collapse to one final grid");
  const auto& grid = frame.grids.front();
  check(grid.node == 1 && frame.nodes[1].key == "probed" && !frame.nodes[1].element_id &&
        frame.nodes[1].source == NodeSource::owned_child, "owned grid lost sample identity");
  check(grid.content.origin.x == 13 && grid.content.origin.y == 17 &&
        grid.content.size.width == width && grid.content.size.height == 40, "stale grid position");
  const auto& axis = grid.columns;
  check(axis.horizontal && !axis.reversed && !axis.inherited && !axis.stacking &&
        axis.explicit_start == 0 && axis.explicit_count == 2 && axis.tracks.size() == 2 &&
        axis.names == GridLineNames{{"left"}, {"middle"}, {"right"}}, "axis metadata");
  const auto& a = axis.tracks[0];
  const auto& b = axis.tracks[1];
  check(!a.collapsed && a.bounds.origin.x == 13 && a.bounds.origin.y == 17 &&
        a.bounds.size.width == 24 && a.bounds.size.height == 40 &&
        b.bounds.origin.x == 13 + width - 36 && b.bounds.size.width == 36, "misplaced tracks");
  check(axis.gap == 6 && a.separation_after == width - 60 && b.separation_after == 0,
        "resolved gap is distinct from distributed separation");
}
} // namespace

int main() {
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(300, 150), std::make_unique<Scene>());
  auto& scene = *window.root_view_as<Scene>();
  scene.calls = 0;
  window.draw_frame();
  const int baseline = scene.calls;
  check(baseline >= 2, "expected repeated layout");
  for (std::size_t budget : {0, 2, 3}) {
    FrameObserver observer(app, ObservationLimits{.max_grid_tracks = budget});
    scene.calls = 0;
    window.draw_frame();
    const auto frame = observer.latest(window);
    check(frame && frame->nodes.size() == 3 && scene.calls == baseline, "observer changed layout or lost nodes");
    if (budget < 3) {
      check(frame->grids.empty() && frame->grid_samples_incomplete == (budget != 0),
            "disabled collection or partial grid escaped");
      continue;
    }
    verify(*frame, 180);
    scene.width = 220;
    scene.calls = 0;
    window.draw_frame();
    const auto next = observer.latest(window);
    check(next && !observer.resolve({frame->key, 1}) && scene.calls == baseline, "old grid remained current");
    verify(*next, 220);
    verify(*frame, 180);
  }
}
