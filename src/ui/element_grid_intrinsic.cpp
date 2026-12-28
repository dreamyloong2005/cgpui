#include "element_grid_layout_internal.hpp"
#include "element_grid_flex_box_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "element_flex_block_internal.hpp"

#include "cgpui/ui/element_animation.hpp"
#include "cgpui/ui/element_nodes.hpp"
#include "cgpui/ui/grid_fieldset.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <cctype>

std::optional<float> cgpui::GridIntrinsicMeasurement::grid_baseline(
    Size, DpiScale, bool, bool) const {
  return {};
}

std::optional<float> cgpui::GridIntrinsicMeasurement::grid_alignment_baseline(
    Size size, DpiScale scale, bool last, bool width, GridBaselineKind) const {
  return grid_baseline(size, scale, last, width);
}

namespace cgpui::grid_detail {

const Element* unwrap(const Element* e, bool animations) {
  while (e) {
    if (auto* a = dynamic_cast<const AnimationElement*>(e)) {
      if (!animations) return e;
      e = a->child();
    } else if (auto* field = dynamic_cast<const GridFieldsetElement*>(e)) e = &field->content();
    else if (auto* c = dynamic_cast<const ClickElement*>(e)) e = c->child();
    else if (auto* p = dynamic_cast<const PointerElement*>(e)) e = p->child();
    else if (auto* f = dynamic_cast<const FocusableElement*>(e)) e = f->child();
    else if (auto* k = dynamic_cast<const KeyElement*>(e)) e = k->child();
    else if (auto* w = dynamic_cast<const WindowControlAreaElement*>(e)) e = w->child();
    else break;
  }
  return e;
}

const Style* box_style(const Element* e) {
  if (auto* box = dynamic_cast<const StyledElement*>(e)) return &box->style();
  if (auto* flex = dynamic_cast<const FlexElement*>(e)) {
    if (auto* used = FlexBox::used(flex)) return used;
    return &flex->box_style();
  }
  if (auto* stack = dynamic_cast<const VerticalStackElement*>(e)) return &stack->box_style();
  if (auto* label = dynamic_cast<const LabelElement*>(e)) return &label->style();
  if (auto* text = dynamic_cast<const TextElement*>(e)) return &text->style();
  if (auto* button = dynamic_cast<const ButtonElement*>(e)) return &button->style_state().base;
  if (auto* toggle = dynamic_cast<const ToggleControlElement*>(e)) return &toggle->style_state().base;
  if (auto* slider = dynamic_cast<const SliderElement*>(e)) return &slider->style_state().base;
  if (auto* image = dynamic_cast<const ImageElement*>(e)) return &image->style_state().base;
  return nullptr;
}

namespace {

std::optional<TextMeasurement> text_metrics(const Element* e, DpiScale scale) {
  if (auto* l = dynamic_cast<const LabelElement*>(e))
    return measure_text(l->text(), l->font(), l->font_size(), scale);
  if (auto* t = dynamic_cast<const TextElement*>(e))
    return measure_text(t->display_text(), t->font(), t->font_size(), scale);
  return {};
}

} // namespace

bool stretches(GridAlign align, const Element* element, bool width) {
  const auto& sizes = element->grid_placement().limits;
  const auto keyword = width ? sizes.width_keyword : sizes.height_keyword;
  if (keyword != GridItemSizing::automatic) return keyword == GridItemSizing::stretch;
  const auto& m = element->grid_placement().auto_margins;
  if (width ? (m.left || m.right) : (m.top || m.bottom)) return false;
  if (width ? sizes.width : sizes.height) return false;
  if (align == GridAlign::stretch) return true;
  if (align != GridAlign::normal && align != GridAlign::safe_normal && align != GridAlign::automatic) return false;
  const auto* e = unwrap(element);
  if (dynamic_cast<const ImageElement*>(e)) return false;
  if (const auto* s = box_style(e)) {
    return width ? !s->percentage_size.width && s->preferred_size.width <= 0
                 : !s->percentage_size.height && s->preferred_size.height <= 0;
  }
  return !dynamic_cast<const FixedSizeElement*>(e);
}

float minimum_width(const Element* element, float maximum, DpiScale scale) {
  const auto* e = unwrap(element);
  if (auto* custom = dynamic_cast<const GridIntrinsicMeasurement*>(e))
    return std::min(maximum, positive(custom->grid_min_content_width(scale)));
  const auto* style = box_style(e);
  if (!style || style->preferred_size.width > 0) return maximum;
  // Intrinsic track sizing needs the flex line's minimum, not the width
  // of its unconstrained probe. Percentages are cyclic in this pass.
  if (const auto* flex = dynamic_cast<const FlexElement*>(e); flex && flex->css_style()) {
    const auto main = flex_detail::axes(*flex->css_style()).main;
    if (main.horizontal && main.inline_axis) {
      LayoutInput probe;
      probe.scale = scale;
      const auto low = flex_detail::nested_main_content(*flex, probe, main).minimum;
      const auto d = flex_detail::dimension(*flex, *style, main, flex_detail::indefinite);
      return std::min(maximum, std::clamp(low, d.low, d.high) + d.inset + d.margin.sum());
    }
  }
  // A ratio transfer can determine min-content even with an explicit
  // min-width. The latter sets the separate §12.5 minimum contribution.
  std::string_view text;
  std::string display;
  if (auto* label = dynamic_cast<const LabelElement*>(e)) text = label->text();
  else if (auto* t = dynamic_cast<const TextElement*>(e)) {
    display = t->display_text();
    text = display;
  } else return maximum;
  const auto metrics = text_metrics(e, scale);
  float longest = 0, word = 0;
  for (const auto& c : metrics->grapheme_columns) {
    const auto cluster = text.substr(c.byte_start, c.byte_end - c.byte_start);
    if (!cluster.empty() && std::isspace(static_cast<unsigned char>(cluster.front()))) {
      word = 0;
    } else {
      word += c.advance;
      longest = std::max(longest, word);
      if (cluster == "-") word = 0;
    }
  }
  return std::min(maximum, resolve_stack_box({longest, 0}, *style, {}).outer.width);
}

std::optional<float> text_baseline(const Element* e, Size size, DpiScale scale, bool last) {
  const auto metrics = text_metrics(e, scale);
  if (!metrics) return {};
  const auto& s = *box_style(e);
  const auto& line = metrics->line_metrics;
  if (last) return size.height - s.margin.bottom - s.padding.bottom -
                   (line.line_height - line.baseline);
  return s.margin.top + s.padding.top + line.baseline;
}

} // namespace cgpui::grid_detail
