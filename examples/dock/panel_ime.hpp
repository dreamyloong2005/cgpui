#pragma once

#include "cgpui/core/events.hpp"
#include "cgpui/ui/runtime_ids.hpp"

#include <cstdint>
#include <set>

namespace lab::dock {

class Workspace;

// IME results identify a native window, not its former editor. One
// cancelled preedit must never consume a commit from a different window.
class PanelIme {
 public:
  void retire(cgpui::WindowRuntimeId window);
  void prune(const Workspace& workspace);
  [[nodiscard]] bool discard(const cgpui::PlatformEvent& event, cgpui::WindowRuntimeId window);

 private:
  std::set<std::uint64_t> retired_;
};

} // namespace lab::dock
