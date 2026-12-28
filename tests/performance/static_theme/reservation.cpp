#include "reservation.hpp"
#include "cgpui/ui/paint.hpp"
#include "../../../src/ui/paint_reservation_internal.hpp"

namespace lab::static_theme {

void enable_reservation(cgpui::WindowRuntime& runtime) {
  cgpui::RuntimePaintReservation::configure(runtime, reserve_bytes);
}

bool check_reservation(Reservation mode, unsigned frame, const cgpui::PaintList& list, std::size_t count) {
  if (mode == Reservation::unchecked) return true;
  if (!list.commands().empty()) return false;
  const auto capacity = cgpui::RuntimePaintReservation::capacity(list);
  // Reject silent fallback or accidentally retained lists in the control.
  return mode == Reservation::reserved && frame ? capacity >= count : capacity == 0;
}

} // namespace lab::static_theme
