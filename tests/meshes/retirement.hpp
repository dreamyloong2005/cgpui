#pragma once

#include "../support/attachment_audit.hpp"
#include "../../src/renderer/mesh_image_observer_internal.hpp"

namespace lab::meshes {
using Retirement = cgpui_test::AttachmentAudit<cgpui::detail::MeshImageObserver, cgpui::detail::MeshImage, 2>;
} // namespace lab::meshes
