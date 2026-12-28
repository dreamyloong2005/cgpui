#include "grid_css_internal.hpp"
#include "grid_css_serialize_internal.hpp"

#include <utility>

namespace cgpui::grid_css {

using KindSize = GridItemSizing;
constexpr std::pair<std::string_view, KindSize> size_names[] = {
    {"min-content", KindSize::min_content}, {"max-content", KindSize::max_content},
    {"fit-content", KindSize::fit_content}, {"stretch", KindSize::stretch}};

void item_limit(std::string_view name, Cursor& in, GridPlacement& item) {
  const bool width = name.ends_with("width");
  const bool minimum = name.starts_with("min-"), maximum = name.starts_with("max-");
  auto& sizes = item.limits;
  auto& value = minimum ? (width ? sizes.min_width : sizes.min_height)
              : maximum ? (width ? sizes.max_width : sizes.max_height)
                        : (width ? sizes.width : sizes.height);
  value.reset();
  if (minimum) {
    if (item_minimum(in, item, width)) return;
  } else {
    auto& keyword = maximum ? (width ? sizes.max_width_keyword : sizes.max_height_keyword)
                            : (width ? sizes.width_keyword : sizes.height_keyword);
    keyword = KindSize::automatic;
    for (auto [key, kind] : size_names)
      if (in.take(key)) { keyword = kind; return; }
  }
  if (in.take(maximum ? "none" : "auto")) return;
  const auto size = length(in);
  value = size.kind == Track::Kind::percentage
      ? GridItemLimit{size.offset, size.value, size.calculation} : GridItemLimit{size.value};
}

std::string item_sizes_text(const GridPlacement& p) {
  auto text = item_minima_text(p);
  for (auto [key, kind] : size_names) {
    if (p.limits.width_keyword == kind) text.append(" width: ").append(key).append(";");
    if (p.limits.height_keyword == kind) text.append(" height: ").append(key).append(";");
    if (p.limits.max_width_keyword == kind) text.append(" max-width: ").append(key).append(";");
    if (p.limits.max_height_keyword == kind) text.append(" max-height: ").append(key).append(";");
  }
  const auto append = [&](const char* key, const std::optional<GridItemLimit>& size) {
    if (!size) return;
    text.append(key);
    if (size->calculation) text.append(size->calculation.css());
    else text.append(size_text(size->percent ? Track::percent(*size->percent, size->pixels)
                                             : Track::px(size->pixels)));
    text.append(";");
  };
  append(" min-width: ", p.limits.min_width);
  append(" min-height: ", p.limits.min_height);
  append(" max-width: ", p.limits.max_width);
  append(" max-height: ", p.limits.max_height);
  append(" width: ", p.limits.width);
  append(" height: ", p.limits.height);
  return text;
}
} // namespace cgpui::grid_css
