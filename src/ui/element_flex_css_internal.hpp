#pragma once

#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_axes_internal.hpp"
#include "element_flex_lengths_internal.hpp"
#include "element_placement_observer_internal.hpp"

namespace cgpui::flex_detail {

constexpr float indefinite = std::numeric_limits<float>::infinity();

struct Sides {
  float before = 0, after = 0;
  bool auto_before = false, auto_after = false;
  [[nodiscard]] float sum() const { return before + after; }
};

struct Dimension {
  float low = 0, high = indefinite;
  std::optional<float> preferred;
  float inset = 0;
  float caption = 0;
  Sides margin;
  GridItemSizing keyword = GridItemSizing::automatic;
};

struct Item {
  Element* node;
  FlexItem props;
  Dimension main, cross;
  LengthItem lengths;
  FlexAlign align;
  bool safe = false;
  float main_size = 0, cross_size = 0; // Border boxes.
  float baseline = 0;
  float min_content = 0, max_content = 0;
  bool auto_cross = true, definite_main = false;
  float ratio = 0; // Main over cross.
  bool ratio_border_box = false, self_reversed = false, last_group = false;
  bool baseline_measured = false, cyclic_image_min = false;
  std::optional<float> table_cross;
};

struct Line {
  std::size_t begin = 0, end = 0;
  float cross = 0, first = 0, last = 0, first_span = 0, last_span = 0;
};

struct Context {
  LayoutInput input;
  const FlexStyle& style;
  Axes axes;
  Size definite, content;
  Point origin;
  float gap = 0, line_gap = 0;
  std::optional<Rect> positioned_area;
  FlexWritingMode positioned_mode = FlexWritingMode::horizontal_tb;
  bool positioned_rtl = false;
  FragmentSlots* fragments = nullptr;
  const PlacementScope* placement = nullptr;
};
[[nodiscard]] float extent(Size size, Axis axis);
[[nodiscard]] Size physical(Axis main, float primary, float secondary);
[[nodiscard]] Sides sides(EdgeSizes edges, Axis axis, GridAutoMargins automatic = {});
[[nodiscard]] bool self_reversed(const Context& ctx, const GridPlacement& placement);
[[nodiscard]] Dimension dimension(const Element& element, const Style& style, Axis axis,
                                  float basis, float inline_basis = indefinite,
                                  const EdgeSizes* resolved_padding = nullptr);
[[nodiscard]] Item measure(Element& child, const Context& ctx, float edge_basis = indefinite);
void transfer_ratio(const Item& item, Axis main, std::optional<float> fixed, float inline_basis,
                    float& minimum, float& content);
[[nodiscard]] float base_size(const Item& item, float available, float minimum, float content);
[[nodiscard]] float wrapped_extent(std::span<const Item> items, const Context& ctx);
void intrinsic_constraints(const FlexElement& root, Dimension& m, Dimension& c, LayoutInput input,
                           const Style& inherited);
void limit_cross(Item& item, const Context& ctx);
[[nodiscard]] float cross_room(const Context& ctx, const Dimension& d);
void child_percentage_basis(LayoutInput& input, const Item& item, const Context& ctx);
[[nodiscard]] float intrinsic_main(std::span<const Item> items, const Context& ctx, float available,
                                   GridItemSizing keyword);
[[nodiscard]] std::vector<Line> break_lines(std::span<const Item>, const Context&, bool struts = false);
[[nodiscard]] std::vector<Line> sized_lines(std::vector<Item>& items, const Context& ctx);
[[nodiscard]] float visible_intrinsic_main(std::span<const Item> items, const Context& ctx,
                                           float available, GridItemSizing keyword);
void size_line(std::span<Item> items, Line& line, const Context& ctx);
void place_absolute(Element& child, const Context& ctx);
using Baselines = std::array<std::optional<float>, 2>;
void align_baseline(Item& item, const Context& ctx);
[[nodiscard]] Baselines export_baselines(std::span<const Item> items, std::span<const Line> lines,
                                         const Context& ctx);
[[nodiscard]] LayoutOutput layout_css(const FlexElement& flex, LayoutInput input, const Style& inherited,
                                      Baselines& baselines, FragmentSlots& slots);

} // namespace cgpui::flex_detail
