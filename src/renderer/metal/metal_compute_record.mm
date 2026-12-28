#include "metal_compute_internal.hpp"
#include "../compute_submission_internal.hpp"

namespace cgpui {

Result<void> metal_record_compute(id<MTLCommandBuffer> buffer, const MetalComputePipeline& pipeline,
                                  const MetalComputeTarget& target, const ComputePass& job) {
  const auto params = detail::ComputeSubmission::constants(job);
  static_assert(sizeof(params) == 32);
  id<MTLComputeCommandEncoder> compute = [buffer computeCommandEncoder];
  if (compute == nil)
    return std::unexpected(Error{ErrorCode::frame_acquisition_failed, "Metal compute encoder creation failed"});
  [compute setComputePipelineState:pipeline.kernel];
  [compute setBuffer:target.input offset:0 atIndex:0];
  [compute setBuffer:target.sums offset:0 atIndex:1];
  [compute setBytes:params.data() length:sizeof(params) atIndex:2];
  [compute dispatchThreadgroups:MTLSizeMake(job.groups, 1, 1)
          threadsPerThreadgroup:MTLSizeMake(job.program->group_size(), 1, 1)];
  [compute endEncoding];

  MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
  pass.colorAttachments[0].texture = target.output;
  pass.colorAttachments[0].loadAction = MTLLoadActionClear;
  pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 0);
  pass.colorAttachments[0].storeAction = MTLStoreActionStore;
  id<MTLRenderCommandEncoder> display = [buffer renderCommandEncoderWithDescriptor:pass];
  if (display == nil)
    return std::unexpected(Error{ErrorCode::frame_acquisition_failed, "Metal compute display encoder creation failed"});
  [display setRenderPipelineState:pipeline.display];
  [display setFragmentBuffer:target.sums offset:0 atIndex:0];
  [display setFragmentBytes:params.data() length:sizeof(params) atIndex:1];
  [display drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
  [display endEncoding];
  return {};
}

} // namespace cgpui
