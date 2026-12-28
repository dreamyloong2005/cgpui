#include "../../examples/pdf/scene.hpp"
#include "cgpui/pdf/pdfium.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using enum pdf::SelectionPhase;
  using namespace std::chrono_literals;
  const auto library = lab::pdf::environment("CGPUI_PDFIUM");
  const auto fixture = lab::pdf::environment("CGPUI_PDF_FIXTURE");
  if (library.empty() || fixture.empty()) {
    std::cout << "No PDFium fixture pair configured; skipping the real PDFium keyboard selection test.\n";
    return 0;
  }
  CHECK(library.is_absolute() && fixture.is_absolute());

  // Read the atlas independently, before the scene starts its own worker.
  // Only the two outer endpoints are trimmed to glyphs. Preserve unboxed
  // whitespace inside the range, plus one LF at every page transition.
  std::array<std::string, 8> expected;
  std::string ninth;
  {
    auto reference = pdf::make_pdfium_provider(library);
    CHECK(reference && (*reference)->open(fixture) && (*reference)->page_count() == 300);
    std::string prefix;
    for (unsigned i = 0; i <= expected.size(); ++i) {
      const auto layer = (*reference)->text_layer(i);
      CHECK(layer && !layer->boxes.empty() && layer->text.contains("CGPUI Page " + std::to_string(i + 1)));
      const auto first = layer->boxes.front().begin, last = layer->boxes.back().end;
      CHECK(first < last && last <= layer->text.size());
      if (i == expected.size()) {
        ninth = layer->text.substr(first, last - first);
        break;
      }
      const auto start = i ? 0 : first;
      expected[i] = prefix + layer->text.substr(start, last - start);
      prefix += layer->text.substr(start);
      prefix += '\n';
    }
  }

  TestApp app;
  FrameObserver observer(app);
  auto scene = std::make_unique<lab::pdf::Scene>(fixture, library);
  auto& reader = scene->reader;
  auto win = app.open_window(WindowOptions{}.size(960, 620), std::move(scene));
  win.dispatch_window_focus(true);
  const auto focused = [&](std::string_view name) {
    const auto frame = observer.latest(win);
    if (!frame) return false;
    const auto it = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return it != frame->nodes.end() && it->element_id &&
           it->element_id == win.input_state().keyboard_focus_element_owner;
  };
  const auto settle = [&] {
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    do {
      app.run_until_parked();
      const auto s = reader.status();
      if (!s.error.empty() || s.selection.phase == error) return false;
      if (s.ready && s.selection.phase != loading && !s.images.jobs.active && !s.images.jobs.queued)
        return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
  };
  constexpr KeyboardModifiers ctrl{.control = true}, cmd{.super = true}, shift{.shift = true};
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto selected = [&](unsigned first, unsigned last, const std::string& text) {
    if (!settle()) return false;
    const auto s = reader.status();
    const auto& pick = s.selection;
    return focused("PDF reader") && !win.input_state().pointer_captured &&
           s.page == last && pick.enabled && pick.phase == ready && pick.first_page == first &&
           pick.last_page == last && pick.rectangles && pick.bytes == text.size() && reader.selected_text() == text;
  };

  win.draw_frame();
  CHECK(settle() && focused("PDF reader") && reader.status().pages == 300);
  key('T');
  CHECK(reader.status().selection.enabled);
  key(114); // F3: the find field owns Select All and Copy while focused.
  CHECK(focused("PDF find") && win.dispatch_platform_event(TextInput{"query"}));
  key('A', ctrl);
  key('C', ctrl);
  CHECK(app.read_from_clipboard() == "query" && reader.status().selection.phase == idle);
  key(27);
  CHECK(focused("PDF reader"));

  key('A', ctrl);
  CHECK(selected(0, 0, expected[0]));
  key('C', ctrl);
  CHECK(app.read_from_clipboard() == expected[0]);
  for (unsigned page = 1; page < expected.size(); ++page) {
    key(34, shift);
    CHECK(selected(0, page, expected[page]));
  }
  key(34, shift); // A ninth page cannot advance the head or the view.
  CHECK(selected(0, 7, expected.back()));
  key('C', cmd);
  CHECK(app.read_from_clipboard() == expected.back());
  key(33, shift);
  CHECK(selected(0, 6, expected[6]));
  key(34, shift);
  CHECK(selected(0, 7, expected.back()) && app.read_from_clipboard() == expected.back());
  key(27);
  CHECK(reader.status().selection.phase == idle && reader.selected_text().empty());
  CHECK(app.write_to_clipboard("untouched"));
  key('C', ctrl);
  CHECK(app.read_from_clipboard() == "untouched");
  key(34);
  CHECK(settle() && reader.status().page == 8 && reader.status().selection.phase == idle);
  key('A', cmd);
  CHECK(selected(8, 8, ninth) && app.read_from_clipboard() == "untouched");
  key('C', cmd);
  CHECK(app.read_from_clipboard() == ninth);
  std::cout << "PDFium keyboard selection: pages=300 selected=8 bytes=" << expected.back().size() << '\n';
  return 0;
}
