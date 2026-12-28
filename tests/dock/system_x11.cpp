#include "system_input.hpp"
#include "../../examples/dock/x11_desktop.hpp"

#include <cmath>
#include <cstdlib>
#include <dlfcn.h>
#include <filesystem>
#include <iostream>
#include <sys/socket.h>
#include <unistd.h>
#if __has_include(<xcb/xtest.h>)
#include <xcb/xtest.h>
#endif

namespace dock_test {
namespace {
using lab::dock::x11::reply;
using lab::dock::x11::Window;

// No XTEST or focus requests on the user's display, even on a failed launch.
// Verify the server behind the *actual application connection*, not DISPLAY.
bool private_server(xcb_connection_t* connection) {
  const auto* expected = std::getenv("CGPUI_DOCK_XVFB_PID");
  ucred peer{};
  socklen_t length = sizeof(peer);
  if (!expected || getsockopt(xcb_get_file_descriptor(connection), SOL_SOCKET, SO_PEERCRED,
                             &peer, &length) != 0 || length != sizeof(peer) ||
      peer.pid <= 1 || peer.uid != getuid() || std::to_string(peer.pid) != expected)
    return false;
  std::error_code ec;
  const auto dir = std::filesystem::path("/proc") / expected;
  if (std::filesystem::read_symlink(dir / "exe", ec).filename() != "Xvfb" || ec) return false;
  return std::filesystem::equivalent(dir / "cwd", ".", ec) && !ec;
}

std::optional<Window> window(const Record& source) {
  const auto surface = source.window->native_surface();
  const auto* x = std::get_if<cgpui::X11SurfaceHandle>(&surface);
  if (!x || !x->display || !x->window) return {};
  auto* c = static_cast<xcb_connection_t*>(x->display);
  if (!private_server(c)) return {};
  const auto id = static_cast<xcb_window_t>(x->window);
  const auto tree = reply(xcb_query_tree_reply(c, xcb_query_tree(c, id), nullptr));
  if (!tree) return {};
  return Window{c, id, tree->root, source.scale.value};
}

bool fake(Window w, uint8_t kind, uint8_t detail, int16_t x = 0, int16_t y = 0) {
#if __has_include(<xcb/xtest.h>)
  // No XTEST load or hard link for ordinary tests and applications.
  static auto* library = dlopen("libxcb-xtest.so.0", RTLD_NOW | RTLD_LOCAL);
  static const auto inject = library ? reinterpret_cast<decltype(&xcb_test_fake_input_checked)>(
      dlsym(library, "xcb_test_fake_input_checked")) : nullptr;
  if (!inject) return false;
  const auto cookie = inject(w.connection, kind, detail, XCB_CURRENT_TIME, w.root, x, y, 0);
  return !reply(xcb_request_check(w.connection, cookie));
#else
  std::cerr << "XTEST headers unavailable at build time\n";
  return false;
#endif
}

bool escape(Window w) {
  const auto* setup = xcb_get_setup(w.connection);
  const auto first = setup->min_keycode;
  const auto keys = reply(xcb_get_keyboard_mapping_reply(w.connection,
      xcb_get_keyboard_mapping(w.connection, first, setup->max_keycode - first + 1), nullptr));
  if (!keys || !keys->keysyms_per_keycode) return false;
  auto* symbols = xcb_get_keyboard_mapping_keysyms(keys.get());
  for (int i = 0; i < xcb_get_keyboard_mapping_keysyms_length(keys.get());
       i += keys->keysyms_per_keycode) {
    if (symbols[i] != 0xff1b) continue; // XK_Escape
    const auto code = static_cast<uint8_t>(first + i / keys->keysyms_per_keycode);
    return fake(w, XCB_KEY_PRESS, code) && fake(w, XCB_KEY_RELEASE, code);
  }
  return false;
}
} // namespace

const char* input_name() { return "xvfb-xtest"; }

bool active(const Record& source) {
  const auto w = window(source);
  if (!w) return false;
  const auto focus = reply(xcb_get_input_focus_reply(w->connection,
      xcb_get_input_focus(w->connection), nullptr));
  return focus && focus->focus == w->client;
}

bool captured(const Record& source) { return source.window->pointer_capture_state().captured; }

bool send(const Record& source, Input input, cgpui::Point p) {
  if (input == Input::close) return false;
  const auto w = window(source);
  if (!w) return false;
  auto* c = w->connection;
  if (input == Input::activate)
    return !reply(xcb_request_check(c, xcb_set_input_focus_checked(
        c, XCB_INPUT_FOCUS_POINTER_ROOT, w->client, XCB_CURRENT_TIME)));
  if (input == Input::escape) return active(source) && escape(*w);
  if (input == Input::up) return fake(*w, XCB_BUTTON_RELEASE, 1);
  const auto x = std::round(p.x * w->scale);
  const auto y = std::round(p.y * w->scale);
  if (!(x >= -32768 && x <= 32767 && y >= -32768 && y <= 32767)) return false;
  const auto pos = reply(xcb_translate_coordinates_reply(c, xcb_translate_coordinates(
      c, w->client, w->root, static_cast<int16_t>(x), static_cast<int16_t>(y)), nullptr));
  if (!pos || !pos->same_screen || !fake(*w, XCB_MOTION_NOTIFY, 0, pos->dst_x, pos->dst_y))
    return false;
  return input != Input::down || fake(*w, XCB_BUTTON_PRESS, 1);
}

} // namespace dock_test
