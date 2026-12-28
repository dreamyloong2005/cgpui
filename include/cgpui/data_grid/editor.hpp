#pragma once

#include "cgpui/data_grid/source.hpp"
#include "cgpui/ui/element_core.hpp"
#include "cgpui/ui/workbench_theme.hpp"

#include <memory>
#include <string>

namespace cgpui {

struct WindowRuntimeContext;

// One single-line draft, initially selected. Input rejects control characters
// and values over 65,536 UTF-8 bytes. Keep focus on the grid, not a recycled
// row. The host handles Enter/Esc outside composition and dismisses the
// editor before changing the active key or removing its cell. Keep it alive
// through handle_event, even when a clipboard callback dismisses it.
class GridEditor {
 public:
  GridEditor(GridKey key, std::string text);
  ~GridEditor();

  [[nodiscard]] GridKey key() const;
  // Excludes the uncommitted IME preedit. Do not submit while composing.
  [[nodiscard]] std::string text() const;
  [[nodiscard]] bool composing() const;

  // Use the visible cell rectangle after installing the grid's widget tree.
  void layout(Rect bounds, const WindowRuntimeContext& cx);
  void paint(PaintList& list, const WorkbenchTheme& theme) const;
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);
  // Clears the candidate placement and retires this draft from event routing.
  void dismiss(const WindowRuntimeContext& cx);

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui
