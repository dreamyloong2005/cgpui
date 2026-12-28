#include "inspector_structure.hpp"

namespace {

std::string read(const std::string& path) {
  std::ifstream file(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  if (!file) throw std::runtime_error(path);
  return {std::istreambuf_iterator<char>(file), {}};
}

void recovery_boundaries() {
  using inspector_guard::check;
  check("examples/dock/desktop.hpp", 55, {"display_state(const Record&"}, {"lifecycle_state("});
  check("examples/dock/placement.cpp", 80, {"Desktop::display_state(", "lifecycle_state()"});
  check("tests/dock/drop_desktop.cpp", 65, {"delegate_.display_state("});
  check("tests/dock/deferred_placement_test.cpp", 205,
        {"ws.refresh_displays()", "ws.replace_panels(", "quiet_NaN()", "ws.pending_placement("});
  check("examples/dock/outputs.cpp", 65,
        {"Workspace::sample_displays(", "Desktop::ordered_displays(", "std::ranges::all_of(",
         "std::isfinite(", "DisplaySample::unavailable"}, {"desktop_.apply(", "schedule_repeating_timer("});
  check("examples/dock/desktop_linux.cpp", 150, {"x11::window_state(", "Desktop::display_state("});
  check("examples/dock/x11_window_state.hpp", 45, {"classify_state("}, {"xcb/"});
  check("examples/dock/x11_window_state.cpp", 80,
        {"xcb_get_window_attributes(", "XCB_MAP_STATE_VIEWABLE", "_NET_WM_STATE_HIDDEN",
         "_NET_WM_STATE_FULLSCREEN", "_NET_WM_STATE_MAXIMIZED_HORZ", "_NET_WM_STATE_MAXIMIZED_VERT",
         "bytes_after", "classify_state("}, {"xcb_configure_window(", "xcb_map_window("});
  check("examples/dock/recovery.cpp", 110,
        {"schedule_repeating_timer(750", "DisplaySample::unchanged", "Workspace::replace_panels("},
        {"desktop_.apply(", "request_display_state("});
  check("examples/dock/deferred_placement.cpp", 90,
        {"Workspace::place_windows(", "live->runtime_id", "placements_.erase(", "desktop_.display_state(",
         "pointer_captured", "desktop_.apply("},
        {"request_display_state(", "schedule_repeating_timer(", "++generation", "preview.reset("});
  check("examples/dock/profiles.cpp", 140, {"pending_placement(", "replace_panels("});
  check("examples/studio/input.cpp", 130, {"workspace.replace_panels("});
}

void content_boundaries() {
  using inspector_guard::check;
  check("include/cgpui/dock/host.hpp", 100, {"fallback_to_tabs(", "divider_focused()"}, {"PanelIme", "panels.hpp"});
  check("src/dock/paint.cpp", 90, {"DockHost::fallback_to_tabs(", "DockHost::divider_focused()", "focused_divider()"},
        {"examples/", "PanelIme"});
  check("examples/dock/scene.cpp", 135, {"builder.install(", "with_context(", "content->sync(",
        "Scene::sync_editors(", "synced_focus_"},
        {"dates/", "data_grid/", "markdown/"});
  check("examples/dock/panel_ime.hpp", 35, {"class PanelIme"}, {" { return ", "workspace.hpp"});
  check("examples/dock/panel_ime.cpp", 55, {"PanelIme::discard(", "ImeDeleteSurroundingText", "composed"},
        {"windows.h", "AppKit/", "src/", "dates/", "data_grid/", "markdown/"});
  for (const std::string sample : {"studio", "ledger_workbench"})
    check("examples/" + sample + "/panels.hpp", 95, {"dock::PanelIme"}, {"std::set<std::uint64_t>"});
}

} // namespace

int main() {
  try {
    for (const auto* base : {"core", "ui", "app", "renderer", "devtools"})
      if (read("packages/" + std::string(base) + "/mcpp.toml").contains("cgpui.dock")) return 1;
    if (read("include/cgpui/prelude.hpp").contains("dock/") ||
        read("examples/component_lab/mcpp.toml").contains("cgpui.dock")) return 2;
    for (const auto* leaf : {"layout", "session", "host", "persistence", "display"}) {
      auto header = read("include/cgpui/dock/" + std::string(leaf) + ".hpp");
      if (header.contains("internal.hpp") || header.contains("windows.h") ||
          header.contains("src/") || header.contains(" { return ") ||
          std::ranges::count(header, '\n') > 100) return 3;
    }
    for (const auto* unit : {"model", "validation", "layout", "session", "target",
                             "input", "keyboard", "paint", "persistence", "display"}) {
      auto code = read("src/dock/" + std::string(unit) + ".cpp");
      if (code.contains("windows.h") || code.contains("examples/") ||
          code.contains("cgpui/prelude") || std::ranges::count(code, '\n') > 210) return 4;
    }
    if (!read("src/dock/host_internal.hpp").contains("TabStrip") ||
        !read("src/dock/layout.cpp").contains("Splitter") ||
        !read("packages/dock/mcpp.toml").contains("src/dock/*.cpp") ||
        !read("examples/dock/mcpp.toml").contains("targets.lab_dock") ||
        !read("examples/dock/scene.cpp").contains("make_workspace(")) return 5;
    auto tests = read("tests/dock/mcpp.toml");
    for (const auto* name : {"model_test.cpp", "host_test.cpp", "persistence_test.cpp",
                             "workspace_test.cpp", "display_test.cpp", "recovery_test.cpp",
                             "deferred_placement_test.cpp", "x11_window_state_test.cpp",
                             "targets.lab_dock_probe", "restore_probe.cpp"})
      if (!tests.contains(name)) return 6;
    const auto manifest = read("examples/dock/mcpp.toml");
    if (!read("examples/dock/build.mcpp").contains("xcb-randr") ||
        !read(".github/actions/setup-phase-g-dependencies/action.yml").contains("libxcb-randr0-dev") ||
        !read("scripts/ci/linux-dependencies.sh").contains("xcb-randr")) return 11;
    for (const auto* name : {"desktop_win32.cpp", "desktop_linux.cpp", "x11_displays.cpp",
                             "x11_window_state.cpp", "desktop_macos.mm", "recovery.cpp", "outputs.cpp",
                             "deferred_placement.cpp", "panel_ime.cpp"})
      if (!manifest.contains(name) || read("examples/dock/" + std::string(name)).empty()) return 8;
    recovery_boundaries();
    content_boundaries();
    for (const auto* unit : {"desktop.hpp", "placement.cpp", "recovery.cpp", "workspace.cpp",
                             "deferred_placement.cpp", "outputs.cpp"}) {
      auto code = read("examples/dock/" + std::string(unit));
      for (const auto* include : {"windows.h", "xcb/", "AppKit/", "#if defined(_WIN32)"})
        if (code.contains(include)) return 9;
    }
    if (!read("src/platform/linux/x11/x11_application_windows.cpp").contains("WindowKind::floating") ||
        !read("src/platform/macos/macos_window_factory.mm").contains("WindowKind::floating") ||
        !read("tests/dock/native.cpp").contains("RendererBackend::metal") ||
        !read("tests/dock/restore_probe.cpp").contains("RestoreProbe::step(") ||
        !read("tests/dock/offscreen.layout").starts_with("CGPUI-DOCK 1 2") ||
        !read("tests/header_cleanliness/mcpp.toml").contains("dock_display_header_cleanliness"))
      return 10;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 7;
  }
}
