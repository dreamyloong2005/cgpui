#include "cgpui/ui/paint.hpp"
#include "cgpui/renderer/mesh_pass.hpp"
#include "paint_offscreen_internal.hpp"

#include <utility>

namespace cgpui {

bool PaintList::draw_mesh(Rect bounds, ImageAssetId id, MeshPass::Handle mesh,
                          ImageSamplingMode sampling) {
  if (!mesh || !valid_offscreen_draw(bounds, id, sampling)) return false;
  draw_image(bounds, {.id = id, .logical_size = bounds.size,
      .pixel_width = mesh->width, .pixel_height = mesh->height}, {}, {}, sampling);
  commands_.back().image.mesh = std::move(mesh);
  return true;
}

} // namespace cgpui
