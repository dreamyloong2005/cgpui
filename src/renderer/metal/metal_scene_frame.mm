#include "metal_renderer_internal.hpp"

#include "../renderer_image_validation_internal.hpp"
#include "../scene_submission_internal.hpp"

#include <algorithm>
#include <array>
#include <span>

namespace cgpui {
namespace {

constexpr std::size_t capacity = 8;
using Requests = std::array<const ImageDraw*, capacity>;

bool fits(const MetalSceneTarget& target, const ImageDraw& draw) {
  return target.color.width == draw.asset.pixel_width &&
         target.color.height == draw.asset.pixel_height;
}

Result<std::size_t> collect(const MetalRendererState& state, std::span<const ImageDraw> draws,
                            Requests& requests) {
  std::size_t count = 0;
  std::uint64_t pixels = 0;
  for (const auto& draw : draws) {
    if (!draw.scene) continue;
    if (auto ok = renderer_validate_image_draw(draw); !ok) return std::unexpected(ok.error());
    if (!metal_resolve_clip(state.framebuffer_size, draw.clip_rect, draw.clip_stack).visible) continue;
    if (std::ranges::any_of(std::span{requests}.first(count), [&](const ImageDraw* other) {
          return other->scene == draw.scene && other->asset.pixel_width == draw.asset.pixel_width &&
                 other->asset.pixel_height == draw.asset.pixel_height;
        })) continue;
    pixels += std::uint64_t(draw.asset.pixel_width) * draw.asset.pixel_height;
    if (count == capacity || pixels > 16ull * 1024 * 1024) {
      return std::unexpected(Error{ErrorCode::invalid_argument, "Metal scene target budget exceeded"});
    }
    requests[count++] = &draw;
  }
  return count;
}

// Reserve exact hits before recycling same-size textures for changed cameras.
// All encoders use tracked resources on one ordered queue. The command buffer
// retains in-flight attachments even when a later frame drops its cache entry.
void assign(MetalSceneTargets& cache, const Requests& requests, MetalSceneTargets& next) {
  std::array<bool, capacity> used{};
  enum class Match { snapshot, atlas, size };
  for (auto match : {Match::snapshot, Match::atlas, Match::size}) {
    for (std::size_t i = 0; i < next.size(); ++i) {
      if (next[i].color != nil) continue;
      const auto& draw = *requests[i];
      for (std::size_t j = 0; j < cache.size(); ++j) {
        if (used[j] || !fits(cache[j], draw)) continue;
        if (match == Match::snapshot && cache[j].source.lock() != draw.scene) continue;
        if (match == Match::atlas && cache[j].atlas_source.lock() != draw.scene->atlas) continue;
        next[i] = cache[j];
        next[i].render = match != Match::snapshot;
        next[i].atlas_upload = false;
        used[j] = true;
        break;
      }
    }
  }
  // Drop obsolete sizes before allocating replacements so the live cache
  // stays within the frame budget even when every extent changes.
  for (std::size_t j = 0; j < cache.size(); ++j)
    if (!used[j]) cache[j] = MetalSceneTarget{};
}

}  // namespace

Result<void> metal_encode_scene_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                       MetalFrameCommands& commands) {
  auto& cache = state.scenes;
  auto& next = commands.scene_targets;
  next.clear();
  if (cache.failed.exchange(false)) cache.committed.clear();
  Requests requests{};
  auto count = collect(state, commands.image_draws, requests);
  if (!count) return std::unexpected(count.error());
  if (!*count) return {};
  if (auto ok = metal_ensure_scene_pipeline(state, *requests.front()->scene); !ok) return ok;

  next.resize(*count);
  assign(cache.committed, requests, next);
  for (std::size_t i = 0; i < next.size(); ++i) {
    auto& target = next[i];
    if (target.color != nil && !target.render) continue;
    if (auto ok = metal_record_scene(buffer, state, target, *requests[i]); !ok) return ok;
    target.source = requests[i]->scene;
    target.render = true;
  }
  return {};
}

id<MTLTexture> metal_scene_texture(const MetalSceneTargets& targets, const ImageDraw& image) {
  for (const auto& target : targets) {
    if (fits(target, image) && target.source.lock() == image.scene) return target.color;
  }
  return nil;
}

void metal_publish_scene_passes(MetalSceneCache& cache, MetalSceneTargets& targets) {
  cache.committed.swap(targets);
  targets.clear();
  for (const auto& target : cache.committed) {
    if (auto scene = target.source.lock()) {
      if (target.atlas_upload) detail::SceneSubmission::record_texture_upload(*scene);
      if (target.render) detail::SceneSubmission::record_render(*scene);
      else detail::SceneSubmission::record_reuse(*scene);
    }
  }
}

}  // namespace cgpui
