#pragma once

#include "metal_external_batch_internal.hpp"

#import <Metal/Metal.h>

#include <span>
#include <vector>

namespace cgpui {
namespace detail { struct NativeDevice; }
struct MetalFrameCommands;

struct MetalNativeTarget {
  NativePass::Handle pass;
  __strong id<MTLTexture> output = nil;
  detail::MetalImport external;
};
using MetalNativeTargets = std::vector<MetalNativeTarget>;

struct MetalNativeCache {
  std::shared_ptr<detail::NativeDevice> owner;
  MetalNativeTargets committed;
  bool closed = false;
};

Result<void> metal_prepare_native_targets(id<MTLDevice> device, MetalNativeCache& cache,
                                          std::span<const NativePass::Handle> requests, MetalNativeTargets& targets);
Result<void> metal_record_native_passes(id<MTLCommandBuffer> buffer, const MetalNativeTargets& targets);
id<MTLTexture> metal_native_texture(const MetalNativeTargets& targets, const NativePass::Handle& pass);
bool metal_native_transparent(const MetalNativeTargets& targets, const NativePass::Handle& pass);
void metal_pin_native_passes(id<MTLCommandBuffer> buffer, const MetalFrameCommands& commands);
void metal_publish_native_passes(MetalNativeCache& cache, MetalNativeTargets& targets);
void metal_close_native_passes(MetalNativeCache& cache);

} // namespace cgpui
