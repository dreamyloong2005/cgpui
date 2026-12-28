#pragma once

#include "grid_wpt_controls.hpp"
#include "cgpui/ui/element_button_nodes.hpp"
#include "cgpui/ui/element_choice_nodes.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <iomanip>
#include <limits>

namespace grid_wpt {

// A text input without a size attribute has a natural width of 20
// characters. Supply that intrinsic measurement, not an authored width:
// the Grid must still resolve automatic minimums and stretch both axes.
class DefaultTextField final : private InputStorage, public cgpui::TextInputElement,
                               public cgpui::GridIntrinsicMeasurement {
 public:
  explicit DefaultTextField(cgpui::Style s) : TextInputElement(storage, std::move(s)) {}

  float grid_min_content_width(cgpui::DpiScale scale) const override {
    const auto& m = style().margin;
    const auto& p = style().padding;
    const auto run = cgpui::measure_text(std::string(20, '0'), font(), font_size(), scale);
    return m.left + p.left + run.logical_size.width + p.right + m.right;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    auto& limits = input.constraints;
    limits.min_size.width = std::clamp(grid_min_content_width(input.scale),
                                      limits.min_size.width, limits.max_size.width);
    return TextInputElement::layout(input);
  }

  std::optional<float> grid_baseline(cgpui::Size size, cgpui::DpiScale scale, bool, bool width) const override {
    if (width) return {};
    const auto& m = style().margin;
    const auto& p = style().padding;
    const auto line = cgpui::measure_text("0", font(), font_size(), scale).line_metrics;
    return (size.height + m.top + p.top - m.bottom - p.bottom - line.line_height) / 2 + line.baseline;
  }
};

inline std::string alignment_control(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 2)
    throw std::runtime_error("expected a single empty control");
  const auto& b = r.boxes.back();
  auto s = style_for(b).with_font_size(b.values.at("text_em"));
  s.font.family = "Arial";
  AnyElement item;
  if (b.get("checkbox") || b.get("radio")) {
    const auto kind = b.get("checkbox") ? ToggleControlKind::checkbox : ToggleControlKind::radio;
    item = std::make_unique<ToggleControlElement>(kind, "input", StyleState{.base=s}, false);
  } else if (b.get("button")) {
    item = std::make_unique<ButtonElement>("button", StyleState{.base=s});
  } else if (b.get("text_field")) {
    item = std::make_unique<DefaultTextField>(s);
  } else throw std::runtime_error("unknown control type");

  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10);
  Rect bounds;
  if (source.empty()) {
    if (!dynamic_cast<const ToggleControlElement*>(item.get()) || !(b.get("width") && b.get("height")))
      throw std::runtime_error("expected a fixed standalone toggle");
    const auto size = item->layout({}).size;
    bounds = item->layout_bounds().value();
    out << size.width << ' ' << size.height;
  } else {
    const auto& frame = r.boxes.front();
    GridElement root(checked(parse_grid_template(source, r.context)), {.base=style_for(frame)});
    configure(*item, b, checked(parse_grid_placement(b.css, r.context)));
    root.children().push_back(std::move(item));
    const auto size = root.layout_grid({}).box.size;
    bounds = root.children().front()->layout_bounds().value();
    out << size.width << ' ' << size.height;
    if (frame.get("inline_panel")) out << ' ' << root.block_baseline().value();
  }
  // The unfocused, empty UA control paints only its chrome. The paired
  // documents share that skin; compare the full border box, not the
  // margin box or an approximation of the platform-specific artwork.
  const auto& m = s.margin;
  out << ' ' << bounds.origin.x + m.left << ' ' << bounds.origin.y + m.top
      << ' ' << bounds.size.width - m.left - m.right << ' ' << bounds.size.height - m.top - m.bottom;
  return out.str();
}

} // namespace grid_wpt
