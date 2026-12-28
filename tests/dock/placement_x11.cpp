#include "placement_request.hpp"
#include "../../examples/dock/x11_desktop.hpp"

#include <limits>
#include <string_view>

namespace dock_test {
namespace {
using State = cgpui::PlatformWindowDisplayState;
using lab::dock::x11::reply;
using lab::dock::x11::Window;

xcb_atom_t atom(xcb_connection_t* c, std::string_view name) {
  const auto result = reply(xcb_intern_atom_reply(c,
      xcb_intern_atom(c, 1, static_cast<std::uint16_t>(name.size()), name.data()), nullptr));
  return result ? result->atom : xcb_atom_t{};
}

xcb_window_t supporting_window(xcb_connection_t* c, xcb_window_t id, xcb_atom_t check) {
  const auto value = reply(xcb_get_property_reply(c,
      xcb_get_property(c, 0, id, check, XCB_ATOM_WINDOW, 0, 1), nullptr));
  if (!value || value->type != XCB_ATOM_WINDOW || value->format != 32 ||
      value->length != 1 || value->value_len != 1 || value->bytes_after) return {};
  return *static_cast<const xcb_window_t*>(xcb_get_property_value(value.get()));
}

std::optional<Window> managed(const cgpui::WindowRuntimeRecord& child) {
  if (!child.active || !child.owns_window || !child.window || !child.parent_runtime_id.value ||
      child.descriptor.kind != cgpui::WindowKind::floating ||
      child.window->lifecycle_state().close_requested) return {};
  const auto surface = child.window->native_surface();
  const auto* x = std::get_if<cgpui::X11SurfaceHandle>(&surface);
  if (!x || !x->display || !x->window ||
      x->window > std::numeric_limits<xcb_window_t>::max()) return {};
  auto* c = static_cast<xcb_connection_t*>(x->display);
  if (xcb_connection_has_error(c)) return {};
  const auto id = static_cast<xcb_window_t>(x->window);
  const auto* setup = xcb_get_setup(c);
  if (!setup || (id & ~setup->resource_id_mask) != setup->resource_id_base) return {};
  const auto tree = reply(xcb_query_tree_reply(c, xcb_query_tree(c, id), nullptr));
  if (!tree || !tree->root || tree->root == id) return {};

  // Reject a bare X server and stale EWMH properties left by an exited WM.
  const auto root = tree->root;
  const auto attrs = reply(xcb_get_window_attributes_reply(c,
      xcb_get_window_attributes(c, root), nullptr));
  if (!attrs || !(attrs->all_event_masks & XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT)) return {};
  const auto check = atom(c, "_NET_SUPPORTING_WM_CHECK");
  if (!check) return {};
  const auto wm = supporting_window(c, root, check);
  if (!wm || wm == root || wm == id || supporting_window(c, wm, check) != wm) return {};
  const auto owner = reply(xcb_query_tree_reply(c, xcb_query_tree(c, wm), nullptr));
  if (!owner || owner->parent != root || xcb_connection_has_error(c)) return {};
  return Window{c, id, root, child.scale.value};
}

// EWMH HIDDEN is sufficient to block placement, not to prove iconification.
// Require ICCCM IconicState and an actually hidden client in this probe.
std::optional<State> observed(Window w) {
  auto* c = w.connection;
  const auto current = lab::dock::x11::window_state({c, w.client},
                                                   lab::dock::x11::MaximizePolicy::both_axes);
  if (current != State::minimized) return current;
  const auto state = atom(c, "WM_STATE");
  if (!state) return {};
  const auto attrs = reply(xcb_get_window_attributes_reply(c, xcb_get_window_attributes(c, w.client), nullptr));
  if (!attrs || attrs->map_state == XCB_MAP_STATE_VIEWABLE) return {};
  const auto value = reply(xcb_get_property_reply(c,
      xcb_get_property(c, 0, w.client, state, state, 0, 2), nullptr));
  if (!value || value->type != state || value->format != 32 || value->value_len != 2 ||
      value->length != 2 || value->bytes_after || xcb_connection_has_error(c) ||
      *static_cast<const std::uint32_t*>(xcb_get_property_value(value.get())) != 3) return {};
  return State::minimized;
}

bool checked(xcb_connection_t* c, xcb_void_cookie_t request) {
  return !reply(xcb_request_check(c, request)) && !xcb_connection_has_error(c);
}
} // namespace

bool placement_supported(const cgpui::WindowRuntimeRecord& child) {
  return managed(child).has_value();
}

std::optional<State> observed_placement_state(const cgpui::WindowRuntimeRecord& child) {
  const auto w = managed(child);
  if (!w) return {};
  return observed(*w);
}

bool request_placement_state(const cgpui::WindowRuntimeRecord& child, State target) {
  const auto w = managed(child);
  if (!w) return false;
  auto* c = w->connection;
  const auto current = observed(*w);
  if (!current) return false;
  if (*current == target) return true;
  if (*current != State::normal && target != State::normal) return false;
  if (target == State::minimized) {
    // Ask the WM to iconify (ICCCM), not the client to withdraw itself.
    xcb_client_message_event_t event{};
    event.response_type = XCB_CLIENT_MESSAGE;
    event.format = 32;
    event.window = w->client;
    event.type = atom(c, "WM_CHANGE_STATE");
    if (!event.type) return false;
    event.data.data32[0] = 3; // IconicState
    return checked(c, xcb_send_event_checked(c, false, w->root,
        XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
        reinterpret_cast<const char*>(&event)));
  }
  // Let MapNotify issue WindowRestored instead of changing the cached state
  // before the WM has actually remapped our window.
  if (*current == State::minimized) return checked(c, xcb_map_window_checked(c, w->client));
  // The normal platform request removes fullscreen and both maximized axes.
  // Only observed_placement_state confirms the WM has applied the change.
  return child.window->request_display_state(target) && !xcb_connection_has_error(c);
}

} // namespace dock_test
