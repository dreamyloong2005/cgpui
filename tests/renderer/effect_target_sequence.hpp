#pragma once

#include "cgpui/core/geometry.hpp"
#include "cgpui/renderer/effect_program.hpp"

#if defined(__APPLE__)
#include <functional>
#endif

namespace cgpui { class Renderer; }

namespace cgpui_test {

bool verify_effect_targets(cgpui::Renderer& renderer, cgpui::Size viewport,
                           const cgpui::EffectHandle& good, const cgpui::EffectHandle& wrong);

#if defined(__APPLE__)
bool with_effect_frame_pool(const std::function<bool()>& run);
#endif

} // namespace cgpui_test
