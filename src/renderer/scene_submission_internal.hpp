#pragma once

#include "cgpui/renderer/scene_pass.hpp"

#include <span>

namespace cgpui::detail {

// Data only. The private factory selects a fixed, process-lifetime pack;
// applications cannot supply a shader or modify the submission counters.
struct ScenePrograms {
  std::span<const std::uint8_t> dx_vertex, dx_fragment;
  std::span<const std::uint32_t> vk_vertex, vk_fragment;
  const char* metal_vertex = nullptr;
  const char* metal_fragment = nullptr;
};

struct SceneSubmission {
  static const ScenePrograms& programs(const ScenePass& pass) noexcept;
  static void record_render(const ScenePass& pass) noexcept;
  static void record_texture_upload(const ScenePass& pass) noexcept;
  static void record_reuse(const ScenePass& pass) noexcept;
};

} // namespace cgpui::detail
