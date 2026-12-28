#pragma once

#include "cgpui/renderer/renderer_frame.hpp"

namespace lab::filters {
class Retirement;

bool sequence(cgpui::Renderer& renderer, cgpui::Size size, Retirement& audit);

} // namespace lab::filters
