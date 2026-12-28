#pragma once

#include "element_flex_css_internal.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

namespace cgpui::flex_detail {

struct Content { float minimum = 0, maximum = 0; bool inline_axis = false; };
[[nodiscard]] Content nested_main_content(const FlexElement& nested, LayoutInput input, Axis axis);
[[nodiscard]] std::optional<Content> table_content(Item& item, const Element* node, const Context& ctx,
                                                   std::optional<float> fixed);

struct Box {
  Size size;
  EdgeSizes margin;
  Size content;
  std::optional<float> min_inline;
};
[[nodiscard]] Size block_client(const Item& item, Axis main);
void block_probe(LayoutInput&, const FlexElement&, Size basis, bool vertical,
                 const Dimension& width, const Dimension& height);
[[nodiscard]] Box child_box(const Element&, Size basis, LayoutInput, bool vertical, float fit = indefinite);
[[nodiscard]] Size block_ratio(const Element& child, std::optional<float>& width,
                               std::optional<float>& height);
[[nodiscard]] float minimum_advance(const Element&, const Box&, float width, bool vertical);

[[nodiscard]] const StyledElement* plain_block(const Element* e);
[[nodiscard]] Content block_content(const StyledElement& block, Axis axis, float other,
                                    LayoutInput input);
struct ContainingBlock {
  std::optional<Rect> area;
  FlexWritingMode mode;
  bool rtl;
  float inline_basis = indefinite; // Parent's content box, independent of the positioned ancestor.
};
[[nodiscard]] ContainingBlock current_block(const Context&);
void establish_block(Context&, const FlexElement&, const ContainingBlock*, EdgeSizes padding);
[[nodiscard]] ContainingBlock descendant_area(const Element&, const Style&, Rect, ContainingBlock);
void layout_descendant(const Element&, LayoutInput, Point origin, ContainingBlock);
[[nodiscard]] Point positioned_origin(const Element&, const Box&, Rect, Point fallback);
[[nodiscard]] bool place_block(const Item& item, LayoutInput input, const Context& ctx, Point origin);
std::optional<float> atomic_baseline(const Item&, const Context&, Axis, bool last, bool probe);

} // namespace cgpui::flex_detail
