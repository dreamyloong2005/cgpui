#include "scene.hpp"

#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <cmath>
#include <string>

namespace lab::scene3d {
using namespace cgpui;

void Scene::paint(PaintList& list, Size viewport) {
  const auto [w, h] = viewport;
  const auto theme = workbench_theme({});
  const auto ink = rgb(228, 237, 248), dim = rgb(151, 170, 194), cyan = rgb(91, 218, 207);
  const auto text = [&](Rect at, std::string_view label, Color color = rgb(228, 237, 248), float size = 14) {
    list.fill_text(at, color, label, theme.font, size);
  };
  list.fill_rect({{}, viewport}, rgb(24, 32, 46));
  if (!ready) {
    text({{16, 16}, {w - 32, 24}}, "Resize the viewport to fit the GPU target", dim);
    return;
  }
  list.fill_rounded_rect({{18, 16}, {30, 28}}, cyan, BorderRadii::all(6));
  text({{23, 20}, {26, 22}}, "3D", rgb(12, 41, 50), 15);
  text({{62, 18}, {195, 26}}, "Depth intersection", ink, 18);
  if (w >= 660) text({{252, 21}, {220, 24}}, "02 meshes    /    14 triangles", dim);
  list.fill_rounded_rect(options, menu ? cyan : rgb(47, 62, 83), BorderRadii::all(7));
  text({{options.origin.x + 13, 21}, {100, 22}}, "View     /     M", menu ? rgb(12, 41, 50) : ink);

  const auto box = model.bounds();
  const auto [x, y] = box.origin;
  const auto [width, height] = box.size;
  list.fill_rect(box, rgb(14, 20, 30));
  list.push_clip({box.origin, {width * (clipped ? 0.5F : 1.0F), height}});
  list.push_metadata({.opacity = faded ? 0.38F : 1.0F});
  if (!model.paint(list)) ready = false;
  list.pop_metadata();
  list.pop_clip();

  const auto selected = model.selected();
  const auto status = selected == 1 ? "Cube" : selected == 2 ? "Panel" : "Perspective";
  list.fill_rounded_rect({{x + 12, y + 12}, {123, 27}}, rgb(33, 48, 69), BorderRadii::all(6));
  list.fill_rounded_rect({{x + 23, y + 22}, {7, 7}},
      selected == 1 ? rgb(40, 175, 255) : selected == 2 ? rgb(255, 112, 61) : cyan, BorderRadii::all(4));
  text({{x + 39, y + 17}, {96, 21}}, status, ink, 13);
  if (width > 490) {
    const auto camera = model.camera();
    const auto angle = [](float value) { return std::to_string(std::lround(value * 57.29578F)) + "°"; };
    text({{x + 16, y + height - 29}, {260, 20}},
         "Yaw  " + angle(camera.yaw) + "     Pitch  " + angle(camera.pitch), dim, 13);
  }
  text({{20, h - 35}, {w - 38, 22}}, w >= 680 ?
       "Drag / arrows   Orbit    Wheel / PgUp / PgDn   Zoom    N / Shift+N   Browse    Esc   Clear    Home   Reset" :
       "N / Shift+N   Browse     PgUp / PgDn   Zoom     Home   Reset", dim);
  if (!menu) return;
  list.fill_stroked_rounded_rect(popover, rgb(42, 58, 80), BorderRadii::all(9), rgb(77, 96, 122), 1);
  const auto [mx, my] = popover.origin;
  const bool active[]{reversed, faded, clipped, inset};
  for (int i = 0; i < 4; ++i) {
    const float top = my + 8 + i * 32;
    if (active[i]) list.fill_rounded_rect({{mx + 6, top}, {188, 32}}, rgb(27, 77, 85), BorderRadii::all(5));
    text({{mx + 16, top + 6}, {144, 23}}, labels[i], active[i] ? cyan : ink);
    text({{mx + 170, top + 6}, {20, 23}}, keys.substr(i, 1), dim);
  }
}

} // namespace lab::scene3d
