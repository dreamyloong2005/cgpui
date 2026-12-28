#pragma once

#include "cgpui/renderer/renderer_commands.hpp"

namespace cgpui {

bool valid_offscreen_draw(Rect bounds, ImageAssetId id, ImageSamplingMode sampling);

} // namespace cgpui
