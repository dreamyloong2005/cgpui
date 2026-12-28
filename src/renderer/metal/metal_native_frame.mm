#include "metal_native_internal.hpp"
#include "metal_external_internal.hpp"
#include "metal_native_reuse_internal.hpp"
#include "metal_depth_internal.hpp"
#include "../native_image_observer_internal.hpp"

namespace cgpui {

Result<void> metal_prepare_native_targets(id<MTLDevice> device, MetalNativeCache& cache,
                                          std::span<const NativePass::Handle> requests, MetalNativeTargets& targets) {
  if (cache.closed)
    return std::unexpected(Error{ErrorCode::invalid_argument, "Metal native passes require a live renderer"});
  if (auto ok = detail::NativeSubmission::bind(requests, RendererBackend::metal, cache.owner); !ok) return ok;
  detail::MetalExternalBatch batch;
  if (auto ok = metal_prepare_external_images(device, cache.committed, requests, batch); !ok) return ok;
  detail::metal_assign_native_targets(cache.committed, requests, targets);
  // Allocate the entire visible set before lending an encoder to any client.
  for (std::size_t i = 0; i < targets.size(); ++i) {
    auto& slot = targets[i];
    slot.external = std::move(batch.imports[i]);
    if (slot.external) {
      slot.output = nil;
      continue;
    }
    if (slot.output != nil) continue;
    slot.output = metal_depth_attachment(device, slot.pass->width, slot.pass->height, MTLPixelFormatRGBA8Unorm);
    if (slot.output == nil)
      return std::unexpected(Error{ErrorCode::renderer_initialization_failed, "Metal native pass allocation failed"});
    if (auto* observer = detail::NativeImageObserver::current)
      observer->native_texture(detail::NativeImage::output, (__bridge void*)slot.output);
  }
  return {};
}

id<MTLTexture> metal_native_texture(const MetalNativeTargets& targets, const NativePass::Handle& pass) {
  for (const auto& slot : targets) {
    if (slot.pass == pass)
      return slot.external ? (__bridge id<MTLTexture>)slot.external->texture : slot.output;
  }
  return nil;
}

bool metal_native_transparent(const MetalNativeTargets& targets, const NativePass::Handle& pass) {
  for (const auto& slot : targets)
    if (slot.pass == pass) return slot.external && !slot.external->texture;
  return false;
}

void metal_publish_native_passes(MetalNativeCache& cache, MetalNativeTargets& targets) {
  cache.committed.swap(targets);
  targets.clear();
  if (cache.owner) {
    if (cache.committed.empty()) cache.owner->prepare({});
    else cache.owner->commit();
  }
}

void metal_close_native_passes(MetalNativeCache& cache) {
  // Frames and completion blocks may outlive the facade, not its binding.
  cache.closed = true;
  cache.owner.reset();
  cache.committed.clear();
}

} // namespace cgpui
