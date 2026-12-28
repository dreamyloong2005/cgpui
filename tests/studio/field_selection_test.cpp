// Real PDFium and local synthetic tiles. Windows, keystrokes and clipboard
// belong to TestApp; no desktop clipboard or media service is needed.
#include "../../examples/studio/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace lab::studio;
  using namespace std::chrono_literals;
  using enum pdf::SelectionPhase;
  const auto document = lab::pdf::environment("CGPUI_PDF_FIXTURE");
  const auto library = lab::pdf::environment("CGPUI_PDFIUM");
  if (document.empty() || library.empty()) {
    std::cout << "No PDFium fixture pair configured; skipping Studio PDF and map selection.\n";
    return 0;
  }
  CHECK(document.is_absolute() && library.is_absolute());
  Panels panels({document, library, {}});
  lab::dock::Workspace workspace(lab::dock::native_desktop(), &panels);
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(1200, 690), lab::dock::make_workspace(workspace));
  auto& map = panels.atlas.map;
  auto& reader = panels.book.reader;
  constexpr KeyboardModifiers ctrl{.control = true}, cmd{.super = true}, shift{.shift = true};
  const auto key = [](const TestAppWindow& window, unsigned code, KeyboardModifiers mods = {}) {
    window.dispatch_keystroke({.key_code = code, .modifiers = mods});
    if (window.active()) window.draw_frame();
  };
  const auto focused = [&](const TestAppWindow& window, std::string_view name) {
    const auto frame = observer.latest(window);
    const auto owner = window.input_state().keyboard_focus_element_owner;
    return frame && owner && std::ranges::any_of(frame->nodes, [&](const NodeSample& n) {
      return n.name == name && n.role != AccessibilityRole::tab && n.element_id == owner;
    });
  };
  const auto settle = [&] {
    const auto deadline = std::chrono::steady_clock::now() + 15s;
    do {
      app.run_until_parked();
      const auto s = reader.status();
      if (!s.error.empty() || s.selection.phase == error || !map.visible_error().empty()) return false;
      if (s.ready && s.selection.phase != loading && !s.images.jobs.active && !s.images.jobs.queued &&
          (!panels.ready(islands) || map.visible_ready())) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
  };

  w.dispatch_window_focus(true);
  w.draw_frame();
  w.simulate_resize({2400, 1380}, {2});
  key(w, '6', ctrl);
  CHECK(settle() && focused(w, "Map") && panels.owner(paper) == w.runtime_id());
  CHECK(reader.status().pages == 300 && !reader.status().page && !map.selected());
  const auto center = map.camera().center();
  const auto zoom = map.camera().zoom();
  key(w, 'N');
  CHECK(map.selected() == 1);
  key(w, 'N', shift);
  CHECK(map.selected() == 5 && reader.selected_text().empty());
  key(w, 9, ctrl);
  CHECK(focused(w, "PDF reader"));
  key(w, 'N');
  key(w, 'T');
  key(w, 'A', ctrl);
  CHECK(settle() && reader.status().selection.phase == ready);
  const std::string first(reader.selected_text());
  CHECK(first.contains("CGPUI Page 1") && !first.contains("CGPUI Page 2"));
  key(w, 34, shift);
  CHECK(settle() && reader.status().page == 1 && reader.status().selection.first_page == 0);
  const std::string both(reader.selected_text());
  CHECK(both.starts_with(first) && both.contains("CGPUI Page 2"));
  key(w, 'C', ctrl);
  CHECK(app.read_from_clipboard() == both && !reader.status().continuous);
  CHECK(map.selected() == 5 && map.camera().center() == center && map.camera().zoom() == zoom);

  // Detaching changes the window-local element ID and invalidates the
  // selection, but the reader keeps its page and selection mode.
  key(w, 'F', ctrl);
  CHECK(workspace.windows.size() == 2);
  auto child = app.window(workspace.windows.rbegin()->second).value();
  w.dispatch_window_focus(false);
  child.dispatch_window_focus(true);
  child.draw_frame();
  CHECK(settle() && panels.owner(paper) == child.runtime_id() && focused(child, "PDF reader"));
  CHECK(reader.status().selection.enabled && reader.status().selection.phase == idle && reader.selected_text().empty());
  key(child, 'A', cmd);
  CHECK(settle() && reader.status().page == 1 && reader.status().selection.phase == ready);
  const std::string second(reader.selected_text());
  CHECK(second.contains("CGPUI Page 2") && !second.contains("CGPUI Page 1") && both.ends_with(second));
  key(w, 'T');
  key(w, 'C', ctrl);
  CHECK(reader.status().selection.enabled && reader.selected_text() == second && app.read_from_clipboard() == both);
  key(child, 'C', cmd);
  CHECK(app.read_from_clipboard() == second);
  key(child, 'M', ctrl);
  w.dispatch_window_focus(true);
  w.draw_frame();
  CHECK(!child.active() && workspace.windows.size() == 1 && panels.owner(paper) == w.runtime_id());
  CHECK(settle() && reader.status().selection.phase == idle && reader.selected_text().empty());
  CHECK(focused(w, "PDF reader"));
  key(w, 'A', ctrl);
  CHECK(settle() && reader.selected_text() == second && map.selected() == 5);
  key(w, '3', ctrl);
  CHECK(!panels.owner(paper).value && !panels.owner(islands).value && !map.stats().visible);
  key(w, '6', ctrl);
  CHECK(settle() && focused(w, "Map") && reader.status().page == 1 && reader.selected_text().empty());
  CHECK(map.selected() == 5 && app.read_from_clipboard() == second && !panels.movie.ticking());
  std::cout << "Studio field selection: real PDFium, map, 200% TestApp, float and return\n";
  return 0;
}
