#pragma once

#include "cgpui/renderer/renderer_frame.hpp"

#include <functional>

namespace lab::filters {

enum class Capture { pixels, none, reject };

bool submit(cgpui::Renderer& renderer, const std::function<void(cgpui::RenderFrame&)>& draw,
            Capture capture = Capture::pixels);

} // namespace lab::filters
