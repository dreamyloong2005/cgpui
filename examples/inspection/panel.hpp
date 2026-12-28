#pragma once

#include "cgpui/core/geometry.hpp"
#include "cgpui/devtools/inspection.hpp"

namespace cgpui {
class PaintList;
}

namespace inspection {

[[nodiscard]] bool fits_consent(cgpui::Size);
void paint_panel(cgpui::PaintList&, cgpui::Size, cgpui::devtools::InspectionStatus,
                 const cgpui::devtools::InspectionSnapshot* snapshot, cgpui::devtools::InspectionScope scope,
                 bool waiting);

} // namespace inspection
