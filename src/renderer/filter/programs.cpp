#include "programs_internal.hpp"
#include "../filter_submission_internal.hpp"

#include <array>
#include <iterator>

namespace cgpui::detail {
namespace {
#if defined(__APPLE__)
// This table belongs to the optional producer, not the ordinary UI library.
#include "metal_shaders_source.hpp"
static_assert(std::size(kCgpuiMetalShaders) == 2);
static_assert(std::string_view(kCgpuiMetalShaders[0].function) == "cgpui_filter_vertex");
static_assert(std::string_view(kCgpuiMetalShaders[1].function) == "cgpui_filter_fragment");
#else
#if defined(_WIN32)
#include "../dx12/generated/filter_dxil.inc"
#endif
#if defined(_WIN32) || defined(__linux__)
#include "../vulkan/generated/filter_spirv.inc"
#endif
#endif
} // namespace

const FilterPrograms& filter_programs() noexcept {
  static constexpr FilterPrograms pack{
#if defined(__APPLE__)
      .metal_vertex = kCgpuiMetalShaders[0].source,
      .metal_fragment = kCgpuiMetalShaders[1].source,
#else
#if defined(_WIN32)
      .dx_vertex = filter_vertex_dxil,
      .dx_fragment = filter_fragment_dxil,
#endif
#if defined(_WIN32) || defined(__linux__)
      .vk_vertex = filter_vertex_shader_spirv,
      .vk_fragment = filter_fragment_shader_spirv,
#endif
#endif
  };
#if defined(__APPLE__)
  static_assert(pack.metal_vertex.contains(" cgpui_filter_vertex("));
  static_assert(pack.metal_fragment.contains(" cgpui_filter_fragment("));
#endif
  return pack;
}

} // namespace cgpui::detail
