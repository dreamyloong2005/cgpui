#include "workspace.hpp"

#include "cgpui/dock/persistence.hpp"

#include <algorithm>
#include <fstream>

namespace lab::dock {
using namespace cgpui;
namespace {
namespace fs = std::filesystem;

std::optional<DockLayout> read_layout(const fs::path& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  const std::streamoff size = in.tellg();
  if (size < 0 || size > 512 * 1024) return {};
  std::string bytes(static_cast<std::size_t>(size), '\0');
  if (!in.seekg(0).read(bytes.data(), size)) return {};
  return decode_dock_layout(bytes);
}

bool save(const fs::path& path, const DockLayout& layout) {
  const auto bytes = encode_dock_layout(layout);
  std::error_code error;
  if (bytes.empty()) return false;
  auto temp = path;
  temp += ".tmp";
  std::ofstream out(temp, std::ios::binary | std::ios::noreplace);
  if (!out) return false;
  out << bytes;
  out.close();
  if (out) {
    fs::rename(temp, path, error);
    if (!error) return true;
  }
  fs::remove(temp, error);
  return false;
}

} // namespace

bool Workspace::accepts(const DockLayout& layout) const {
  const auto items = content ? content->tabs() : std::vector<TabItem>{};
  for (const auto& item : items)
    if (!item.closable && !layout.group_of(item.id)) return false;
  for (const auto& [id, node] : layout.nodes) {
    if (const auto* tabs = std::get_if<DockTabs>(&node)) {
      for (auto panel : tabs->panels)
        if (content ? std::ranges::find(items, panel, &TabItem::id) == items.end()
                    : !documents.contains(panel)) return false;
    }
  }
  return true;
}

void Workspace::prepare(WindowOptions& options) {
  std::error_code error;
  if (file.empty() || !fs::exists(file, error)) return;
  startup_ = read_layout(file);
  if (startup_) {
    if (!accepts(*startup_)) {
      startup_.reset();
      status = "Unknown panel; using default layout";
      return;
    }
    desktop_.prepare(options, startup_->windows.at(dock_main).bounds, nullptr);
  } else status = "Cannot restore layout";
}

DockLayout Workspace::snapshot() const {
  auto layout = session.layout();
  for (auto& [id, window] : layout.windows) {
    if (const auto* live = record(id)) {
      if (pending_placement(id, live->runtime_id) == PlacementTarget::restore ||
          desktop_.display_state(*live) != PlatformWindowDisplayState::normal) continue;
      if (auto frame = desktop_.frame(*live)) window.bounds = frame->bounds;
      else if (live->viewport_size.width > 0 && live->viewport_size.height > 0)
        window.bounds.size = live->viewport_size;
    }
  }
  return layout;
}

bool Workspace::load() {
  auto layout = read_layout(file);
  const bool restored = layout && restore(std::move(*layout));
  if (!restored) status = "Cannot restore layout";
  return restored;
}

bool Workspace::profile(const KeyboardKey& key) {
  if (key.action != KeyAction::pressed || !key.modifiers.control) return false;
  const auto code = key.key_code;
  if (code == 36 && key.modifiers.shift) {
    // Recover inaccessible windows even when the compositor owns placement.
    while (session.layout().windows.size() > 1)
      if (!session.return_window(session.layout().windows.rbegin()->first)) break;
    status = session.layout().windows.size() == 1 ? "Returned floating panels to main window"
                                                 : "Cannot return all floating panels";
  } else if (code == '0') {
    status = replace_panels(initial()) ? "Layout reset" : "Cannot reset layout";
  } else if (code == '1' || code == '2') {
    auto& slot = profiles_[code - '1'];
    if (key.modifiers.shift) {
      slot = snapshot();
      status = "Layout stored";
    } else if (!slot || !restore(*slot)) status = "Layout unavailable";
  } else if (code == 'S' || code == 'O') {
    if (file.empty()) status = "Pass --layout <file> to enable save/load";
    else if (code == 'O') load();
    else {
      std::error_code error;
      const bool exists = fs::exists(file, error);
      const auto previous = exists ? read_layout(file) : std::nullopt;
      const bool safe = !error && (!exists || (previous && accepts(*previous)));
      status = safe && save(file, snapshot()) ? "Layout saved" : "Cannot save layout";
    }
  } else return false;
  redraw();
  return true;
}

} // namespace lab::dock
