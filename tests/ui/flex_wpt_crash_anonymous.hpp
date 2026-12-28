#pragma once

#include "flex_wpt_boxes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_text.hpp"

namespace flex_wpt::crash_detail {

// Legacy box children are not blockified like modern flex items. An
// inline-level image and the contiguous preformatted text share one
// anonymous block. Only this block owns the inline frames.
class PreformattedRun final : public cgpui::StyledElement {
 public:
  PreformattedRun(std::string leading, std::string trailing, float height)
      : StyledElement(cgpui::Style{}), height_(height) {
    using namespace cgpui;
    if (leading.size() < 2 || !leading.starts_with('\n') ||
        leading.find_first_not_of(' ', 1) != std::string::npos || trailing != "\n")
      throw std::runtime_error("expected preserved preformatted whitespace");
    const auto style = Style{}.with_font({.family="monospace"}).with_font_size(13);
    children().push_back(std::make_unique<LabelElement>(leading, style));
    children().push_back(fallback());
    children().push_back(std::make_unique<LabelElement>(trailing, style));
  }

  const cgpui::ImageElement& image() const {
    return dynamic_cast<const cgpui::ImageElement&>(*children().at(1));
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const auto& leading = dynamic_cast<const LabelElement&>(*children().front());
    const auto measured = measure_text(leading.text(), leading.font(), leading.font_size(), input.scale);
    LayoutInput loose{.scale=input.scale};
    const auto lines = wrap_text_measurement(measured, loose.constraints.max_size.width);
    if (lines.lines.size() != 2 || lines.lines.front().break_kind != TextWrapBreakKind::hard)
      throw std::runtime_error("missing hard break before image");
    const auto& line = lines.lines.back();
    const auto prefix = leading.layout(loose).size;
    const auto baseline = line.origin.y + line.metrics.baseline;
    auto exact = loose;
    exact.constraints.min_size.height = exact.constraints.max_size.height = height_;
    const auto size = image().layout(exact).size;
    image().place_layout({{line.size.width, baseline - size.height}, size});
    const auto& suffix = *children().back();
    (void)suffix.layout(loose);
    // A final LF terminates the current line; no additional strut follows.
    suffix.place_layout({{line.size.width + size.width, line.origin.y}, {0, line.size.height}});
    const auto box = constrain_size({prefix.width + size.width, prefix.height}, input.constraints);
    set_layout_bounds({.size=box});
    return {.size=box};
  }

  void add_alt(std::string alt, const cgpui::ImageElement& old) {
    if (alt_ || !alt.empty() || &image() != &old || !old.layout_bounds())
      throw std::runtime_error("unexpected image attribute change");
    alt_ = std::move(alt);
    auto removed = std::move(children().at(1));
    children().erase(children().begin()+1);
    children().insert(children().begin()+1, fallback());
    if (removed.get() != &old || &image() == &old || image().layout_bounds() || image().alt() != *alt_)
      throw std::runtime_error("image frame was not reconstructed");
  }

 private:
  cgpui::AnyElement fallback() const {
    using namespace cgpui;
    // A source-less image with absent OR empty alt has no text fallback.
    // Adding the reflected attribute reconstructs its replaced frame, not
    // the parent. No asset, fabricated icon or intrinsic size is supplied.
    return std::make_unique<ImageElement>(ImageElementKind::image, ImageSource{},
        StyleState{.base=Style{}.with_preferred_size({0, height_})}, std::nullopt, std::nullopt,
        alt_.value_or(""));
  }
  std::optional<std::string> alt_;
  float height_;
};

} // namespace flex_wpt::crash_detail
