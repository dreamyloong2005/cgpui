#include "session.hpp"

#include <iostream>

namespace inspector {
const ProgressEdits& Session::edits() const { return edits_; }

void Session::edit(cgpui::WindowRuntime& runtime, EditAction action) {
  if (!editing_enabled || !editing || controls_locked || timeline.active() || !live_ || !observer) return;
  if (action == EditAction::export_diff) {
    std::cout << edits_.diff() << '\n' << std::flush;
    edit_notice_ = std::cout ? "Diff sent to stdout" : "Export failed";
    return;
  }
  if (!edits_.change(edit_row, action)) return;
  edit_notice_.clear();
  edits_.publish(*live_, runtime, *observer);
}
} // namespace inspector
