#include "panel.hpp"

#include "cgpui/ui/element_core.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/style_values.hpp"

#include <string>
#include <string_view>

namespace inspection {
using namespace cgpui;
using devtools::InspectionScope;
using devtools::InspectionSnapshot;
using devtools::InspectionStatus;
namespace {
constexpr Color dark = rgb(14, 20, 31);
constexpr Color card = rgb(28, 37, 54);
constexpr Color ink = rgb(230, 237, 249);
constexpr Color muted = rgb(168, 186, 211);
constexpr Color mint = rgb(99, 224, 190);
constexpr Color amber = rgb(255, 202, 120);

std::string_view state(InspectionStatus status) {
  switch (status) {
    case InspectionStatus::disabled: return "Disabled";
    case InspectionStatus::idle: return "Idle";
    case InspectionStatus::pending: return "Pending";
    case InspectionStatus::active: return "Active";
    case InspectionStatus::denied: return "Denied";
    case InspectionStatus::revoked: return "Revoked";
    case InspectionStatus::disconnected: return "Disconnected";
    case InspectionStatus::expired: return "Expired";
    case InspectionStatus::invalidated: return "Invalidated";
  }
  return "Unavailable";
}

std::string_view role(AccessibilityRole value) {
  switch (value) {
    case AccessibilityRole::generic: return "generic";
    case AccessibilityRole::label: return "label";
    case AccessibilityRole::button: return "button";
    case AccessibilityRole::text: return "text";
    case AccessibilityRole::text_input: return "text input";
    case AccessibilityRole::image: return "image";
    case AccessibilityRole::checkbox: return "checkbox";
    case AccessibilityRole::radio: return "radio";
    case AccessibilityRole::switch_control: return "switch";
    case AccessibilityRole::slider: return "slider";
    case AccessibilityRole::list_item: return "list item";
    case AccessibilityRole::menu_item: return "menu item";
    case AccessibilityRole::tab_list: return "tab list";
    case AccessibilityRole::tab: return "tab";
    case AccessibilityRole::tree: return "tree";
    case AccessibilityRole::tree_item: return "tree item";
    case AccessibilityRole::menu: return "menu";
    case AccessibilityRole::separator: return "separator";
    case AccessibilityRole::tooltip: return "tooltip";
  }
  return "unknown";
}
} // namespace

bool fits_consent(Size size) {
  return size.width >= 400 && size.height >= 220;
}

void paint_panel(PaintList& list, Size size, InspectionStatus status,
                 const InspectionSnapshot* snapshot, InspectionScope scope, bool waiting) {
  if (size.width <= 0 || size.height <= 0) return;
  list.fill_rect({{}, size}, dark);
  const auto line = [&](float y, std::string_view text, Color color = ink, float x = 28) {
    if (size.width > x + 16 && y + 20 <= size.height)
      list.fill_text({{x, y}, {size.width - x - 16, 20}}, color, text, {}, 14);
  };
  if (size.width < 320 || size.height < 220 || (status == InspectionStatus::pending && !fits_consent(size))) {
    if (status == InspectionStatus::active) line(8, "Esc to revoke", mint, 8);
    else if (status == InspectionStatus::pending) line(8, "Esc to deny", amber, 8);
    else {
      line(8, state(status), ink, 8);
      if (status != InspectionStatus::idle) return line(32, "Cannot resume", muted, 8);
    }
    return line(32, "Enlarge the window", muted, 8);
  }

  const bool tree = scope == InspectionScope::tree_and_statistics;
  list.fill_text({{20, 12}, {180, 30}}, ink, "Progress A", {}, 21);
  line(17, state(status), status == InspectionStatus::active ? mint : amber, size.width - 120);
  list.fill_rounded_rect({{16, 76}, {size.width - 32, size.height - 92}}, card, BorderRadii::all(9));
  if (status == InspectionStatus::idle) {
    if (waiting) return line(96, "Waiting for Progress A...", muted);
    line(46, "Request read-only access", muted, 20);
    line(96, "S     Statistics only", mint);
    line(128, "T     Tree + statistics", mint);
    return line(168, "Both require approval.", muted);
  }
  if (status == InspectionStatus::pending) {
    line(46, "Allow read-only access to Progress A?", amber, 20);
    line(88, tree ? "Scope: Tree + statistics" : "Scope: Statistics only");
    line(112, "Expires 30 seconds after the request.", muted);
    line(148, "Enter    Allow", mint);
    return line(172, "Esc       Deny", amber);
  }
  if (status != InspectionStatus::active) {
    line(46, "No access", muted, 20);
    return line(96, "This session cannot be resumed.");
  }

  line(46, tree ? "Tree + statistics" : "Statistics only", muted, 20);
  line(46, "Esc to revoke", mint, size.width - 120);
  if (!snapshot) return line(96, "Waiting for a frame...", muted);
  line(84, "Frame   " + std::to_string(snapshot->frame));
  line(106, "Paint commands   " + std::to_string(snapshot->paint_commands));
  line(128, "Submitted   " + std::to_string(snapshot->submitted_commands));
  if (!tree) return;

  line(154, "Node", muted);
  line(154, "Parent", muted, 100);
  line(154, "Role", muted, 186);
  float y = 176;
  for (std::size_t i = 0; i < snapshot->nodes.size() && y + 28 <= size.height - 16; ++i, y += 22) {
    const auto& node = snapshot->nodes[i];
    line(y, std::to_string(i), muted);
    line(y, node.parent ? std::to_string(*node.parent) : "-", muted, 100);
    line(y, role(node.role), mint, 186);
  }
}

} // namespace inspection
