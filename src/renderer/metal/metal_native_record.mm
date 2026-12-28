#include "metal_renderer_internal.hpp"
#include "metal_external_internal.hpp"
#include "metal_external_observer_internal.hpp"
#include "metal_native_reuse_internal.hpp"
#include "../native_completion_observer_internal.hpp"

namespace cgpui {

Result<void> metal_record_native_passes(id<MTLCommandBuffer> buffer, const MetalNativeTargets& targets) {
  for (const auto& slot : targets) {
    if (slot.external) {
      metal_record_external_image(buffer, *slot.external);
      continue;
    }
    const auto& pass = *slot.pass;
    MTLRenderPassDescriptor* descriptor = [MTLRenderPassDescriptor renderPassDescriptor];
    descriptor.colorAttachments[0].texture = slot.output;
    descriptor.colorAttachments[0].loadAction = MTLLoadActionClear;
    descriptor.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
    descriptor.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTLRenderCommandEncoder> encoder = [buffer renderCommandEncoderWithDescriptor:descriptor];
    if (encoder == nil)
      return std::unexpected(Error{ErrorCode::frame_acquisition_failed, "Metal native pass encoder creation failed"});
    const MTLViewport viewport{0, 0, double(pass.width), double(pass.height), 0, 1};
    const MTLScissorRect scissor{0, 0, pass.width, pass.height};
    [encoder setViewport:viewport];
    [encoder setScissorRect:scissor];
    detail::NativeSubmission::record(pass, MetalNativeContext{
        (__bridge void*)buffer.device, (__bridge void*)encoder, (__bridge void*)slot.output,
        pass.width, pass.height});
    // Never inherit a callback's pipeline, viewport or scissor in the UI.
    [encoder endEncoding];
  }
  return {};
}

void metal_pin_native_passes(id<MTLCommandBuffer> buffer, const MetalFrameCommands& commands) {
  // Metal retains the attachments but knows nothing about C++ payloads.
  // Release them at completion, not when an autorelease pool drops the block.
  const auto& targets = commands.native_targets;
  std::size_t callbacks = 0, images = 0;
  for (const auto& slot : targets) {
    if (!slot.external) ++callbacks;
    else if (slot.external->texture) ++images;
  }
  if (!callbacks && !images) return;
  const auto pins = detail::metal_native_pins(targets);
  detail::NativeCompletionObserver::Report report;
  detail::MetalExternalObserver::Report imported;
  if (auto* observer = detail::NativeCompletionObserver::current; observer && callbacks)
    report = observer->record(callbacks, commands.capture_requested);
  if (auto* observer = detail::MetalExternalObserver::current; observer && images)
    imported = observer->record(images, commands.capture_requested);
  [buffer addCompletedHandler:^(id<MTLCommandBuffer> completed) {
    pins->fill({});
    if (report) report(completed.status == MTLCommandBufferStatusCompleted);
    if (imported) imported(completed.status == MTLCommandBufferStatusCompleted);
  }];
}

} // namespace cgpui
