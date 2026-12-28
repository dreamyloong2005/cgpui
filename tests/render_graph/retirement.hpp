#pragma once

#include "../compute/retirement.hpp"
#include "../../src/renderer/filter_image_observer_internal.hpp"
#include "../../src/renderer/mesh_image_observer_internal.hpp"
#if defined(__APPLE__)
#include "../scene3d/image_audit.hpp"
#endif

namespace lab::graph {
struct Retirement {
#if defined(__APPLE__)
  // Observe the real MTLBuffers and MTLTextures, not just the graph objects.
  Retirement()
      : meshes("graph.mesh", {"color","depth"}, lab::scene3d::probe::mark_texture),
        filters("graph.filter", {"source","scratch","output"}, lab::scene3d::probe::mark_texture),
        compute(lab::scene3d::probe::mark_texture) {}
#endif
  cgpui_test::AttachmentAudit<cgpui::detail::MeshImageObserver, cgpui::detail::MeshImage, 2>
      meshes{"graph.mesh", {"color","depth"}};
  cgpui_test::AttachmentAudit<cgpui::detail::FilterImageObserver, cgpui::detail::FilterImage, 3>
      filters{"graph.filter", {"source","scratch","output"}};
  lab::compute::Retirement compute;

  bool unused() const {
    return !compute.uploads && !compute.bytes && meshes.stable(0) && filters.stable(0) && compute.stable(0);
  }

  bool drained(std::string_view stage) {
    return meshes.drained(stage) && filters.drained(stage) && compute.drained(stage);
  }
};
} // namespace lab::graph
