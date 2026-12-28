#include "timing_internal.hpp"

#include <array>

namespace cgpui::detail {
namespace {
constexpr std::array stages{&UiTimings::build_ns, &UiTimings::layout_ns,
                            &UiTimings::paint_ns, &UiTimings::submit_ns};
} // namespace

void UiClock::enable() noexcept {
  enabled_ = true;
}

void UiClock::begin() noexcept {
  if (!enabled_) return;
  if (start_ || next_ == stages.size()) {
    enabled_ = false;
    return;
  }
  start_ = Clock::now();
}

void UiClock::end(std::uint64_t UiTimings::* field) noexcept {
  if (!enabled_) return;
  if (!start_ || field != stages[next_]) {
    enabled_ = false;
    return;
  }
  const auto elapsed = Clock::now() - *start_;
  values_.*field = std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
  start_.reset();
  ++next_;
}

std::optional<UiTimings> UiClock::result() const noexcept {
  if (!enabled_ || next_ != stages.size()) return std::nullopt;
  return values_;
}

} // namespace cgpui::detail
