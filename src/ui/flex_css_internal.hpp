#pragma once

#include "cgpui/ui/flex_css.hpp"
#include "grid_css_value_internal.hpp"

#include <array>

namespace cgpui::flex_css {

using grid_css::Cursor;
using grid_css::Kind;
using grid_css::lower;
using grid_css::number;
using grid_css::Failure;

enum Field {
  grow, shrink, basis, direction, wrap, order, align_items, align_self,
  align_content, justify_content, row_gap, column_gap, display, position,
  min_width, min_height, box_sizing, visibility, writing_mode, bidi, text_orientation, line_count,
  justify_self, text_overflow, floating, box_align, box_pack, box_orient, box_direction,
  box_flex, box_ordinal_group, count
};

struct Entry {
  std::string value;
  std::string wide;
  std::string pending; // Shorthand whose value requires custom property substitution.
  bool important = false;
  std::size_t offset = 0;
};

using Fields = std::vector<Field>;
struct Block {
  std::array<Entry, count> fields;
  bool computed = false;
  void set(Field field, const Cursor& in, std::string value);
  [[nodiscard]] std::string get(Field field) const;
  [[nodiscard]] std::string read(const Fields& fields) const;
};

[[nodiscard]] std::string canonical(std::string_view name);
[[nodiscard]] std::string_view name_of(Field field);
[[nodiscard]] Fields expand(std::string_view property);
[[nodiscard]] Block root_style(const GridCssContext& context);
void inherit_axes(GridCssContext& context, const Block& parent);
void blockify(Block& style, bool item);
[[nodiscard]] Result<Block> parse(std::string_view source, GridCssContext context,
                                  bool computed, const Block* parent = nullptr,
                                  bool recover = false);
void property(std::string_view name, Cursor& in, Block& block);
void legacy_property(Field field, Cursor& in, Block& block);
void legacy_style(const Block& block, FlexStyle& style);
void alignment(std::string_view name, Cursor& in, Block& block);
void flow(std::string_view name, Cursor& in, Block& block);
void lines(Cursor& in, Block& block);
void flexibility(std::string_view name, Cursor& in, Block& block);
std::string basis_text(Cursor& in, bool computed);
FlexBasis read_basis(std::string_view text);
std::string keyframe(std::string_view source, GridCssContext context, const Block& parent, Field field);
std::string sample_size(std::string_view underlying, std::string_view from, std::string_view to,
                        bool add_from, bool add_to, double t, bool gap);
FlexAlign read_alignment(std::string_view text, bool& safe);
std::string length_text(Cursor& in, bool computed);
std::string expression_text(Cursor& in);
Error invalid(const Failure& failure);

} // namespace cgpui::flex_css
