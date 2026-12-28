#pragma once

#include "cgpui/ui/observation/timing.hpp"

#include <chrono>
#include <cstddef>
#include <optional>

namespace cgpui::detail {

// Owned by one draw transaction; nested draws have independent clocks.
class UiClock {
 public:
  void enable() noexcept;
  void begin() noexcept;
  void end(std::uint64_t UiTimings::* field) noexcept;
  [[nodiscard]] std::optional<UiTimings> result() const noexcept;

 private:
  using Clock = std::chrono::steady_clock;
  UiTimings values_;
  std::optional<Clock::time_point> start_;
  std::size_t next_ = 0;
  bool enabled_ = false;
};

} // namespace cgpui::detail
