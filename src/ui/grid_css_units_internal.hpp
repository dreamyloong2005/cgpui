#pragma once

#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

[[nodiscard]] std::span<const Token> next_declaration(std::span<const Token>& tokens);
[[nodiscard]] bool is_important(std::span<const Token> block);
void item_writing(std::string_view name, Cursor& in, GridPlacement& placement);
void prepare_writing(GridCssContext& context, std::span<const Token> tokens);
void prepare_units(GridCssContext& context, std::span<const Token> tokens);

} // namespace cgpui::grid_css
