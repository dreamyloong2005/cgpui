#pragma once

#include "dx12_image_batch_internal.hpp"

namespace cgpui {

// Called only after completion and a successful DIRECT list reset.
Result<void> dx12_record_offscreen_passes(Dx12State&, std::span<const Dx12DrawCommand>, Dx12OffscreenUsage);

} // namespace cgpui
