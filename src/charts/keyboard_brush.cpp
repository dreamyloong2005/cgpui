#include "chart_internal.hpp"

namespace cgpui::charts {

bool Chart::State::step_brush(unsigned key_code) {
  if (!compact || !ready || drag || !stats.vertices || key_code < 37 || key_code > 40) return false;
  // Use the host's latest selection, including a linked detail view that
  // followed an append. Never pan or rerasterize the overview itself.
  Viewport brush;
  brush.set_domain(viewport.visible());
  if (selection) brush.show(*selection);
  if (key_code == 37 || key_code == 39) brush.pan(key_code == 37 ? -0.2 : 0.2);
  else brush.zoom(key_code == 38 ? 2.0 : 0.5);
  selection = brush.visible();
  clear_pick();
  return true;
}

} // namespace cgpui::charts
