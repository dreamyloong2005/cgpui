#pragma once
#include "dx12_draw_commands_internal.hpp"

namespace cgpui {
// On success, whether any pending image addresses an offscreen pass rather than a bitmap.
Result<bool> dx12_validate_image_request_identities(std::span<const Dx12DrawCommand> draws);
} // namespace cgpui
