#include "metal_filter_internal.hpp"
#include "../filter_submission_internal.hpp"

namespace cgpui {
namespace {

Result<void> encode_axis(id<MTLCommandBuffer> buffer, id<MTLRenderPipelineState> pipeline,
                         id<MTLTexture> input, id<MTLTexture> result,
                         const detail::FilterConstants& weights) {
  MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
  pass.colorAttachments[0].texture = result;
  pass.colorAttachments[0].loadAction = MTLLoadActionDontCare;
  pass.colorAttachments[0].storeAction = MTLStoreActionStore;
  id<MTLRenderCommandEncoder> encoder = [buffer renderCommandEncoderWithDescriptor:pass];
  if (encoder == nil)
    return std::unexpected(Error{ErrorCode::frame_acquisition_failed, "Metal filter encoder creation failed"});
  [encoder setRenderPipelineState:pipeline];
  [encoder setFragmentBytes:&weights length:sizeof(weights) atIndex:0];
  [encoder setFragmentTexture:input atIndex:0];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
  [encoder endEncoding];
  return {};
}

} // namespace

Result<void> metal_record_filter(id<MTLCommandBuffer> buffer, id<MTLRenderPipelineState> pipeline,
                                 const MetalFilterTarget& target, const ImageFilter& filter) {
  auto first = encode_axis(buffer, pipeline, target.source, target.scratch,
                           detail::FilterSubmission::constants(filter, false));
  if (!first) return first;
  return encode_axis(buffer, pipeline, target.scratch, target.output,
                     detail::FilterSubmission::constants(filter, true));
}

} // namespace cgpui
