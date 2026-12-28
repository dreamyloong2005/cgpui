#include "x11_desktop.hpp"

#include <algorithm>
#include <cmath>

namespace lab::dock {
using namespace cgpui;
namespace {

std::optional<x11::Window> native(const Desktop::Record& record) {
  const auto surface = record.window->native_surface();
  const auto* handle = std::get_if<X11SurfaceHandle>(&surface);
  if (!handle || !handle->display || !handle->window || record.scale.value <= 0) return {};
  auto* c = static_cast<xcb_connection_t*>(handle->display);
  const auto id = static_cast<xcb_window_t>(handle->window);
  auto tree = x11::reply(xcb_query_tree_reply(c, xcb_query_tree(c, id), nullptr));
  if (!tree) return {};
  return x11::Window{c, id, tree->root, record.scale.value};
}

auto translate(x11::Window w, xcb_window_t from, xcb_window_t to, int x, int y) {
  auto* c = w.connection;
  return x11::reply(xcb_translate_coordinates_reply(c,
      xcb_translate_coordinates(c, from, to, x, y), nullptr));
}

class LinuxDesktop final : public Desktop {
 public:
  System system(const Record& r) const override {
    const auto surface = r.window->native_surface();
    if (std::holds_alternative<WaylandSurfaceHandle>(surface)) return System::wayland;
    return native(r) ? System::x11 : System::unavailable;
  }

  DisplayState display_state(const Record& r) const override {
    const auto surface = r.window->native_surface();
    if (const auto* x = std::get_if<X11SurfaceHandle>(&surface)) return x11::window_state(*x);
    return Desktop::display_state(r);
  }

  std::vector<DockDisplay> displays(const Record& r) const override {
    const auto w = native(r);
    if (!w) return {};
    auto result = x11::displays(*w);
    for (auto& output : result) output.backing_scale = w->scale;
    return result;
  }

  std::optional<Frame> frame(const Record& r) const override {
    const auto w = native(r);
    if (!w) return {};
    // ConfigureNotify may still be queued or parent-relative. Read client
    // geometry from the server, independently of the last rendered viewport.
    const auto size = xcb_get_geometry(w->connection, w->client);
    auto p = translate(*w, w->client, w->root, 0, 0);
    const auto g = x11::reply(xcb_get_geometry_reply(w->connection, size, nullptr));
    if (!p || !p->same_screen || !g || g->root != w->root || !g->width || !g->height) return {};
    const Size client_size{g->width / w->scale, g->height / w->scale};
    const Point client{p->dst_x / w->scale, p->dst_y / w->scale};
    Point origin{g->x / w->scale, g->y / w->scale};
    const auto border = 2.F * g->border_width / w->scale;
    Size decoration{border, border};
    auto outer = w->client;
    for (int depth = 0; depth < 8; ++depth) {
      const auto tree = x11::reply(xcb_query_tree_reply(w->connection,
          xcb_query_tree(w->connection, outer), nullptr));
      if (!tree || tree->root != w->root || !tree->parent) return {};
      if (tree->parent == w->root) break;
      if (depth == 7) return {};
      outer = tree->parent;
    }
    if (outer != w->client) {
      const auto frame = x11::reply(xcb_get_geometry_reply(w->connection,
          xcb_get_geometry(w->connection, outer), nullptr));
      if (!frame || frame->root != w->root) return {};
      origin = {frame->x / w->scale, frame->y / w->scale};
      const auto edges = 2.F * frame->border_width;
      decoration = {std::max(0.0F, (frame->width + edges) / w->scale - client_size.width),
                    std::max(0.0F, (frame->height + edges) / w->scale - client_size.height)};
    }
    return Frame{{origin, client_size}, decoration, {client, 1}, w->client};
  }

  std::uintptr_t hit(const Record& r, Point p) const override {
    const auto w = native(r);
    if (!w) return 0;
    const auto x = std::lround(p.x * w->scale);
    const auto y = std::lround(p.y * w->scale);
    auto parent = w->root;
    // Follow the child under the supplied point, not the real mouse pointer.
    for (int depth = 0; depth < 8; ++depth) {
      const auto pos = translate(*w, w->root, parent, x, y);
      if (!pos || !pos->same_screen) return 0;
      if (!pos->child) break;
      parent = pos->child;
    }
    return parent == w->root ? 0 : parent;
  }

  void prepare(WindowOptions& options, Rect bounds, const Record* main) const override {
    options.size(bounds.size);
    // At process startup the actual window system isn't known yet. Restore
    // the main position after activation, not by guessing from DISPLAY.
    if (main && system(*main) == System::x11)
      options.descriptor.position = Point{bounds.origin.x * main->scale.value,
                                          bounds.origin.y * main->scale.value};
  }

  bool apply(const Record& r, Rect bounds) const override {
    const auto w = native(r);
    if (!w) return false;
    const auto px = [&](float value) { return static_cast<std::uint32_t>(std::lround(value * w->scale)); };
    const std::uint32_t values[]{px(bounds.origin.x), px(bounds.origin.y),
        std::clamp(px(bounds.size.width), 1U, 65535U), std::clamp(px(bounds.size.height), 1U, 65535U)};
    auto request = xcb_configure_window_checked(w->connection, w->client,
        XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y | XCB_CONFIG_WINDOW_WIDTH |
        XCB_CONFIG_WINDOW_HEIGHT, values);
    return !x11::reply(xcb_request_check(w->connection, request)) && !xcb_connection_has_error(w->connection);
  }
};

} // namespace

const Desktop& native_desktop() {
  static LinuxDesktop desktop;
  return desktop;
}

} // namespace lab::dock
