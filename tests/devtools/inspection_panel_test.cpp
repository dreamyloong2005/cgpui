#include "../../examples/inspection/panel.hpp"
#include "cgpui/ui/element_core.hpp"
#include "cgpui/ui/paint.hpp"

#include <stdexcept>
#include <string>

namespace {
using namespace cgpui;
using Status = devtools::InspectionStatus;
using Scope = devtools::InspectionScope;

// Even if the caller accidentally supplies the previous tree, the viewer
// must enforce its own display limits after a revocation or scope change.
std::string labels(Status status, Scope scope, Size size = {560, 360}, bool waiting = false) {
  const devtools::InspectionSnapshot previous{
      7301, 8202, 9303, {{{}, AccessibilityRole::generic}, {0, AccessibilityRole::slider}}};
  PaintList list;
  inspection::paint_panel(list, size, status, &previous, scope, waiting);
  std::string text;
  for (const auto& command : list.commands()) {
    if (command.kind == PaintCommandKind::image) throw std::runtime_error("Unexpected image");
    if (command.kind == PaintCommandKind::text) text += command.text.content + "\n";
  }
  return text;
}
} // namespace

int main() {
  const auto tree = Scope::tree_and_statistics;
  for (const auto status : {Status::disabled, Status::idle, Status::pending, Status::denied,
                            Status::expired, Status::disconnected, Status::revoked, Status::invalidated}) {
    const auto text = labels(status, tree);
    if (text.empty() || text.contains("7301") || text.contains("8202") || text.contains("9303") ||
        text.contains("slider") || text.contains("generic")) return 1;
  }
  const auto limited = labels(Status::active, Scope::statistics);
  if (!limited.contains("7301") || !limited.contains("8202") || !limited.contains("9303") ||
      limited.contains("Role") || limited.contains("slider") || !limited.contains("Esc to revoke")) return 2;
  const auto full = labels(Status::active, tree);
  if (!full.contains("slider") || !full.contains("generic") || !full.contains("Parent")) return 3;
  const auto pending = labels(Status::pending, tree);
  if (!pending.contains("Progress A") || !pending.contains("Tree + statistics") ||
      !pending.contains("30 seconds") || !pending.contains("Enter") || !pending.contains("Deny")) return 4;
  const auto waiting = labels(Status::idle, tree, {560, 360}, true);
  if (!waiting.contains("Waiting") || waiting.contains("Request")) return 5;
  for (const auto size : {Size{350, 360}, Size{560, 215}}) {
    const auto small = labels(Status::pending, tree, size);
    if (small.contains("Enter") || !small.contains("Esc to deny")) return 6;
  }
  return 0;
}
