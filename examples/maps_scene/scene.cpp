#include "scene.hpp"
#include "offline.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace lab::maps {
using namespace cgpui;
namespace {

std::string number(double value) {
  auto text = std::to_string(std::round(value * 100) / 100);
  text.resize(text.find('.') + 3);
  return text;
}

} // namespace

Scene::Scene() : Scene(std::make_shared<Offline>(), true) {}

Scene::Scene(std::shared_ptr<const cgpui::maps::TileSource> source, bool fictional)
    : map({0x4d415000}, std::move(source)), fictional_(fictional) {
  using namespace cgpui::maps;
  constexpr Geo west{154, 0.5}, beacon{179.5, 10}, east{-151.5, 19.8};
  map.camera().set(beacon, 3);
  if (!fictional) return;
  constexpr Color coral{1, 0.23F, 0.14F};
  if (!map.add({1, Shape::region, "Marine reserve",
          {{165, -6}, {178, -2}, {-169, -9}, {-174, -18}, {167, -15}}, {0.22F, 0.96F, 0.76F, 0.42F}}) ||
      !map.add({2, Shape::line, "Strait crossing", {west, beacon, east}, {1, 0.79F, 0.23F}}) ||
      !map.add({3, Shape::marker, "Port Fern", {west}, coral}) ||
      !map.add({4, Shape::marker, "Beacon", {beacon}, coral}) ||
      !map.add({5, Shape::marker, "Amber Bay", {east}, coral}))
    throw std::logic_error("Invalid map features");
}

AnyElement Scene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  const auto [w, h] = cx.viewport_size;
  ready = map.layout({{18, 68}, {w - 36, h - 120}}, cx);
  WidgetTreeBuilder builder(cx);
  map.append_elements(builder, builder.root(), first_);
  builder.install(cx);
  first_ = !ready;
  return {};
}

void Scene::paint(PaintList& list, Size size) {
  const auto [w, h] = size;
  const auto& t = theme_;
  list.fill_rect({{}, size}, t.surface);
  if (!ready) {
    list.fill_text({{18, 20}, {310, 28}}, t.text, "Resize the map viewport", t.font, 16);
    return;
  }
  map.paint(list, t);
  list.fill_rounded_rect({{20, 21}, {4, 25}}, t.accent, BorderRadii::all(2));
  list.fill_text({{36, 18}, {210, 32}}, t.text, fictional_ ? "Meridian Islands" : "Local XYZ", t.font, 21);
  const auto& camera = map.camera();
  const auto center = camera.center();
  if (w >= 490)
    list.fill_text({{244, 25}, {228, 20}}, t.text_muted,
        number(center.lon) + "°   /   " + number(center.lat) + "°      Z " + number(camera.zoom()), t.font, 13);
  const auto stats = map.stats();
  if (w >= 762) {
    const auto summary = std::to_string(stats.ready) + " / " + std::to_string(stats.visible) +
        " tiles      " + std::to_string(stats.hits) + " hits      " +
        number(stats.resident / 1048576.0) + " MiB";
    list.fill_text({{w - 288, 25}, {270, 20}}, t.text, summary, t.font, 13);
  }
  const auto hint = fictional_ ?
      (w >= 730 ? "Drag / arrows   Pan     Wheel / PgUp / PgDn   Zoom     N / Shift+N   Inspect     Esc   Clear     Home   Reset"
                : "N / Shift+N   Inspect     Esc   Clear") :
      (w >= 490 ? "Drag / arrows   Pan     Wheel   Zoom     Home   Reset     R   Retry" : "Drag   Pan     Wheel   Zoom     R   Retry");
  list.fill_text({{20, h - 36}, {w - 40, 21}}, t.text_muted, hint, t.font, 13);
}

EventResult Scene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  return map.handle_event(event, cx);
}

} // namespace lab::maps
