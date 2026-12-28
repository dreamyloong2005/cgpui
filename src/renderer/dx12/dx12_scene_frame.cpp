#include "dx12_scene_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_renderer_internal.hpp"
#include "cgpui/renderer/planning/clip_scissor.hpp"
#include "../scene_submission_internal.hpp"

#include <algorithm>

namespace cgpui {
namespace {
bool same(const Dx12SceneTarget& target, const Dx12TexturedDraw& draw) {
  return target.width == draw.scene_width && target.height == draw.scene_height &&
         target.source.lock() == draw.scene;
}

bool compatible(const Dx12SceneTarget& target, const Dx12TexturedDraw& draw) {
  const auto& a = target.clear;
  const auto& b = draw.scene->clear;
  return target.width == draw.scene_width && target.height == draw.scene_height &&
         a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

struct Request {
  const Dx12TexturedDraw* draw = nullptr;
  Dx12SceneTarget* target = nullptr;
};
using Slots = std::array<Request, Dx12SceneCache::capacity>;

Result<std::span<Request>> collect(const Dx12State& state, std::span<const Dx12DrawCommand> draws,
                                   Slots& slots) {
  auto requests = std::span<Request>{slots}.first(0);
  std::uint64_t pixels = 0;
  for (const auto& command : draws) {
    const auto* draw = std::get_if<Dx12TexturedDraw>(&command.payload);
    if (!draw || !draw->scene || draw->vertices.empty()) continue;
    if (!draw->scene_width || !draw->scene_height || draw->scene_width > 4096 || draw->scene_height > 4096)
      return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 invalid scene target extent"});
    if (!resolve_clip_stack_scissor({state.width, state.height}, draw->clip_rect, {}).visible) continue;
    bool duplicate = false;
    for (const auto& request : requests) {
      const auto& other = *request.draw;
      if (draw->scene == other.scene && draw->scene_width == other.scene_width &&
          draw->scene_height == other.scene_height) duplicate = true;
    }
    if (duplicate) continue;
    pixels += std::uint64_t(draw->scene_width) * draw->scene_height;
    if (requests.size() >= slots.size() || pixels > 16ull * 1024 * 1024)
      return std::unexpected(Error{ErrorCode::invalid_argument, "DX12 scene target budget exceeded"});
    slots[requests.size()].draw = draw;
    requests = std::span<Request>{slots}.first(requests.size() + 1);
  }
  return requests;
}
} // namespace

Result<void> dx12_validate_scene_budget(const Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Slots slots{};
  if (auto valid = collect(state, draws, slots); !valid) return std::unexpected(valid.error());
  return {};
}

Result<void> dx12_record_scene_passes(Dx12State& state, std::span<const Dx12DrawCommand> draws) {
  Slots slots{};
  auto plan = collect(state, draws, slots);
  if (!plan) return std::unexpected(plan.error());
  const auto requests = *plan;
  auto& cache = state.texture_renderer->scenes;
  if (requests.empty()) {
    cache.reset();
    return {};
  }
  if (!cache) cache = std::make_unique<Dx12SceneCache>();
  if (auto ok = dx12_create_scene_pipeline(state, *cache, *requests.front().draw->scene); !ok) return ok;

  std::array<const ScenePass*, Dx12SceneCache::capacity> sources{};
  for (std::size_t i = 0; i < requests.size(); ++i) sources[i] = requests[i].draw->scene.get();
  dx12_reserve_scene_atlases(*cache, std::span{sources}.first(requests.size()));

  // Protect exact hits before reassigning storage to new camera snapshots.
  // No old parent command list or GPU work can still reference these slots.
  for (auto& target : cache->targets) target.active = false;
  for (const bool exact : {true, false}) {
    const auto match = exact ? same : compatible;
    for (auto& request : requests) {
      if (request.target) continue;
      for (auto& target : cache->targets) {
        if (target.active || !match(target, *request.draw)) continue;
        target.active = true;
        request.target = &target;
        if (!exact) {
          target.source = request.draw->scene;
          target.published = false;
        }
        break;
      }
    }
  }
  // Retire unused sizes before allocating replacements, including on shrink.
  for (auto& target : cache->targets)
    if (!target.active && target.width) target = Dx12SceneTarget{};
  for (const auto& request : requests) {
    auto* target = request.target;
    if (!target) {
      for (auto& slot : cache->targets) {
        if (slot.active) continue;
        if (auto ok = dx12_allocate_scene_target(state, slot, *request.draw); !ok) return ok;
        target = &slot;
        break;
      }
      if (!target) return std::unexpected(dx12_error(E_UNEXPECTED, "scene target allocation"));
    }
    if (!target->published) {
      auto atlas = dx12_prepare_scene_atlas(state, *cache, request.draw->scene);
      if (!atlas) return std::unexpected(atlas.error());
      auto recorded = dx12_record_scene(state, *cache, *target, *request.draw->scene, **atlas);
      if (!recorded) return recorded;
    }
  }
  return {};
}

Result<Dx12NativeTexture*> dx12_scene_texture(Dx12State& state, const Dx12TexturedDraw& draw) {
  if (auto& cache = state.texture_renderer->scenes) {
    for (auto& target : cache->targets)
      if (target.active && same(target, draw)) return &target.color;
  }
  return std::unexpected(dx12_error(E_UNEXPECTED, "missing offscreen scene target"));
}

void dx12_publish_scene_passes(Dx12State& state) noexcept {
  if (auto& cache = state.texture_renderer->scenes) {
    for (auto& atlas : cache->atlases) {
      if (!atlas.resource || atlas.published) continue;
      const auto scene = atlas.uploaded_by.lock();
      if (!scene) continue;
      detail::SceneSubmission::record_texture_upload(*scene);
      atlas.uploaded_by.reset();
      atlas.published = true;
    }
    for (auto& target : cache->targets) {
      if (!target.active) continue;
      if (const auto scene = target.source.lock()) {
        if (target.published) detail::SceneSubmission::record_reuse(*scene);
        else detail::SceneSubmission::record_render(*scene);
      }
      target.published = true;
    }
  }
}

} // namespace cgpui
