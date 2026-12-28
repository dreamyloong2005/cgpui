#pragma once

#include "cgpui/renderer/renderer_frame_pixels.hpp"

namespace lab::filters {

bool compare(const cgpui::RendererFramePixels& capture, unsigned scale);
bool compare_replacement(const cgpui::RendererFramePixels& capture);

} // namespace lab::filters
