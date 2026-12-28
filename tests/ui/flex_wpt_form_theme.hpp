#pragma once

#include "flex_wpt_controls.hpp"
#include "flex_wpt_fields.hpp"
#include "cgpui/ui/workbench_theme.hpp"

namespace flex_wpt {

// These widgets are deliberately unstyled in CGPUI. Supply the same local
// UA appearance in both documents, before layout. Authored backgrounds win.
inline Box form_skin(Box b) {
  const auto theme = cgpui::workbench_theme({});
  auto& s = b.style;
  if (!s.background_color) s.background_color = b.form.data.get("editor_em") ? theme.surface : theme.surface_alt;
  if (!s.foreground_color) s.foreground_color = theme.text;
  if (b.toggle_em) {
    s.border_color = theme.text_muted;
    s.border_width = {1, 1, 1, 1};
    // Radii above half the shorter side clamp to that half at paint time.
    if (b.radio) s.border_radius = {4096, 4096, 4096, 4096};
  }
  b.form.data.values.erase("form_skin");
  return b;
}

} // namespace flex_wpt
