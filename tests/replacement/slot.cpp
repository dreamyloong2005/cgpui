#include "slot.hpp"

#include <mutex>
#include <stdexcept>
#include <utility>

namespace replacement {
struct State {
  std::mutex gate;
  Logic active{};
  std::size_t reservations = 0;
};

namespace {
bool compatible(const Logic& logic) {
  return logic.abi == progress_abi && logic.revision && logic.next;
}
} // namespace

Slot::Slot(Logic initial) : state_(std::make_shared<State>()) {
  if (!compatible(initial)) throw std::invalid_argument("invalid initial Progress operation");
  state_->active = std::move(initial);
}

Result Slot::replace(Logic candidate) {
  if (!compatible(candidate)) return Result::incompatible;
  {
    std::lock_guard lock(state_->gate);
    if (candidate.revision <= state_->active.revision) return Result::stale;
    if (state_->reservations) return Result::busy;
    std::swap(state_->active, candidate);
  }
  // A value parameter may live to the end of the caller's full expression.
  // Drop our old image reference outside the lock but before returning.
  candidate.image.reset();
  return Result::installed;
}

std::uint32_t Slot::revision() const {
  std::lock_guard lock(state_->gate);
  return state_->active.revision;
}

Lease Slot::acquire() { return Lease(state_); }

Lease::Lease(std::shared_ptr<State> state) : state_(std::move(state)) {
  std::lock_guard lock(state_->gate);
  ++state_->reservations;
}

Lease::Lease(Lease&&) noexcept = default;

Lease::~Lease() {
  if (!state_) return;
  std::lock_guard lock(state_->gate);
  --state_->reservations;
}

std::int32_t Lease::next(std::int32_t percent) const {
  if (!state_) throw std::logic_error("empty Progress reservation");
  // Replacement is excluded by the reservation, not a lock across foreign code.
  return state_->active.next(percent);
}
} // namespace replacement
