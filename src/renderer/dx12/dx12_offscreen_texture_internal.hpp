#pragma once

#include "dx12_texture_realization_internal.hpp"

namespace cgpui {

// RGBA8 one-mip UI sampling resource. Only the producer knows the
// resource role and owns its RTV (when rendered rather than uploaded).
enum class Dx12OffscreenSource { upload, render, sampled_target };
Result<void> dx12_allocate_offscreen_texture(Dx12State& state, UINT width, UINT height,
                                              Dx12OffscreenSource source, Dx12NativeTexture& target);

} // namespace cgpui
