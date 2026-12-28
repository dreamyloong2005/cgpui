#pragma once

#include "flex_wpt_anonymous.hpp"
#include "flex_wpt_form_labels.hpp"
#include "flex_wpt_form_wrappers.hpp"
#include "flex_wpt_form_theme.hpp"
#include "cgpui/ui/element_button_nodes.hpp"
#include "cgpui/ui/element_slider_nodes.hpp"

namespace flex_wpt {

// CSS Sizing §5.2.2. A cyclic percentage in the inline size of a
// compressible control resolves against zero for its min-content size.
struct Compressible : cgpui::GridIntrinsicMeasurement {
  explicit Compressible(const Box& b) : vertical(b.form.data.get("form_vertical") != 0) {
    const auto& limits = b.placement.limits;
    const auto& limit = vertical ? limits.height : limits.width;
    if (limit && limit->percent) minimum = limit->pixels;
  }
  bool vertical;
  float minimum = 0;
  float grid_min_content_width(cgpui::DpiScale) const override { return vertical ? 0.f : minimum; }
  std::optional<float> grid_min_content_height(cgpui::DpiScale) const override {
    return vertical ? std::optional<float>{minimum} : std::nullopt;
  }
};

class RangeInput final : public cgpui::SliderElement, public Compressible {
 public:
  explicit RangeInput(const Box& b)
      : SliderElement("", {.base=b.style}, 0, 100, 50, 1), Compressible(b), part(b.form.data.get("range_part")) {}

  cgpui::Rect observed() const {
    if (part == 1) return thumb_rect();
    if (part == 2) return track_rect();
    if (part != 0) throw std::runtime_error("invalid range observation");
    return layout_bounds().value();
  }
  float part;

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    auto& min = input.constraints.min_size;
    const auto& max = input.constraints.max_size;
    if (vertical) min.height = std::clamp(minimum, min.height, max.height);
    else min.width = std::clamp(minimum, min.width, max.width);
    return SliderElement::layout(input);
  }
};

class Editor final : private InputValue, public cgpui::TextInputElement, public Compressible {
 public:
  explicit Editor(const Box& b)
      : InputValue(ascii_run(b.form.data, "editor_char_")),
        TextInputElement(content, b.style.with_font({.family=ascii_run(b.form.data, "editor_family_")})
                                         .with_font_size(b.form.data.get("editor_em"))),
        Compressible(b), cols_(b.form.data.get("editor_cols")), rows_(b.form.data.get("editor_rows")),
        centered_(b.form.data.get("editor_centered") != 0) {
    if (!(cols_ > 0 && cols_ <= 4096 && rows_ > 0 && rows_ <= 4096))
      throw std::runtime_error("invalid editor dimensions");
  }

  std::optional<float> grid_baseline(cgpui::Size size, cgpui::DpiScale scale, bool, bool x) const override {
    if (!centered_ || x) return {};
    if (vertical || rows_ != 1) throw std::runtime_error("unsupported centered input");
    const auto metrics = cgpui::measure_text(text(), font(), font_size(), scale).line_metrics;
    return (size.height - metrics.line_height) / 2 + metrics.baseline;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    // HTML size/cols are character counts, not an authored CSS width.
    // Measure a native zero glyph without the CSS item max-width clamp.
    const auto m = cgpui::measure_text("0", font(), font_size(), input.scale);
    auto& min = input.constraints.min_size;
    const auto& max = input.constraints.max_size;
    const float advance = cols_ * m.logical_size.width, block = rows_ * m.line_metrics.line_height;
    min.width = std::clamp(vertical ? block : advance, min.width, max.width);
    min.height = std::clamp(vertical ? advance : block, min.height, max.height);
    return TextInputElement::layout(input);
  }

 private:
  float cols_, rows_;
  bool centered_;
};

inline cgpui::AnyElement form_control(const Box& b, int count) {
  using namespace cgpui;
  const auto& f = b.form;
  if (f.data.get("form_skin")) {
    auto painted = form_skin(b);
    if (count || b.flex) throw std::runtime_error("invalid skinned control");
    if (b.toggle_em) return toggle_control(painted.style, b.toggle_em, b.radio, false);
    return form_control(painted, count);
  }
  if (auto custom = label_control(b, count)) return custom;
  if (f.input_button) {
    if (count || b.text.values.empty()) throw std::runtime_error("missing button label");
    auto label = std::make_unique<grid_wpt::AhemBox>(measured_text(b.text), Style{});
    return std::make_unique<ButtonElement>("", StyleState{.base=b.style}, ClickHandler{}, std::move(label));
  }
  if (!f.data.get("range_em") && !f.data.get("editor_em")) return {};
  if (count || b.flex || !b.text.values.empty()) throw std::runtime_error("invalid input");
  if (f.data.get("range_em")) return std::make_unique<RangeInput>(b);
  return std::make_unique<Editor>(b);
}

} // namespace flex_wpt
