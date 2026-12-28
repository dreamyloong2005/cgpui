#include "x11_desktop.hpp"
#include "x11_window_state.hpp"

#include <array>
#include <limits>
#include <string_view>

namespace lab::dock::x11 {

Desktop::DisplayState window_state(const cgpui::X11SurfaceHandle& surface, MaximizePolicy policy) {
  // A failed read defers placement, but does not prove minimization.
  auto* c = static_cast<xcb_connection_t*>(surface.display);
  if (!c || !surface.window || surface.window > std::numeric_limits<xcb_window_t>::max() ||
      xcb_connection_has_error(c)) return {};
  const auto id = static_cast<xcb_window_t>(surface.window);
  constexpr std::array<std::string_view, 5> names{
      "_NET_WM_STATE", "_NET_WM_STATE_HIDDEN", "_NET_WM_STATE_FULLSCREEN",
      "_NET_WM_STATE_MAXIMIZED_HORZ", "_NET_WM_STATE_MAXIMIZED_VERT"};
  // Pipeline lookups with the visibility query. Atom IDs are server-local.
  const auto attributes = xcb_get_window_attributes(c, id);
  std::array<xcb_intern_atom_cookie_t, names.size()> requests{};
  for (std::size_t i = 0; i < names.size(); ++i)
    requests[i] = xcb_intern_atom(c, 1, static_cast<std::uint16_t>(names[i].size()), names[i].data());
  const auto map = reply(xcb_get_window_attributes_reply(c, attributes, nullptr));
  std::array<xcb_atom_t, names.size()> atoms{};
  bool complete = true;
  for (std::size_t i = 0; i < requests.size(); ++i) {
    const auto result = reply(xcb_intern_atom_reply(c, requests[i], nullptr));
    if (result) atoms[i] = result->atom;
    else complete = false; // Drain the remaining replies even on error.
  }
  if (!map || !complete || xcb_connection_has_error(c)) return {};
  const bool viewable = map->map_state == XCB_MAP_STATE_VIEWABLE;
  if (!atoms[0]) return classify_state(viewable, {}, {}, policy);

  constexpr std::uint32_t limit = 256;
  const auto property = reply(xcb_get_property_reply(c,
      xcb_get_property(c, 0, id, atoms[0], XCB_ATOM_ATOM, 0, limit), nullptr));
  if (!property || property->bytes_after || xcb_connection_has_error(c)) return {};
  // No WM (e.g. Xvfb), or the WM removed the property on restore.
  if (property->type == XCB_ATOM_NONE && !property->format && !property->length && !property->value_len)
    return classify_state(viewable, {}, {}, policy);
  if (property->type != XCB_ATOM_ATOM || property->format != 32 ||
      property->value_len > limit || property->length != property->value_len) return {};
  const auto* values = static_cast<const xcb_atom_t*>(xcb_get_property_value(property.get()));
  return classify_state(viewable, {atoms[1], atoms[2], atoms[3], atoms[4]},
                        {values, property->value_len}, policy);
}

} // namespace lab::dock::x11
