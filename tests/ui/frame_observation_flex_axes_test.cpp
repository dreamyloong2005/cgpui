#include "runtime_frame_readiness_test_support.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
using namespace cgpui;

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

bool box(Rect r, float x, float y, float w, float h) {
  return r.origin.x == x && r.origin.y == y && r.size.width == w && r.size.height == h;
}

void placed(const FrameSample& frame, std::size_t node, const FlexItemSample& item,
            float x, float y, float w, float h) {
  const auto& bounds = frame.nodes.at(node).bounds;
  check(bounds && box(*bounds, x, y, w, h) && box(item.bounds, x, y, w, h),
        "item trace does not match final node placement");
}

class Wrapped final : public View {
 public:
  AnyElement render(ViewContext&) override {
    return div().css_flex({.direction = FlexFlow::row_reverse, .wrap = FlexWrap::wrap_reverse,
                           .justify_content = FlexAlign::space_between, .align_items = FlexAlign::flex_start,
                           .align_content = FlexAlign::flex_start, .row_gap = 6, .column_gap = 4})
        .size(72, 80).p(2).border_1()
        .child(div().size(30, 20).flex_order(2))
        .child(div().css_flex().size(26, 16).p(2).flex_order(-1).child(div().size(10, 8).flex_grow(1)))
        .child(div().size(30, 10).flex_order(-1))
        .child(div().absolute().size(12, 10).flex_order(-5)).build();
  }
  void paint(PaintList&, Size) override {}
};

void wrapped(const FrameSample& frame) {
  check(frame.nodes.size() == 6 && frame.flexes.size() == 2 && !frame.flex_samples_incomplete,
        "nested trace missing or out-of-flow item charged");
  const auto& root = frame.flexes.front();
  check(root.node == 0 && root.horizontal && root.main_reversed && root.cross_reversed &&
        box(root.content, 3, 3, 72, 80) && root.gap == 4 && root.line_gap == 6, "reversed axes or gaps");
  check(root.lines.size() == 2 && box(root.lines[0].bounds, 3, 63, 72, 20) &&
        box(root.lines[1].bounds, 3, 37, 72, 20), "bottom-up line geometry");
  const auto& first = root.lines[0];
  const auto& second = root.lines[1];
  check(first.items.size() == 2 && first.items[0].order == -1 && first.items[1].order == -1 &&
        second.items.size() == 1 && second.items[0].order == 2, "unstable visual order");
  check(first.free_space == 8 && first.spacing == 12 && second.free_space == 42 && second.spacing == 4,
        "justification must be resolved independently per line");
  placed(frame, 2, first.items[0], 45, 63, 30, 20);
  placed(frame, 4, first.items[1], 3, 73, 30, 10);
  placed(frame, 1, second.items[0], 45, 37, 30, 20);
  const auto& inner = frame.flexes.back();
  check(inner.node == 2 && frame.nodes[2].parent == 0 && box(inner.content, 47, 65, 26, 16) &&
        inner.lines.size() == 1 && box(inner.lines[0].bounds, 47, 65, 26, 16) &&
        inner.lines[0].free_space == 0 && inner.lines[0].items.size() == 1, "nested content and grow");
  placed(frame, 3, inner.lines[0].items[0], 47, 65, 26, 8);
}

class ReversedColumn final : public View {
 public:
  AnyElement render(ViewContext&) override {
    return div().css_flex({.direction = FlexFlow::column_reverse, .justify_content = FlexAlign::space_between,
                           .align_items = FlexAlign::flex_start, .row_gap = 4, .column_gap = 6, .rtl = true})
        .size(42, 90).p(2)
        .child(div().size(10, 20).mt(6).flex_item({.auto_margins = {.bottom = true}}))
        .child(div().size(12, 10).mb(10).flex_item({.auto_margins = {.top = true}})).build();
  }
  void paint(PaintList&, Size) override {}
};

void column_sample(const FrameSample& frame) {
  check(frame.flexes.size() == 1 && !frame.flex_samples_incomplete, "child trace count");
  const auto& column = frame.flexes.front();
  check(!column.horizontal && column.main_reversed && column.cross_reversed &&
        column.gap == 4 && column.line_gap == 6 && column.lines.size() == 1, "column RTL axes");
  const auto& line = column.lines.front();
  check(box(line.bounds, 2, 2, 42, 90) && line.items.size() == 2 &&
        line.free_space == 40 && line.auto_margin == 20 && line.spacing == 4, "auto margin before justify");
  const auto& a = line.items[0];
  const auto& b = line.items[1];
  check(a.auto_before && !a.auto_after && a.margin_before == 20 && a.margin_after == 6 &&
        !b.auto_before && b.auto_after && b.margin_before == 10 && b.margin_after == 20,
        "main margins were reported in physical rather than logical order");
  placed(frame, 1, a, 34, 52, 10, 20);
  placed(frame, 2, b, 32, 22, 12, 10);
}

class GridHost final : public View {
 public:
  AnyElement render(ViewContext&) override {
    auto child = div().css_flex().child(div().size(10, 10)).build();
    child->set_grid_placement(parse_grid_placement(
        "width:30px;height:20px;padding:10%;margin:10px;place-self:center").value());
    return grid().grid_template(parse_grid_template("grid:80px / 100px").value()).child(std::move(child)).build();
  }
  void paint(PaintList&, Size) override {}
};

void grid_host() {
  TestApp app;
  FrameObserver observer(app, {.max_grid_tracks = 2, .max_flex_items = 1});
  auto window = app.open_window(WindowOptions{}.size(200, 150), std::make_unique<GridHost>());
  window.draw_frame();
  const auto frame = observer.latest(window);
  check(frame && frame->grids.size() == 1 && !frame->grid_samples_incomplete &&
        frame->flexes.size() == 1 && !frame->flex_samples_incomplete, "Grid and Flex budgets interfered");
  const auto& flex = frame->flexes.front();
  const auto& outer = frame->nodes.at(flex.node).bounds;
  check(flex.node == 1 && outer && box(*outer, 15, 10, 70, 60) && box(flex.content, 35, 30, 30, 20) &&
        box(flex.lines.at(0).bounds, 35, 30, 30, 20), "Grid margin box used as border origin");
  placed(*frame, 2, flex.lines[0].items.at(0), 35, 30, 10, 10);
}
} // namespace

int main() {
  grid_host();
  readiness_test::Application app;
  Wrapped root;
  std::vector<std::unique_ptr<readiness_test::Renderer>> renderers;
  WindowRuntime runtime(app, root, [&](const auto&) -> Result<Renderer*> {
    renderers.push_back(std::make_unique<readiness_test::Renderer>(app.last_created));
    return renderers.back().get();
  });
  FrameObserver observer(runtime, {.max_flex_items = 4});
  const auto id = runtime.root_window_runtime_id();
  std::shared_ptr<const FrameSample> saved;
  app.on_run = [&] {
    check(runtime.try_draw_frame().has_value(), "root draw");
    saved = observer.latest(id);
    check(saved != nullptr, "root sample");
    wrapped(*saved);
    const auto opened = runtime.try_open_window(WindowOptions{}.size(100, 100), std::make_unique<ReversedColumn>());
    check(opened.has_value(), "child open");
    app.emit(app.last_created, WindowRedrawRequested{});
    const auto child = observer.latest(opened->runtime_id);
    check(child && child->key.window != id && observer.latest(id) == saved, "window isolation");
    column_sample(*child);
    app.root->present_error = ErrorCode::frame_retry_required;
    check(!runtime.try_draw_frame() && !observer.latest(id) &&
          observer.latest(opened->runtime_id) == child, "failed frame published or child sample discarded");
    app.root->present_error.reset();
    check(runtime.try_draw_frame().has_value(), "root retry");
    const auto retry = observer.latest(id);
    check(retry && retry->key.present_sequence == saved->key.present_sequence + 1, "failure advanced frame");
    wrapped(*retry);
  };
  check(runtime.run({}, {.request_initial_redraw = false}) == 0 && saved && !observer.latest(id), "retirement");
  wrapped(*saved);
}
