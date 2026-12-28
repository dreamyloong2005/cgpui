#pragma once

#include "flex_wpt_boxes.hpp"

namespace flex_wpt::crash_detail {

// No src, navigation, row definitions or nested frame children occur in
// these documents. A bare frame has a blank document and no intrinsic
// content. An empty outer frameset uses the document viewport as its
// preferred size. The parent FlexElement still performs real item sizing.
class FrameHost final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  FrameHost(cgpui::Style style, cgpui::Size viewport, bool set)
      : StyledElement(std::move(style)), viewport_(viewport), set_(set) {
    if (!set_) children().push_back(std::make_unique<cgpui::StyledElement>(cgpui::Style{}));
  }

  float grid_min_content_width(cgpui::DpiScale) const override {
    return set_ ? viewport_.width : style().padding.left + style().padding.right;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const auto& p = style().padding;
    const auto& border = style().border_width;
    const Size natural = set_ ? viewport_ : Size{p.left + p.right, p.top + p.bottom};
    const auto outer = constrain_size(natural, input.constraints);
    if (!set_) {
      const Size client{std::max(0.f, outer.width - p.left - p.right - border.left - border.right),
                        std::max(0.f, outer.height - p.top - p.bottom - border.top - border.bottom)};
      input.constraints = {client, client};
      auto& blank = *children().front();
      const auto result = blank.layout(input);
      blank.place_layout({{p.left + border.left, p.top + border.top}, result.size});
    }
    set_layout_bounds({{}, outer});
    return {.size=outer};
  }

 private:
  cgpui::Size viewport_;
  bool set_;
};

inline std::string frame_document(std::istream& in, cgpui::LayoutInput input) {
  using namespace cgpui;
  Size viewport;
  std::string declarations, op, tag, edge;
  float value;
  if (!(in >> viewport.width >> viewport.height >> declarations >> op >> tag >> edge >> value) ||
      !(viewport.width > 0 && viewport.width <= 8192 && viewport.height > 0 && viewport.height <= 8192) ||
      !(value >= 0 && value <= 4096) || (tag != "frame" && tag != "frameset") ||
      (op != "initial" && op != "append")) throw std::runtime_error("invalid frame document");
  const auto css = css_detail::checked(parse_flex_style(css_detail::decode(declarations)));
  FlexElement root(css);
  Style style;
  if (edge == "padding") style.padding = {value, value, value, value};
  else if (edge == "border-right") {
    style.border_width.right = value;
    style.border_color = rgb(255, 0, 0);
  } else if (edge != "none" || value) throw std::runtime_error("unknown frame edge");
  if (op == "append") {
    (void)root.layout(input);
    if (!root.children().empty()) throw std::runtime_error("expected empty insertion point");
  }
  auto item = std::make_unique<FrameHost>(style, viewport, tag == "frameset");
  auto* frame = item.get();
  root.append_child(std::move(item));
  const auto size = root.layout(input).size;
  const auto box = frame->layout_bounds().value().size;
  if (!std::isfinite(size.width + size.height + box.width + box.height) ||
      box.width < 2 * style.padding.left + style.border_width.right || box.height < 2 * style.padding.top)
    throw std::runtime_error("missing frame dimensions or decoration");
  if (tag == "frame" && (!frame->child() || !frame->child()->layout_bounds()))
    throw std::runtime_error("blank document did not receive a viewport");
  if (tag == "frameset" && (box.width <= style.border_width.right || box.height <= 0))
    throw std::runtime_error("viewport-sized frameset is empty");
  return op + " " + tag + (tag == "frame" ? " layout blank-document" : " layout viewport");
}

} // namespace flex_wpt::crash_detail
