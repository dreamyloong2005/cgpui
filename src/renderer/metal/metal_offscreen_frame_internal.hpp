#pragma once

#include "cgpui/core/error.hpp"

#import <Metal/Metal.h>

namespace cgpui {
struct MetalFrameCommands;
struct MetalRendererState;

Result<void> metal_encode_offscreen_passes(id<MTLCommandBuffer> buffer, MetalRendererState& state,
                                           MetalFrameCommands& commands);

} // namespace cgpui
