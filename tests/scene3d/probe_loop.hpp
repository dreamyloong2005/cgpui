#pragma once

#include "../support/native_probe_loop.hpp"
#include "cgpui/platform/platform_application.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace lab::scene3d::probe {

using native_probe::guard_probe_exit;
using native_probe::stop_platform_probe;
using native_probe::configure_probe_loop;

#if defined(__APPLE__)
void next_probe_frame(const cgpui::ViewContext&);
#else
inline void next_probe_frame(const cgpui::ViewContext& cx) { cx.request_render(); }
#endif

inline void stop_probe(const cgpui::ViewContext& cx) { stop_platform_probe(cx.application); }

} // namespace lab::scene3d::probe
