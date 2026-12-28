#pragma once

#include "flex_wpt_crash_columns.hpp"

namespace flex_wpt::crash_detail {

inline std::string fragmented_document(std::istream& in, cgpui::LayoutInput input) {
  using namespace cgpui;
  std::string style, height, container, leading, element, src, alt, trailing, event, op, replacement;
  float width;
  if (!(in >> style >> width >> height >> container >> leading >> element >> src >> alt >>
        trailing >> event >> op >> replacement) || width != 0 || height != "1vh" || container != "pre" ||
      element != "img" || src != "no-source" || alt != "no-alt" || event != "DOMContentLoaded" ||
      op != "add-alt" || replacement != "-")
    throw std::runtime_error("invalid fragmented mutation program");
  const auto css = css_detail::checked(parse_flex_style(style));
  if (!css.legacy_box || css.inline_flex || css.direction != FlexFlow::row)
    throw std::runtime_error("expected a legacy box");
  const auto viewport = input.constraints.max_size;
  if (!(viewport.width > 0 && viewport.height > 0) || !std::isfinite(viewport.width + viewport.height))
    throw std::runtime_error("missing multicol viewport");
  const auto extent = viewport.height / 100;
  // html and body establish nested column contexts. The pre is a legacy
  // flex container, not a third multicol container; img is inline replaced.
  const Columns html(viewport.width, width, 16, extent);
  const Columns body(std::max(0.f, html.width-16), width, 16, extent);
  FlexElement pre(css);
  pre.set_box_style(Style{}.with_preferred_size({0, extent}));
  auto wrapper = std::make_unique<PreformattedRun>(
      css_detail::decode(leading), css_detail::decode(trailing), extent);
  ColumnFlow flow{pre, *wrapper, body, {}};
  pre.append_child(std::move(wrapper));
  const auto old = flow.reflow(input);
  const auto count = flow.chain.size();
  flow.reflect(old, css_detail::decode(replacement));
  const auto current = flow.reflow(input);
  return "legacy fragmented remove-image retain-wrapper reconstruct reflow|" +
         std::to_string(count) + " " + std::to_string(old) + " " +
         std::to_string(flow.chain.size()) + " " + std::to_string(current);
}

} // namespace flex_wpt::crash_detail
