#include "scene_submission_internal.hpp"

namespace cgpui::detail {

const ScenePrograms& SceneSubmission::programs(const ScenePass& pass) noexcept {
  return pass.programs_;
}

void SceneSubmission::record_render(const ScenePass& pass) noexcept {
  pass.renders_.fetch_add(1, std::memory_order_relaxed);
}

void SceneSubmission::record_texture_upload(const ScenePass& pass) noexcept {
  if (pass.textured) pass.texture_uploads_.fetch_add(1, std::memory_order_relaxed);
}

void SceneSubmission::record_reuse(const ScenePass& pass) noexcept {
  pass.reuses_.fetch_add(1, std::memory_order_relaxed);
}

} // namespace cgpui::detail
