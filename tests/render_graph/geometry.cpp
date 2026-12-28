#include "geometry.hpp"

namespace lab::graph {

cgpui::MeshDescriptor quad(const cgpui::MeshProgram::Handle& program, unsigned width, unsigned height) {
  static constexpr float vertices[]{
      -1,-1,.5F, 1,1,1,1,   1,-1,.5F, 1,1,1,1,
       1, 1,.5F, 1,1,1,1,  -1, 1,.5F, 1,1,1,1};
  static constexpr std::uint32_t indices[]{0,1,2, 0,2,3};
  return {.width = width, .height = height, .program = program,
          .vertices = vertices, .indices = indices, .clear = {0,0,0,1}, .params = {1,1,1,1}};
}

} // namespace lab::graph
