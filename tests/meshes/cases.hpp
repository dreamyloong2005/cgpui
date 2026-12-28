#pragma once

#include "cgpui/renderer/mesh_pass.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "retirement.hpp"

namespace lab::meshes {

enum class Mode {
  normal, reverse, no_write, blend,
  mirror, equal_less, equal_pass, always,
  padded, shifted, reverse_blend, mirror_shifted
};

struct Case {
  Mode mode;
  cgpui::MeshPass::Handle pass;
};
using Row = std::array<Case, 4>;

cgpui::MeshPass::Handle create_case(const cgpui::MeshProgram::Handle& program, Mode mode,
                                    std::uint32_t extent = 32);
bool compare(const cgpui::RendererFramePixels& pixels, const Row& row, unsigned scale);
bool sequence(cgpui::Renderer& renderer, cgpui::Size size, Retirement& audit,
              const cgpui::MeshProgram::Handle& tint, const cgpui::MeshProgram::Handle& swap,
              const cgpui::MeshProgram::Handle& wrong);

} // namespace lab::meshes
