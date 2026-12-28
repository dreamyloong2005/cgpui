#pragma once

#include "cgpui/scene3d/model.hpp"

#include <cstdint>
#include <span>
#include <stop_token>
#include <string_view>
#include <vector>

namespace cgpui::scene3d {

// Optional cgpui.scene-gltf: bounded, synchronous, memory-only glTF 2.0.
// One static scene (4096 nodes, depth 64 including roots), opaque triangles
// with POSITION/NORMAL. Bake invertible TRS or column-major affine matrices
// into world positions, inverse-transpose normals and triangle winding.
// Each node and mesh must occur exactly once; no instancing or animation.
// Optional baseColorTexture: TEXCOORD_0 FLOAT VEC2 in [0,1], embedded
// opaque PNG, explicit LINEAR min/mag and CLAMP_TO_EDGE on both axes.
// Mesh IDs follow the mesh array (one-based). No external URI resolution.
// The caller owns the input until return; the returned meshes own their data.
// Cancellation is cooperative: a running PNG decode finishes first. A
// stopped import returns invalid_argument ("scene model load cancelled")
// and no meshes. Check stop_requested() before publishing a result.
[[nodiscard]] Result<std::vector<Mesh>> load_glb(std::span<const std::uint8_t> bytes,
                                                std::stop_token stop = {});

// buffer_name must match the one simple filename in buffers[0].uri.
// The caller selects and supplies that file; no filesystem or network I/O.
[[nodiscard]] Result<std::vector<Mesh>> load_gltf(std::string_view json,
    std::string_view buffer_name, std::span<const std::uint8_t> binary, std::stop_token stop = {});

} // namespace cgpui::scene3d
