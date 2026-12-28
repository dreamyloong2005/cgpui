#pragma once

namespace cgpui {
class PaintList;
struct PaintSample;
namespace devtools { struct Preview; }
} // namespace cgpui

namespace inspector {
void paint_outline(cgpui::PaintList& list, const cgpui::devtools::Preview& preview,
                   const cgpui::PaintSample& sample);
} // namespace inspector
