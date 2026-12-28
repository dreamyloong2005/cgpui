#pragma once

#include "cgpui/renderer/renderer_backend_info.hpp"
#include "cgpui/ui/runtime_ids.hpp"

namespace cgpui::devtools { struct LiveError; }
namespace inspector { struct Reload; }

namespace shader_probe {

[[nodiscard]] bool expected_rejection(bool reject_target, const cgpui::devtools::LiveError& error,
                                      cgpui::RendererBackend backend, cgpui::WindowRuntimeId root,
                                      cgpui::WindowRuntimeId other);
[[nodiscard]] bool rejected_reload(bool reject_target, const inspector::Reload& reload);

} // namespace shader_probe
