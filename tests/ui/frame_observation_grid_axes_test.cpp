#include "runtime_frame_readiness_test_support.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using namespace cgpui;
using T = GridTrack;

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

bool box(Rect r, float x, float y, float w, float h) {
  return r.origin.x == x && r.origin.y == y && r.size.width == w && r.size.height == h;
}

class Nested final : public View {
 public:
  AnyElement render(ViewContext&) override {
    return grid().grid_template({
        .columns = {T::px(20), T::px(40), T::fr()}, .rows = {T::px(10), T::fr()},
        .column_names = {{}, {}, {"panel"}}})
        .size(180, 80).p(7).column_gap(10).row_gap(6)
        .child(grid().subgrid_cols().subgrid_rows().col_start(2).col_span(2).row_span_full()
            .child(div().col_start("panel").row_start(2))).build();
  }
  void paint(PaintList&, Size) override {}
};

class Vertical final : public View {
 public:
  AnyElement render(ViewContext&) override {
    return grid().grid_template({
        .columns = {T::px(20), T::px(50)}, .rows = {T::px(12), T::px(14)},
        .column_gap = 4, .row_gap = 6, .writing_mode = GridWritingMode::vertical_rl, .rtl = true})
        .size(32, 74).child(div()).build();
  }
  void paint(PaintList&, Size) override {}
};

void nested(const FrameSample& frame) {
  check(frame.nodes.size() == 3 && frame.grids.size() == 2 && !frame.grid_samples_incomplete,
        "missing or duplicate nested grids");
  const auto& root = frame.grids[0];
  const auto& sub = frame.grids[1];
  check(root.node == 0 && sub.node == 1 && frame.nodes[sub.node].parent == 0, "wrong grid attachment");
  check(box(root.content, 7, 7, 180, 80) && box(sub.content, 37, 7, 150, 80), "local instead of placed content");
  check(!root.columns.inherited && !root.rows.inherited && sub.columns.inherited && sub.rows.inherited,
        "subgrid inheritance flags");
  check(root.columns.names.at(2) == std::vector<std::string>{"panel"} &&
        sub.columns.names.at(1) == root.columns.names.at(2), "inherited line name lost");
  check(sub.columns.gap == 10 && sub.rows.gap == 6 && sub.columns.tracks.size() == 2 &&
        sub.rows.tracks.size() == 2 && box(sub.columns.tracks[1].bounds, 87, 7, 100, 80) &&
        box(sub.rows.tracks[1].bounds, 37, 23, 150, 64), "subgrid shared track geometry");
  check(frame.nodes[2].bounds && box(*frame.nodes[2].bounds, 87, 23, 100, 64),
        "named placement does not match the intersection of the two tracks");
}

void vertical(const FrameSample& frame) {
  check(frame.grids.size() == 1 && !frame.grid_samples_incomplete, "child grid count");
  const auto& grid = frame.grids.front();
  const auto& cols = grid.columns;
  const auto& rows = grid.rows;
  check(!cols.horizontal && cols.reversed && rows.horizontal && rows.reversed, "physical axes");
  check(cols.tracks.size() == 2 && rows.tracks.size() == 2 &&
        box(cols.tracks[0].bounds, 0, 54, 32, 20) && box(cols.tracks[1].bounds, 0, 0, 32, 50) &&
        box(rows.tracks[0].bounds, 20, 0, 12, 74) && box(rows.tracks[1].bounds, 0, 0, 14, 74),
        "vertical RTL coordinates must preserve logical order");
  check(cols.tracks[0].separation_after == 4 && rows.tracks[0].separation_after == 6,
        "reversed gutters must stay positive");
}
} // namespace

int main() {
  readiness_test::Application app;
  Nested root;
  std::vector<std::unique_ptr<readiness_test::Renderer>> renderers;
  WindowRuntime runtime(app, root, [&](const auto&) -> Result<Renderer*> {
    renderers.push_back(std::make_unique<readiness_test::Renderer>(app.last_created));
    return renderers.back().get();
  });
  FrameObserver observer(runtime, ObservationLimits{.max_grid_tracks = 4096});
  const auto id = runtime.root_window_runtime_id();
  std::shared_ptr<const FrameSample> retained;
  app.on_run = [&] {
    check(runtime.try_draw_frame().has_value(), "root draw");
    retained = observer.latest(id);
    check(retained != nullptr, "root sample");
    nested(*retained);
    const auto opened = runtime.try_open_window(WindowOptions{}.size(100, 100), std::make_unique<Vertical>());
    check(opened.has_value(), "child open");
    app.emit(app.last_created, WindowRedrawRequested{});
    const auto child = observer.latest(opened->runtime_id);
    check(child && child->key.window != id && observer.latest(id) == retained, "window isolation");
    vertical(*child);
    app.root->present_error = ErrorCode::frame_retry_required;
    check(!runtime.try_draw_frame() && !observer.latest(id) &&
          observer.latest(opened->runtime_id) == child, "failed draw exposed a sample or discarded child's frame");
    app.root->present_error.reset();
    check(runtime.try_draw_frame().has_value(), "root retry");
    const auto retry = observer.latest(id);
    check(retry && retry->key.present_sequence == retained->key.present_sequence + 1, "failed frame advanced key");
    nested(*retry);
  };
  check(runtime.run({}, {.request_initial_redraw = false}) == 0 && retained && !observer.latest(id), "retirement");
  nested(*retained);
}
