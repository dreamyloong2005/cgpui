#pragma once

#include "cgpui/ui/runtime_rendering.hpp"

namespace cgpui {
namespace detail { struct FrameTransaction; }

// Runtime-only overload. Ordinary render_view callers never request readback.
Result<void> render_view(Renderer& renderer, View& view, Size viewport, DpiScale scale,
                         TextMeasurementCache* text, Color clear,
                         std::vector<WindowControlRegion>* controls, const ElementTree* tree,
                         FrameStatistics* statistics, detail::FrameTransaction* sample,
                         std::size_t paint_hint = 0);
} // namespace cgpui
