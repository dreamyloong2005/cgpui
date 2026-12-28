#pragma once

#include "flex_wpt_fields.hpp"
#include "flex_wpt_run_font.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_content.hpp"

namespace flex_wpt {

// The model must outlive the control which borrows it.
struct InputValue {
  explicit InputValue(std::string value) : content(std::move(value)) {}
  cgpui::TextModel content;
};

class InputControl final : private InputValue, public cgpui::TextInputElement {
 public:
  InputControl(std::string value, cgpui::Style style)
      : InputValue(std::move(value)), TextInputElement(content, std::move(style)) {}
};

// A disengaged optional is a different kind of node. An engaged null
// pointer means the run was already inserted by the real append_text().
inline std::optional<cgpui::AnyElement> native_run(const Box& b, cgpui::FlexElement* owner,
                                                   std::vector<cgpui::Element*>& nodes) {
  using namespace cgpui;
  const auto& text = b.text;
  const bool generated = text.get("text_anonymous") != 0;
  const bool field = text.get("text_input") != 0;
  const bool label = text.get("text_label") != 0;
  if (!generated && !field && !label) return {};
  const auto em = text.get("text_em");
  auto value = ascii_run(text, "text_char_");
  if (value.empty() || !(em > 0 && em <= 256) || b.toggle_em || b.measure_baseline ||
      static_cast<int>(generated) + field + label != 1 || (!owner && !label && !b.measure_text))
    throw std::runtime_error("invalid native text leaf");
  if (generated) {
    inherit_run_font(owner, text);
    const auto size = owner->children().size();
    owner->append_text(value, text.get("text_pre") ? GridWhiteSpace::pre : GridWhiteSpace::normal);
    if (owner->children().size() != size + 1) throw std::runtime_error("merged or empty anonymous text");
    nodes.push_back(owner->children().back().get());
    return AnyElement{};
  }
  auto style = b.style.with_font(run_font(text)).with_font_size(em);
  AnyElement node;
  if (field) node = std::make_unique<InputControl>(std::move(value), std::move(style));
  else node = std::make_unique<LabelElement>(std::move(value), std::move(style));
  apply_box(*node, b);
  nodes.push_back(node.get());
  return std::optional<AnyElement>{std::move(node)};
}

} // namespace flex_wpt
