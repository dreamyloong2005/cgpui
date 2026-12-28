#pragma once

#include "cgpui/core/geometry.hpp"

#import <Metal/Metal.h>

namespace cgpui {

// Shared G1/S3 attachment formats and load/store actions. Allocation observers
// and cache ownership remain with the requesting pass.
id<MTLTexture> metal_depth_attachment(id<MTLDevice> device, NSUInteger width, NSUInteger height,
                                      MTLPixelFormat format);
MTLRenderPassDescriptor* metal_depth_pass(id<MTLTexture> color, id<MTLTexture> depth, Color clear);

} // namespace cgpui
