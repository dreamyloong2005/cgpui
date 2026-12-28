#include "workspace.hpp"

namespace lab::dock {
using namespace cgpui;

Desktop::DisplayState Desktop::display_state(const Record& record) const {
  return record.window->lifecycle_state().display_state;
}

const Desktop& Workspace::desktop() const { return desktop_; }

const char* system_name(System system) {
  switch (system) {
    case System::win32: return "win32";
    case System::x11: return "x11";
    case System::wayland: return "wayland";
    case System::cocoa: return "cocoa";
    default: return "unavailable";
  }
}

bool Workspace::native_drop_available() const {
  return system == System::win32 || system == System::x11 || system == System::cocoa;
}

const WindowRuntimeRecord* Workspace::record(DockWindowId id) const {
  const auto found = windows.find(id);
  if (!runtime || found == windows.end()) return nullptr;
  const auto* live = runtime->window_runtime_record(found->second);
  return live && live->active && live->window ? live : nullptr;
}

std::optional<DockPreview> Workspace::outside(DockWindowId source, PanelId panel, Point p) const {
  const auto* from = record(source);
  if (!from) return {};
  const auto floating = content ? content->floating_size() : DockWindow{}.bounds.size;
  if (!native_drop_available()) return DockPreview{0, {}, {DockWindow{}.bounds.origin, floating}};
  const auto frame = desktop_.frame(*from);
  if (!frame) return {};
  const Point cursor = frame->client.to_desktop(p);
  const auto hit = desktop_.hit(*from, cursor);
  if (hit == frame->id) return {}; // local status bar or title bar, not a detach
  if (hit) {
    for (const auto& [id, runtime_id] : windows) {
      if (id == source) continue;
      const auto* other = record(id);
      if (!other) continue;
      const auto target = desktop_.frame(*other);
      if (!target || target->id != hit) continue;
      const auto* view = static_cast<const Scene*>(runtime->find_view(other->root_view_id));
      if (!view) return {};
      return view->host.hit_test(panel, target->client.from_desktop(cursor));
    }
  }
  return DockPreview{0, {}, {{cursor.x - 40, cursor.y - 16}, content ? floating : Size{560, 360}}};
}

} // namespace lab::dock
