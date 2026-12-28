#include "programs_internal.hpp"
#include "../scene_submission_internal.hpp"

#if defined(__APPLE__)
#include <string_view>
#endif

namespace cgpui::detail {
namespace {
// Keep the generated Metal table local: the ordinary UI library has
// its own distinct table under the same generated symbol name.
#if defined(__APPLE__)
#include "metal_shaders_source.hpp"
static_assert(std::size(kCgpuiMetalShaders) == 2);
static_assert(std::string_view(kCgpuiMetalShaders[0].function) == "cgpui_scene_vertex");
static_assert(std::string_view(kCgpuiMetalShaders[1].function) == "cgpui_scene_fragment");
#else
#include "../vulkan/generated/scene_spirv.inc"
#ifdef _WIN32
#include "../dx12/generated/scene_dxil.inc"
#endif
#endif
} // namespace

const ScenePrograms& scene_programs() noexcept {
  static constexpr ScenePrograms pack{
#if defined(__APPLE__)
      .metal_vertex = kCgpuiMetalShaders[0].source,
      .metal_fragment = kCgpuiMetalShaders[1].source,
#else
#ifdef _WIN32
      .dx_vertex = scene_vertex_dxil,
      .dx_fragment = scene_fragment_dxil,
#endif
      .vk_vertex = scene_vertex_shader_spirv,
      .vk_fragment = scene_fragment_shader_spirv,
#endif
  };
  return pack;
}

} // namespace cgpui::detail
