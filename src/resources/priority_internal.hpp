#pragma once

#include "cgpui/resources/queue.hpp"

namespace cgpui::resources::detail {

inline constexpr Priority service_order[]{
    Priority::visible, Priority::secondary, Priority::adjacent, Priority::background};

constexpr bool on_screen(Priority level) {
  return level == Priority::visible || level == Priority::secondary;
}

} // namespace cgpui::resources::detail
