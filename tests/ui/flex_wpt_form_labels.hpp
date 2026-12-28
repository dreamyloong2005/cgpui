#pragma once

#include "flex_wpt_anonymous.hpp"
#include "cgpui/ui/element_button_nodes.hpp"

namespace flex_wpt {

// A select with one unbroken option has the same native line metrics in
// both documents. A multiple select's display size defaults to four rows
// (HTML select display size); the normal closed control needs one row.
class OptionHost final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  explicit OptionHost(const Box& b)
      : StyledElement(b.style), em_(b.form.data.get("choice_em")),
        rows_(b.form.data.get("choice_multiple") ? 4 : 1),
        label_(ascii_run(b.form.data, "choice_char_")) {
    if (!(em_ > 0 && em_ <= 128)) throw std::runtime_error("invalid option font");
  }

  float grid_min_content_width(cgpui::DpiScale scale) const override { return natural(scale).width; }
  std::optional<float> grid_min_content_height(cgpui::DpiScale scale) const override { return natural(scale).height; }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    const auto size = cgpui::constrain_size(natural(input.scale), input.constraints);
    set_layout_bounds({{}, size});
    return {.size=size};
  }

  void paint(cgpui::PaintList& list) const override {
    StyledElement::paint(list);
    if (!label_.empty() && style().foreground_color) {
      const cgpui::FontDescriptor face{.family="Arial"};
      const auto run = cgpui::measure_text(label_, face, em_, list.scale());
      list.fill_text({layout_bounds().value().origin, run.logical_size}, *style().foreground_color, label_, face, em_);
    }
  }

 private:
  cgpui::Size natural(cgpui::DpiScale scale) const {
    const auto run = cgpui::measure_text(label_.empty() ? " " : label_, {.family="Arial"}, em_, scale);
    return {run.logical_size.width + em_, rows_ * run.line_metrics.line_height};
  }

  float em_;
  int rows_;
  std::string label_;
};

inline cgpui::AnyElement label_control(const Box& b, int count) {
  using namespace cgpui;
  const auto& data = b.form.data;
  if (!data.get("choice_em") && !data.get("empty_button_em") && !data.get("group_em")) return {};
  if (count || b.flex || !b.text.values.empty()) throw std::runtime_error("invalid labelled control");
  if (data.get("choice_em")) return std::make_unique<OptionHost>(b);
  if (const auto em = data.get("empty_button_em")) {
    auto strut = std::make_unique<LabelElement>(" ", Style{}.with_font_size(em));
    return std::make_unique<ButtonElement>("", StyleState{.base=b.style}, ClickHandler{}, std::move(strut));
  }

  // HTML fieldset: the first line of the anonymous content box provides
  // the external baseline, below the separate rendered legend.
  const float em = data.get("group_em");
  auto legend = ascii_run(data, "group_legend_"), content = ascii_run(data, "group_content_");
  if (legend.empty() || content.empty() || !(em > 0 && em <= 128))
    throw std::runtime_error("expected legend and fieldset text");
  const FontDescriptor face{.family="Times New Roman"};
  const auto a = measure_text(legend, face, em);
  const auto line = measure_text(content, face, em);
  // UA fieldset insets: 2px groove, .35em / .625em block padding,
  // .75em inline padding, and 2px padding on each side of the legend.
  const auto start = std::max(2.f, a.logical_size.height) + .35f * em;
  const auto height = start + line.logical_size.height + .625f * em + 2;
  const auto width = std::max(line.logical_size.width, a.logical_size.width + 4) + 1.5f * em + 4;
  const auto base = start + line.line_metrics.baseline;
  return std::make_unique<grid_wpt::AhemBox>(grid_wpt::baseline_box({}, width, height, base, base), b.style);
}

} // namespace flex_wpt
