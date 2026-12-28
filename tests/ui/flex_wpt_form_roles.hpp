#pragma once

#include "flex_wpt_forms.hpp"

namespace flex_wpt::panel_detail {

struct FormRoles {
  std::ostringstream names;
  int editors = 0, buttons = 0;
  bool indicator = false;

  void observe(const cgpui::Element& element, const Box& b) {
    using namespace cgpui;
    if (dynamic_cast<const Editor*>(&element)) {
      names << (b.form.data.get("editor_rows") > 1 ? " textarea" : " text");
      ++editors;
    } else if (dynamic_cast<const ButtonElement*>(&element)) {
      names << " button";
      ++buttons;
    } else if (dynamic_cast<const OptionHost*>(&element)) names << " select";
    else if (dynamic_cast<const RangeInput*>(&element)) names << " range";
    else if (const auto* toggle = dynamic_cast<const ToggleControlElement*>(&element))
      names << (toggle->kind() == ToggleControlKind::checkbox ? " checkbox" : " radio");
    else if (dynamic_cast<const grid_wpt::AhemBox*>(&element)) {
      if (b.form.data.get("group_em")) names << " fieldset legend";
      else if (b.text.get("text_em")) names << " legend";
      else throw std::runtime_error("unidentified form label");
    }
  }
};

} // namespace flex_wpt::panel_detail
