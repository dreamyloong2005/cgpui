#include "grid_css_serialize_internal.hpp"
#include "grid_area_cells_internal.hpp"
#include "grid_css_legacy_internal.hpp"
#include "grid_css_overflow_internal.hpp"
#include "grid_css_writing_mode_internal.hpp"

namespace cgpui {
namespace {

using namespace grid_css;

std::string line(int number, const std::string& name) {
  if (name.empty()) return number ? std::to_string(number) : "auto";
  if (number) return std::to_string(number) + " " + escape(name);
  return escape(name);
}

std::string axis(const GridAxisPlacement& p, const std::string& area) {
  auto start = line(p.start, p.start_name.empty() && !p.start ? area : p.start_name);
  auto end = line(p.end, p.end_name.empty() && !p.end ? area : p.end_name);
  if ((p.explicit_span || p.span > 1 || !p.span_name.empty()) &&
      (start == "auto" || end == "auto")) {
    const int n = p.span == 1 && !p.span_name.empty() ? 0 : p.span;
    const bool first = start == "auto" && (end != "auto" || p.span_start);
    (first ? start : end) = "span " + line(n, p.span_name);
  }
  return start + " / " + end;
}

std::string gap(std::optional<float> px, std::optional<float> percent, const GridCalculation& calculation) {
  if (calculation) return calculation.css();
  if (percent) return size_text(GridTrack::percent(*percent, px.value_or(0)));
  return px ? size_text(GridTrack::px(*px)) : "normal";
}

std::string implicit(const std::vector<GridTrack>& tracks) {
  std::string text;
  for (const auto& track : tracks) {
    if (!text.empty()) text += ' ';
    text += size_text(track);
  }
  return text.empty() ? "auto" : text;
}

} // namespace

std::string grid_css::implicit_grid_css(const GridTemplate& g) {
  std::string text = "grid-auto-columns: " + implicit(g.auto_columns) +
                     "; grid-auto-rows: " + implicit(g.auto_rows) + "; grid-auto-flow: ";
  const bool column = g.flow == GridAutoFlow::column || g.flow == GridAutoFlow::column_dense;
  text += column ? "column" : "row";
  if (g.flow == GridAutoFlow::column_dense || g.flow == GridAutoFlow::row_dense)
    text += " dense";
  return text;
}

std::string serialize_grid_css(const GridTemplate& g) {
  std::string text = "grid-template-columns: " + track_text(g, true) +
                     "; grid-template-rows: " + track_text(g, false) +
                     "; grid-template-areas:";
  if (g.areas.empty()) text += " none";
  for (const auto& row : g.areas) text += " " + area_row_text(row);
  text += "; " + implicit_grid_css(g);
  text += "; gap: " + gap(g.row_gap, g.row_gap_percent, g.row_gap_calculation) + " " +
          gap(g.column_gap, g.column_gap_percent, g.column_gap_calculation) + "; place-items: " +
          alignment_text(g.align_items, g.unsafe_align_items, false) + " " +
          justify_items_text(g) +
          "; place-content: " + alignment_text(g.align_content, g.unsafe_align_content) + " " +
          alignment_text(g.justify_content, g.unsafe_justify_content) + ";";
  if (g.rtl) text += " direction: rtl;";
  if (g.lanes) text += lane_style_text(*g.lanes);
  if (g.writing_mode != GridWritingMode::horizontal_tb)
    text += " writing-mode: " + std::string(writing_mode_name(g.writing_mode)) + ";";
  text += container_sizes_text(g);
  if (const auto value = containment_value(g.containment, true); value != "none")
    text += " contain: " + value + ";";
  if (g.containment.container_type != GridSizeContainment::none)
    text += " container-type: " + container_type_value(g.containment.container_type) + ";";
  text += overflow_text(g.overflow);
  if (g.text_orientation == GridTextOrientation::upright) text += " text-orientation: upright;";
  if (g.text_orientation == GridTextOrientation::sideways) text += " text-orientation: sideways;";
  return text;
}

std::string grid_css::z_index_text(const GridPlacement& item) {
  return item.z_index ? std::to_string(*item.z_index) : "auto";
}

std::string serialize_grid_css(const GridPlacement& p) {
  std::string text = "grid-row: " + axis(p.row, p.area) + "; grid-column: " +
      axis(p.column, p.area) + "; order: " + std::to_string(p.order) + "; z-index: " + z_index_text(p) +
      "; place-self: " + alignment_text(p.align_self, p.unsafe_align_self, true) + " " +
      alignment_text(p.justify_self, p.unsafe_justify_self, true) + ";";
  text += edge_text(p);
  text += item_sizes_text(p);
  text += overflow_text(p.overflow);
  text += break_text(p.breaks);
  if (p.content_baseline == GridContentBaseline::first) text += " align-content: baseline;";
  if (p.content_baseline == GridContentBaseline::last) text += " align-content: last baseline;";
  if (p.text_orientation == GridTextOrientation::upright) text += " text-orientation: upright;";
  if (p.text_orientation == GridTextOrientation::sideways) text += " text-orientation: sideways;";
  if (p.text_orientation == GridTextOrientation::mixed) text += " text-orientation: mixed;";
  if (p.rtl) text += *p.rtl ? " direction: rtl;" : " direction: ltr;";
  if (p.aspect_ratio) text += " aspect-ratio: " + ratio_text(*p.aspect_ratio) + ";";
  if (p.writing_mode) text += " writing-mode: " + std::string(writing_mode_name(*p.writing_mode)) + ";";
  return text;
}

} // namespace cgpui
