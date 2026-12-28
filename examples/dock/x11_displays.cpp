#include "x11_desktop.hpp"

#include <xcb/randr.h>

#include <algorithm>
#include <cstring>

namespace lab::dock::x11 {
using namespace cgpui;
namespace {

// EWMH work area for the current virtual desktop, in root pixels.
std::vector<std::uint32_t> cardinals(Window w, const char* name, unsigned count) {
  const auto c = w.connection;
  const auto atom = reply(xcb_intern_atom_reply(c, xcb_intern_atom(c, 1, std::strlen(name), name), nullptr));
  if (!atom || !atom->atom) return {};
  const auto data = reply(xcb_get_property_reply(c,
      xcb_get_property(c, 0, w.root, atom->atom, XCB_ATOM_CARDINAL, 0, count), nullptr));
  if (!data || data->format != 32 || data->type != XCB_ATOM_CARDINAL || !data->value_len) return {};
  const auto* p = static_cast<const std::uint32_t*>(xcb_get_property_value(data.get()));
  return {p, p + data->value_len};
}

Rect work_area(Window w, Rect root) {
  const auto desk = cardinals(w, "_NET_CURRENT_DESKTOP", 1);
  const auto work = cardinals(w, "_NET_WORKAREA", 1024);
  const auto index = desk.empty() ? 0U : desk.front();
  if (index >= work.size() / 4) return root;
  const auto* r = work.data() + index * 4;
  return {{static_cast<std::int32_t>(r[0]) / w.scale, static_cast<std::int32_t>(r[1]) / w.scale},
          {r[2] / w.scale, r[3] / w.scale}};
}

} // namespace

std::vector<DockDisplay> displays(Window w) {
  const auto c = w.connection;
  const auto root = reply(xcb_get_geometry_reply(c, xcb_get_geometry(c, w.root), nullptr));
  if (!root) return {};
  const auto work = work_area(w, {{}, {root->width / w.scale, root->height / w.scale}});
  const auto* ext = xcb_get_extension_data(c, &xcb_randr_id);
  if (!ext || !ext->present) return {{work}};
  const auto version = reply(xcb_randr_query_version_reply(c, xcb_randr_query_version(c, 1, 5), nullptr));
  if (!version) return {}; // transient failure is not a switch to one display
  if (version->major_version == 1 && version->minor_version < 5) return {{work}};
  const auto monitors = reply(xcb_randr_get_monitors_reply(c,
      xcb_randr_get_monitors(c, w.root, 1), nullptr));
  if (!monitors) return {};
  std::vector<DockDisplay> result;
  auto it = xcb_randr_get_monitors_monitors_iterator(monitors.get());
  for (; it.rem; xcb_randr_monitor_info_next(&it)) {
    const auto& m = *it.data;
    const float x = std::max(m.x / w.scale, work.origin.x);
    const float y = std::max(m.y / w.scale, work.origin.y);
    const float right = std::min((m.x + m.width) / w.scale, work.origin.x + work.size.width);
    const float bottom = std::min((m.y + m.height) / w.scale, work.origin.y + work.size.height);
    if (right > x && bottom > y) result.push_back({{{x, y}, {right - x, bottom - y}}});
  }
  return result;
}

} // namespace lab::dock::x11
