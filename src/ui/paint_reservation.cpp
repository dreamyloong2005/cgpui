#include "paint_reservation_internal.hpp"
#include "cgpui/ui/paint.hpp"
#include "runtime_state_internal.hpp"
#include "runtime_window_store_internal.hpp"

#include <algorithm>
#include <new>
#include <stdexcept>

namespace cgpui {
namespace {
constexpr std::size_t max_commands = (2U * 1024 * 1024) / sizeof(PaintCommand);
}

void RuntimePaintReservation::configure(WindowRuntime& runtime, std::size_t bytes) {
  runtime.state_->windows.window_runtime_records_->paint_reservation.set_budget(bytes);
}

void RuntimePaintReservation::set_budget(std::size_t bytes) {
  const auto limit = std::min(max_commands, bytes / sizeof(PaintCommand));
  if (!limit) {
    history_.reset();
    return;
  }
  if (!history_) {
    try {
      history_ = std::make_unique<History>();
    } catch (const std::bad_alloc&) {
      return;
    }
  }
  history_->limit = limit;
  reset();
}

void RuntimePaintReservation::reset() {
  if (!history_) return;
  const auto revision = ++revision_;
  for (auto& slot : history_->slots) slot = Ticket{.revision = revision};
}

RuntimePaintReservation::Ticket RuntimePaintReservation::begin(WindowRuntimeId window) const {
  if (!history_ || !window.value) return {};
  // A collision is a cold frame. Never size one window from another window.
  const auto& slots = history_->slots;
  const auto& slot = slots[window.value % slots.size()];
  return {window, slot.revision, slot.window == window ? slot.commands : 0};
}

void RuntimePaintReservation::publish(Ticket ticket, std::size_t commands) {
  if (!history_ || !ticket.window.value) return;
  auto& slots = history_->slots;
  auto& slot = slots[ticket.window.value % slots.size()];
  if (ticket.revision != slot.revision) return; // reset or newer nested completion
  slot = {ticket.window, ++revision_, std::min(history_->limit, commands)};
}

std::size_t RuntimePaintReservation::capacity(const PaintList& list) {
  return list.commands_.capacity();
}

bool RuntimePaintReservation::apply(PaintList& list, std::size_t commands) noexcept {
  if (!commands || commands > max_commands || !list.commands_.empty()) return false;
  try {
    list.commands_.reserve(commands);
    return true;
  } catch (const std::bad_alloc&) {
    return false;
  } catch (const std::length_error&) {
    return false;
  }
}

} // namespace cgpui
