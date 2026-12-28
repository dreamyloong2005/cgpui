#include "session.hpp"

#include "flex_scene.hpp"
#include "grid_scene.hpp"
#include "../component_lab/progress.hpp"

namespace inspector {
bool Session::layout_mode() const { return grid_mode || flex_mode; }

std::unique_ptr<cgpui::View> Session::make_scene(bool secondary) const {
  if (grid_mode) return std::make_unique<GridScene>(secondary);
  if (flex_mode) return std::make_unique<FlexScene>(secondary);
  auto scene = std::make_unique<lab::Progress>();
  if (secondary) scene->set_percent(75);
  scene->set_effect(effect, watch_effect);
  return scene;
}

std::string Session::scene_title(bool secondary) const {
  if (grid_mode) return secondary ? "Grid B / RTL" : "Grid A / LTR";
  if (flex_mode) return secondary ? "Flex B / Reverse" : "Flex A / Forward";
  return secondary ? "Progress B" : "Progress A";
}
} // namespace inspector
