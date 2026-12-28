#include "cases.hpp"

#include <iostream>

namespace lab::meshes {
using namespace cgpui;

MeshPass::Handle create_case(const MeshProgram::Handle& program, Mode mode, std::uint32_t extent) {
  const bool padded = mode == Mode::padded || mode == Mode::mirror_shifted;
  const bool reverse = mode == Mode::reverse || mode == Mode::reverse_blend;
  const bool equal = mode == Mode::equal_less || mode == Mode::equal_pass;
  const bool shift = mode == Mode::shifted || mode == Mode::mirror_shifted;
  const bool blend = mode == Mode::blend || mode == Mode::reverse_blend;
  std::vector<float> vertices;
  const auto quad = [&](int x, int y, float z, float r, float b, float a) {
    for (const auto& corner : std::array<std::array<int, 2>, 4>{{{0,0},{20,0},{20,18},{0,18}}}) {
      const float u = (x + corner[0]) / 16.F - 1;
      const float v = 1 - (y + corner[1]) / 16.F;
      if (padded) vertices.insert(vertices.end(), {9, r,0,b,a, 8, u,v,z, 7});
      else vertices.insert(vertices.end(), {u,v,z, r,0,b,a});
    }
  };
  quad(2, 2, equal ? .25F : .75F, 0, 1, 1); // blue, drawn first unless reversed
  quad(8, 8, .25F, 1, 0, .5F);             // red, closer
  constexpr std::uint32_t indices[]{0,1,2, 0,2,3, 4,5,6, 4,6,7};
  // no_write and always must expose the second (far) mesh at the overlap.
  const bool near_first = reverse || mode == Mode::no_write || mode == Mode::always;
  const MeshRange ranges[]{{near_first ? 6u : 0u,6}, {near_first ? 0u : 6u,6}};
  auto pass = MeshPass::create({
      .width = extent, .height = extent, .program = program,
      .layout = padded ? MeshLayout{40,24,4} : MeshLayout{},
      .vertices = vertices, .indices = indices, .ranges = ranges,
      .depth = mode == Mode::equal_pass ? MeshDepth::less_equal :
               mode == Mode::always ? MeshDepth::always : MeshDepth::less,
      .depth_write = mode != Mode::no_write,
      .blend = blend ? MeshBlend::source_over : MeshBlend::opaque,
      .params = {shift ? .125F : 0, shift ? -.125F : 0, 0,0, shift ? .5F : 1,1,1,1}});
  if (!pass) std::cerr << pass.error().message << '\n';
  return pass.value_or(nullptr);
}

} // namespace lab::meshes
