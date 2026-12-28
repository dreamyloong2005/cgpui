#pragma once

#include "cgpui/renderer/compute_pass.hpp"
#include "cgpui/renderer/image_filter.hpp"
#include "cgpui/renderer/render_graph.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "retirement.hpp"

namespace lab::graph {
struct Programs {
  cgpui::ComputeProgram::Handle bars;
  cgpui::MeshProgram::Handle tint, copy, swap;
};

enum class Tile { first, second, fork, filtered, plain, tinted };
struct Case {
  Tile tile;
  cgpui::MeshPass::Handle pass;
};
using Row = std::array<Case, 4>;

Row record(const Programs& programs, bool mixed);
bool compare(const cgpui::RendererFramePixels& pixels, const Row& row, unsigned scale);
bool reject_target(cgpui::Renderer& renderer, const Programs& programs);
bool sequence(cgpui::Renderer& renderer, cgpui::Size size, Retirement& audit, const Programs& programs);
} // namespace lab::graph
