#include "scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <memory>

namespace {
using namespace cgpui;
using lab::static_theme::Reservation;
using lab::static_theme::Scenario;
using lab::static_theme::Scene;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool same(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
         a.size.width == b.size.width && a.size.height == b.size.height;
}

bool same(Color a, Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

bool exercise(Scenario scenario, Reservation mode) {
  TestApp app;
  FrameObserver observer(app);
  auto win = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<Scene>(scenario, mode));
  if (mode == Reservation::reserved)
    win.window().with_context([](ViewContext cx) { lab::static_theme::enable_reservation(cx.runtime); });
  auto* scene = win.root_view_as<Scene>();
  CHECK(scene && scene->supports_static_render() && !scene->valid_frame(0));
  const auto initial = scene->tree();
  CHECK(initial.valid() && initial.root_id() == ElementId{1} && initial.size() == 1001);
  // TestRenderer counts draws but does not retain colors. Inspect the same
  // paint implementation on a separate instance to keep draw counts exact.
  Scene probe(scenario);
  PaintList list;
  using lab::static_theme::check_reservation;
  CHECK(!check_reservation(Reservation::reserved, 1, list, 1001));
  for (unsigned i = 0; i < 5; ++i) {
    if (i) {
      scene->advance();
      probe.advance();
    }
    CHECK(!scene->valid_frame(i) && win.try_draw_frame());
    CHECK(scene->valid_frame(i) && !scene->valid_frame(i + 1));
    const bool dark = scenario == Scenario::alternate && i % 2 == 1;
    CHECK(scene->dark() == dark);
    const auto counts = win.render_snapshot();
    CHECK(counts.begin_frame_count == i + 1 && counts.clear_count == i + 1);
    CHECK(counts.present_count == i + 1 && counts.draw_rect_count == (i + 1) * 1001);
    const auto frame = observer.latest(win);
    CHECK(frame && frame->key.present_sequence == i + 1 && frame->nodes.size() == 1001);
    CHECK(frame->statistics.paint_command_count == 1001 && frame->statistics.solid_rect_command_count == 1001);
    const auto tree = scene->tree();
    CHECK(tree.valid() && tree.nodes().data() == initial.nodes().data());
    CHECK(tree.child_ids().data() == initial.child_ids().data() && tree.children({1}).size() == 1000);
    CHECK(observer.hit_test(win, {0, 20}) == ElementId{2});
    CHECK(observer.hit_test(win, {10, 20}) == ElementId{3});
    CHECK(observer.hit_test(win, {399, 20}) == ElementId{41});
    CHECK(observer.hit_test(win, {399, 219}) == ElementId{1001});
    CHECK(observer.hit_test(win, {0, 19}) == ElementId{1});
    CHECK(observer.hit_test(win, {399, 220}) == ElementId{1});
    CHECK(tree.hit_test({-1, 20}) == ElementId{} && tree.hit_test({400, 20}) == ElementId{});

    const auto theme = workbench_theme({.mode = dark ? SystemAppearanceMode::dark : SystemAppearanceMode::light});
    list.clear();
    win.window().with_context([&](ViewContext cx) {
      // One failed admission on the first dark frame: no extra advance,
      // no extra paint and no theme change during the retry.
      if (i == 1) (void)probe.render_static(cx);
      (void)probe.render_static(cx);
    });
    CHECK(probe.attempts() == (i == 1 ? 2 : 1) && probe.dark() == dark);
    probe.paint(list, {400, 240});
    CHECK(probe.valid_frame(i) && list.commands().size() == 1001);
    CHECK(!check_reservation(Reservation::reserved, 1, list, 1001));
    for (unsigned j = 0; j <= 1000; ++j) {
      const auto& node = frame->nodes[j];
      CHECK(node.source == NodeSource::static_node && node.element_id == ElementId{j + 1});
      Rect bounds{{}, {400, 240}};
      Color color = theme.surface;
      if (j) {
        const auto x = (j - 1) % 40, y = (j - 1) / 40;
        bounds = {{x * 10.0F, 20.0F + y * 8.0F}, {10, 8}};
        color = (x + y) % 2 ? theme.border : theme.surface_alt;
        CHECK(node.parent == 0 && tree.child_ids()[j - 1] == ElementId{j + 1});
        CHECK(tree.nodes()[j].children.empty());
      } else CHECK(!node.parent);
      CHECK(node.bounds && same(*node.bounds, bounds));
      const auto& cmd = list.commands()[j];
      CHECK(cmd.kind == PaintCommandKind::solid_rect && same(cmd.solid_rect.rect, bounds));
      CHECK(same(cmd.solid_rect.color, color) && color.a == 1.0F);
    }
  }
  win.draw_frame(); // A duplicate without advance cannot be a valid next frame.
  CHECK(!scene->valid_frame(4) && !scene->valid_frame(5));
  probe.advance();
  list.clear();
  CHECK(!check_reservation(Reservation::baseline, 1, list, 1001));
  CHECK(!check_reservation(Reservation::reserved, 0, list, 1001));
  CHECK(check_reservation(Reservation::reserved, 1, list, 1001));
  win.window().with_context([&](ViewContext cx) { (void)probe.render_static(cx); });
  probe.paint(list, {401, 240});
  CHECK(!probe.valid_frame(5));
  return true;
}
} // namespace

int main() {
  for (auto mode : {Reservation::baseline, Reservation::reserved})
    if (!exercise(Scenario::stable, mode) || !exercise(Scenario::alternate, mode)) return 1;
  return 0;
}
