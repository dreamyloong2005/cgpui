#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

namespace {
using namespace cgpui;

AnyElement branch(const char* name) {
  auto child = grid().key(name).grid_template({.columns = {GridTrack::px(20)}, .rows = {GridTrack::px(15)}});
  return div().css_flex().size(40, 20).child(std::move(child)).build();
}

// The first layout of the row and a separate sibling exactly fill both
// budgets. The final pass replaces one whole branch, not the sibling.
class Replace final : public VerticalStackElement {
 public:
  Replace() {
    auto row = std::make_unique<FlexElement>(FlexStyle{});
    row->append_child(branch("old"));
    row->append_child(branch("final"));
    append_child(std::move(row));
    append_child(branch("sibling"));
  }

  LayoutOutput layout(LayoutInput input) const override {
    const auto& row = static_cast<const FlexElement&>(*children()[0]);
    const auto& sibling = *children()[1];
    input.constraints = {{80, 20}, {80, 20}};
    row.children()[0]->set_flex_item({});
    row.children()[1]->set_flex_item({.collapsed = true});
    (void)row.layout(input);
    const auto other = sibling.layout(input);
    sibling.place_layout({{0, 30}, other.size});
    row.children()[0]->set_flex_item({.collapsed = true});
    row.children()[1]->set_flex_item({});
    input.constraints = {{120, 20}, {120, 20}};
    const auto final = row.layout(input);
    row.place_layout({{5, 3}, final.size});
    set_layout_bounds({.size = {125, 50}});
    return {.size = {125, 50}};
  }
};

class Scene final : public View {
 public:
  AnyElement render(ViewContext&) override { return std::make_unique<Replace>(); }
  void paint(PaintList&, Size) override {}
};

class Positioned final : public View {
 public:
  explicit Positioned(Position position) : position_(position) {}
  AnyElement render(ViewContext&) override {
    auto row = std::make_unique<FlexElement>(FlexStyle{});
    for (bool hidden : {true, false}) {
      auto item = branch(hidden ? "hidden" : "visible");
      item->set_position(position_);
      item->set_flex_item({.collapsed = hidden});
      row->append_child(std::move(item));
    }
    return row;
  }
  void paint(PaintList&, Size) override {}
 private:
  Position position_;
};

void verify_positioned(Position position) {
  TestApp app;
  FrameObserver observer(app, {.max_grid_tracks = 2, .max_flex_items = 1});
  auto window = app.open_window(WindowOptions{}.size(200, 100), std::make_unique<Positioned>(position));
  window.draw_frame();
  const auto frame = observer.latest(window);
  if (!frame || frame->nodes.size() != 5 || frame->grid_samples_incomplete || frame->flex_samples_incomplete ||
      frame->grids.size() != 1 || frame->flexes.size() != 2 || frame->flexes[0].node != 0 ||
      frame->flexes[1].node != 3 || frame->nodes.at(frame->grids[0].node).key != "visible")
    throw std::runtime_error("collapsed positioned item took the visible subtree's placement budget");
}

// When only Flex is enabled, a Grid still owns the interval between
// its two children. The later child gives its slot to the earlier one.
class Exchange final : public StyledElement {
 public:
  Exchange() : StyledElement(Style{}, grid().grid_cols({GridTrack::px(60), GridTrack::px(60)})
      .grid_rows({GridTrack::px(40)}).child(branch("first")).child(branch("second")).build()) {}

  LayoutOutput layout(LayoutInput input) const override {
    const auto& parent = dynamic_cast<const GridElement&>(*child());
    const auto select = [&](std::size_t visible) {
      for (std::size_t i = 0; i < 2; ++i) {
        const auto& item = dynamic_cast<const FlexElement&>(*parent.children()[i]);
        item.children()[0]->set_flex_item({.collapsed = i != visible});
      }
      return parent.layout(input);
    };
    (void)select(1);
    const auto out = select(0);
    parent.place_layout({{}, out.size});
    set_layout_bounds({{}, out.size});
    return out;
  }
};

class ExchangeScene final : public View {
 public:
  AnyElement render(ViewContext&) override { return std::make_unique<Exchange>(); }
  void paint(PaintList&, Size) override {}
};

void verify_flex_only() {
  TestApp app;
  FrameObserver observer(app, {.max_flex_items = 1});
  auto window = app.open_window(WindowOptions{}.size(120, 40), std::make_unique<ExchangeScene>());
  window.draw_frame();
  const auto frame = observer.latest(window);
  if (!frame || !frame->grids.empty() || frame->grid_samples_incomplete || frame->flex_samples_incomplete ||
      frame->flexes.size() != 2 || frame->flexes[0].lines.at(0).items.size() != 1 ||
      !frame->flexes[1].lines.at(0).items.empty())
    throw std::runtime_error("Grid did not release child quota for a Flex-only observer");
}

void verify(std::size_t tracks, std::size_t items) {
  TestApp app;
  FrameObserver observer(app, {.max_grid_tracks = tracks, .max_flex_items = items});
  auto window = app.open_window(WindowOptions{}.size(200, 100), std::make_unique<Scene>());
  window.draw_frame();
  const auto frame = observer.latest(window);
  if (!frame || frame->nodes.size() != 8 || frame->grid_samples_incomplete || frame->flex_samples_incomplete ||
      frame->grids.size() != tracks / 2 || frame->flexes.size() != items)
    throw std::runtime_error("discarded branch consumed the final placement budget");
  if (items && (frame->flexes[0].node != 1 || frame->flexes[0].content.size.width != 120 ||
                frame->flexes[1].node != 4 || frame->flexes[1].content.origin.x != 5 ||
                frame->flexes[2].node != 6 || frame->flexes[2].content.origin.y != 30))
    throw std::runtime_error("stale nested flex or unrelated sibling discarded");
  if (tracks && (frame->nodes.at(frame->grids[0].node).key != "final" ||
                 frame->nodes.at(frame->grids[1].node).key != "sibling"))
    throw std::runtime_error("collapsed Grid observed instead of placed Grid");
}
} // namespace

int main() {
  verify(4, 3);
  verify(4, 0);
  verify(0, 3);
  verify_positioned(Position::absolute);
  verify_positioned(Position::fixed);
  verify_flex_only();
}
