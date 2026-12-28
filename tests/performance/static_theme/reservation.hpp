#pragma once

#include <cstddef>

namespace cgpui {
class PaintList;
class WindowRuntime;
}

namespace lab::static_theme {

enum class Reservation { unchecked, baseline, reserved };
constexpr std::size_t reserve_bytes = 2U * 1024 * 1024;
void enable_reservation(cgpui::WindowRuntime& runtime);
[[nodiscard]] bool check_reservation(Reservation mode, unsigned frame, const cgpui::PaintList& list,
                                     std::size_t count);

} // namespace lab::static_theme
