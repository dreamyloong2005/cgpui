#pragma once

#include "cgpui/renderer/compute_pass.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "retirement.hpp"

namespace lab::compute {
enum class Mode { count, weighted, bars };
using Programs = std::array<cgpui::ComputeProgram::Handle, 3>;

struct Case {
  Mode mode;
  cgpui::ComputePass::Handle pass;
  std::array<std::uint32_t, 17> bins;
};
using Row = std::array<Case, 4>;

Case histogram(const Programs& programs, Mode mode, unsigned length, unsigned seed);
bool compare(const cgpui::RendererFramePixels& pixels, std::span<const Case> row, unsigned scale);
bool sequence(cgpui::Renderer& renderer, cgpui::Size size, Retirement& audit, const Programs& programs,
              const cgpui::ComputeProgram::Handle& wrong);

} // namespace lab::compute
