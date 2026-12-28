#include "cgpui/platform/platform.hpp"
#include "wayland_test_compositor.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace std::chrono_literals;
  test::WaylandTestCompositor compositor("surrounding-wire");
  CHECK(compositor.start());
  CHECK(setenv("WAYLAND_DISPLAY", compositor.socket_name().c_str(), 1) == 0);
  CHECK(setenv("CGPUI_LINUX_BACKEND", "wayland", 1) == 0);
  auto app = create_platform_application();
  CHECK(app);
  auto window = (*app)->create_window(
      WindowDescriptor{.title = "CGPUI Wayland surrounding text"},
      [](const PlatformEvent&) {});
  CHECK(window && (*window)->state().ime_text_input_support == ImeTextInputSupport::available);

  int marker = 0;
  const auto check = [&](const std::string& source, std::size_t cursor, std::size_t anchor,
                         std::string_view expected, int wire_cursor, int wire_anchor) {
    ++marker;
    (*window)->set_ime_text_input_placement(ImeTextInputPlacement{
        .rect = {{static_cast<float>(marker), 10}, {1, 16}},
        .byte_offset = cursor, .surrounding_text = source, .selection_anchor = anchor});
    const auto saved = (*window)->state().ime_text_input_placement;
    if (!saved || saved->surrounding_text != source || saved->byte_offset != cursor ||
        saved->selection_anchor != anchor) return false;

    // The compositor's commit flag latches on the first request. A fresh
    // rectangle follows each surrounding-text request on this connection.
    if (!compositor.wait_for_text_input_client_state_committed()) return false;
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    do {
      const auto wire = compositor.text_input_client_state();
      if (wire.cursor_rect && wire.cursor_rect->x == marker) {
        if (wire.enabled && wire.surrounding_text == expected &&
            wire.cursor == wire_cursor && wire.anchor == wire_anchor) return true;
        std::cerr << "case " << marker << ": bytes=" << wire.surrounding_text.size()
                  << " cursor=" << wire.cursor << " anchor=" << wire.anchor << '\n';
        return false;
      }
      std::this_thread::sleep_for(2ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
  };

  CHECK(check("a海b", 4, 1, "a海b", 4, 1));
  const std::string separated("a\0海", 5);
  CHECK(check(separated, 5, 5, "海", 3, 3));
  CHECK(check(separated, 1, 1, "a", 1, 1));
  CHECK(check(separated, 5, 0, "", 0, 0));

  // Reverse selection, with 1,998 bytes (666 characters) on either side.
  std::string left, right;
  for (int i = 0; i < 1000; ++i) {
    left += "山";
    right += "水";
  }
  const auto long_line = left + "🌊" + right;
  CHECK(check(long_line, 3000, 3004, long_line.substr(1002, 4000), 1998, 2002));
  // Only one byte of budget remains; neither adjacent scalar fits.
  const auto span = std::string(3999, 's');
  CHECK(check("山" + span + "水", 4002, 3, span, 3999, 0));
  CHECK(check(std::string(4096, 'x'), 0, 4096, "", 0, 0));
  CHECK(check(std::string(4096, 'x'), 4096, 4096, std::string(4000, 'x'), 4000, 4000));
  CHECK(check("done", 0, 2, "done", 0, 2));
  return 0;
}
