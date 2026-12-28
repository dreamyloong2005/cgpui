#include "panel_ime.hpp"
#include "workspace.hpp"

#include <algorithm>

namespace lab::dock {
using namespace cgpui;

void PanelIme::retire(WindowRuntimeId window) {
  if (window.value) retired_.insert(window.value);
}

void PanelIme::prune(const Workspace& workspace) {
  std::erase_if(retired_, [&](auto id) {
    return std::ranges::none_of(workspace.windows, [id](const auto& item) { return item.second.value == id; });
  });
}

bool PanelIme::discard(const PlatformEvent& event, WindowRuntimeId window) {
  if (retired_.empty()) return false;
  // A replacement may delete surrounding text before its result. Keep
  // draining through that result, but let a fresh preedit start normally.
  if (std::holds_alternative<ImeDeleteSurroundingText>(event)) return retired_.contains(window.value);
  if (const auto* ime = std::get_if<ImeComposition>(&event))
    return retired_.erase(window.value) && ime->phase != ImeCompositionPhase::update;
  if (const auto* text = std::get_if<TextInput>(&event))
    return text->composed && retired_.erase(window.value);
  return false;
}

} // namespace lab::dock
