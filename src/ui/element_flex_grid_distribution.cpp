#include "element_flex_root_box_internal.hpp"
#include "element_grid_alignment_internal.hpp"

namespace cgpui::flex_detail {

std::optional<FlexStyle> grid_distribution(const FlexElement& root, const grid_detail::ParentTracks* parent,
                                           Axis main, Axis cross) {
  if (!parent) return {};
  std::optional<FlexStyle> used;
  const auto apply = [&](Axis axis, FlexAlign authored, bool primary) {
    using A = FlexAlign;
    if (authored != A::normal && authored != A::baseline && authored != A::last_baseline) return;
    auto alignment = grid_detail::distribution_baseline(parent, root, axis.horizontal);
    if (alignment == GridAlign::automatic) return;
    if (!used) used = *root.css_style();
    const bool last = alignment == GridAlign::last_baseline;
    (primary ? used->justify_content : used->align_content) = last ? A::end : A::start;
    (primary ? used->safe_justify : used->safe_content) = last;
  };
  apply(main, root.css_style()->justify_content, true);
  apply(cross, root.css_style()->align_content, false);
  return used;
}

} // namespace cgpui::flex_detail
