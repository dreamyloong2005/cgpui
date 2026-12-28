#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_words_internal.hpp"
#include "cgpui/ui/grid_text.hpp"

#include <algorithm>

namespace cgpui {
using flex_detail::AnonymousText;

void FlexElement::append_text(std::string_view text) {
  append_text(text, GridWhiteSpace::normal);
}

std::string FlexElement::take_spaces(std::size_t slot, GridWhiteSpace mode) {
  std::string result;
  if (spaces_.empty() || slot > spaces_.back().slot) return result;
  std::erase_if(spaces_, [&](const SpaceRun& space) {
    if (space.slot != slot || space.mode != mode) return false;
    result += space.text;
    return true;
  });
  return result;
}

void FlexElement::append_text(std::string_view text, GridWhiteSpace mode) {
  if (text.empty()) return;
  // A mode change ends a pending whitespace-only sequence.
  while (!spaces_.empty() && spaces_.back().slot == children_.size() && spaces_.back().mode != mode)
    spaces_.pop_back();
  auto* tail = children_.empty() ? nullptr : dynamic_cast<AnonymousText*>(children_.back().get());
  if (tail && tail->whitespace == mode) {
    children_.back() = std::make_unique<AnonymousText>(tail->source + std::string(text), mode, css_.has_value());
  } else if (!grid_anonymous_text(text).empty()) {
    auto raw = take_spaces(children_.size(), mode);
    raw.append(text);
    children_.push_back(std::make_unique<AnonymousText>(std::move(raw), mode, css_.has_value()));
  } else if (!spaces_.empty() && spaces_.back().slot == children_.size() && spaces_.back().mode == mode) {
    spaces_.back().text.append(text);
  } else {
    spaces_.push_back({children_.size(), mode, std::string(text)});
  }
}

std::unique_ptr<Element> FlexElement::remove_child(std::size_t index) {
  if (index >= children_.size()) return {};
  auto child = std::move(children_[index]);
  auto next = children_.erase(children_.begin() + static_cast<std::ptrdiff_t>(index));
  for (auto& space : spaces_) if (space.slot > index) --space.slot;
  auto* left = index ? dynamic_cast<AnonymousText*>(next[-1].get()) : nullptr;
  auto* right = next != children_.end() ? dynamic_cast<AnonymousText*>(next->get()) : nullptr;
  if (left && right && left->whitespace == right->whitespace) {
    const auto mode = left->whitespace;
    auto raw = left->source + take_spaces(index, mode) + right->source;
    next[-1] = std::make_unique<AnonymousText>(std::move(raw), mode, css_.has_value());
    children_.erase(next);
    for (auto& space : spaces_) if (space.slot > index) --space.slot;
  } else for (bool prefix : {false, true}) {
    const auto* run = prefix ? right : left;
    if (!run) continue;
    auto gap = take_spaces(index, run->whitespace);
    if (gap.empty()) continue;
    auto raw = prefix ? gap + run->source : run->source + gap;
    children_[prefix ? index : index-1] =
        std::make_unique<AnonymousText>(std::move(raw), run->whitespace, css_.has_value());
  }
  return child;
}

} // namespace cgpui
