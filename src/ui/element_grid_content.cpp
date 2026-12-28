#include "cgpui/ui/grid_content.hpp"

#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_placement.hpp"
#include "cgpui/ui/grid_text.hpp"

#include <memory>
#include <utility>

namespace cgpui {

Result<std::vector<AnyElement>> make_grid_items(
    std::vector<GridContent> content, const GridTextFactory& text_factory) {
  return make_grid_items(std::move(content), text_factory, GridWhiteSpace::normal);
}

Result<std::vector<AnyElement>> make_grid_items(
    std::vector<GridContent> content, const GridTextFactory& text_factory, GridWhiteSpace mode) {
  std::vector<AnyElement> items;
  items.reserve(content.size());
  std::string pending;
  const auto flush = [&]() {
    auto text = grid_anonymous_text(pending);
    if (mode == GridWhiteSpace::pre && !text.empty()) text = std::move(pending);
    pending.clear();
    if (text.empty()) return true;
    AnyElement box = text_factory ? text_factory(std::move(text))
                                  : std::make_unique<LabelElement>(std::move(text));
    if (!box || box->position() != Position::relative) return false;
    box->set_grid_placement({});
    items.push_back(std::move(box));
    return true;
  };
  for (auto& child : content) {
    if (const auto* text = std::get_if<std::string>(&child)) {
      pending += *text;
      continue;
    }
    auto& element = std::get<AnyElement>(child);
    if (!element || !flush())
      return std::unexpected(Error{ErrorCode::invalid_argument, "invalid grid content box"});
    items.push_back(std::move(element));
  }
  if (!flush())
    return std::unexpected(Error{ErrorCode::invalid_argument, "invalid anonymous grid text box"});
  return items;
}

} // namespace cgpui
