#pragma once

#include "grid_css_internal.hpp"
#include "grid_css_fields_internal.hpp"
#include "grid_css_serialize_internal.hpp"

#include <array>
#include <utility>

namespace cgpui::grid_css {

struct Property {
  std::string text;
  bool assigned = false;
  bool important = false;
  bool bare_name = false;
  std::string wide;
  std::size_t order = 0;
  bool intrinsic_repeat = false;
};

// Retain row sizes and lines separately to compose a template after
// grid-template-areas has been set by a later declaration.
struct Values {
  bool computed;
  std::array<Property, field_count> fields;
  std::vector<std::string> row_sizes;
  std::vector<std::string> row_lines;
  std::vector<std::string> area_rows;
  bool explicit_rows = true;
  bool explicit_columns = true;

  void set(Field field, const Cursor& in, std::string text, bool bare = false);
  [[nodiscard]] const std::string& get(Field field) const;
};

[[nodiscard]] std::string read(const Values& values, const Fields& fields);
void related_values(std::string_view name, Cursor& in, Values& out, const Fields& fields);
void overflow_values(Cursor& in, Values& out, const Fields& fields);
void compute_overflow(Values& out, bool horizontal);
[[nodiscard]] std::string edges_text(const Values& values, const Fields& fields);
[[nodiscard]] Result<Values> parse_values(std::string_view source, GridCssContext context,
                                         bool computed, const Values* parent = nullptr);
void inherit_values(Values& child, const Values& parent);
[[nodiscard]] bool crosses_logical_mapping(const Values& values, const Fields& fields);
void resolve_logical_values(Values& values, const GridCssContext& context);
void value_property(std::string_view name, Cursor& in, Values& out);
void resolve_repeat_profile(Values& values, GridCssProfile profile);
void placement_values(std::string_view name, Cursor& in, Values& out, const Fields& fields);
void template_values(std::string_view name, Cursor& in, Values& out, const GridTemplate& grid);
void axis_value(Cursor& in, Values& out, Field field, bool with_areas = false);
void area_value(const GridTemplate& grid, const Cursor& in, Values& out);
[[nodiscard]] std::string lanes_text(const Values& values);
std::string lane_direction_text(const GridLaneStyle& style, bool track_first = false);
std::string parse_lane_direction(Cursor& in, GridLaneStyle& style, bool computed);
void lane_shorthand(Cursor& in, GridTemplate& grid, Values* out);
[[nodiscard]] std::string template_text(const Values& values, bool full);
[[nodiscard]] std::string placement_text(const Values& values, const Fields& fields);
[[nodiscard]] std::string math_text(Cursor& in);
[[nodiscard]] std::string ratio_value(Cursor& in, bool computed);
[[nodiscard]] std::string value_size(Cursor& in, bool computed);
[[nodiscard]] std::string lower(std::string_view name);
void join(std::string& text, const std::string& word);

} // namespace cgpui::grid_css
