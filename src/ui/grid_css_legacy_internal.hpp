#pragma once

#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

[[nodiscard]] GridTemplate initial_template(const GridCssContext& context);
[[nodiscard]] bool legacy_justify(Cursor& in, GridTemplate& grid);
void resolve_legacy(Values& values, const GridCssContext& context, const Values* parent);
[[nodiscard]] std::string justify_items_text(const GridTemplate& grid);

} // namespace cgpui::grid_css
