#pragma once

#include "desktop.hpp"
#include "x11_window_state.hpp"

#include <xcb/xcb.h>

#include <cstdlib>
#include <memory>

namespace lab::dock::x11 {

template<class T>
auto reply(T* value) {
  return std::unique_ptr<T, decltype(&std::free)>(value, std::free);
}

struct Window {
  xcb_connection_t* connection;
  xcb_window_t client;
  xcb_window_t root;
  float scale;
};

std::vector<cgpui::DockDisplay> displays(Window w);
Desktop::DisplayState window_state(const cgpui::X11SurfaceHandle& surface,
                                   MaximizePolicy policy = MaximizePolicy::either_axis);

} // namespace lab::dock::x11
