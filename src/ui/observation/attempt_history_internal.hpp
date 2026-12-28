#pragma once

#include "cgpui/ui/observation/attempt.hpp"
#include "cgpui/ui/observation/invalidation.hpp"

#include <optional>
#include <vector>

namespace cgpui::detail {

// Session-wide ring. Only the explicit configuration operation may allocate.
template <class Record>
class BoundedHistory {
 public:
  void configure(std::size_t entries);
  [[nodiscard]] std::uint64_t epoch() const noexcept { return epoch_; }
  [[nodiscard]] bool enabled() const noexcept { return !slots_.empty(); }
  void push(std::uint64_t epoch, Record record, std::uint64_t& order) noexcept;
  [[nodiscard]] std::optional<Record> take() noexcept;

 private:
  std::vector<Record> slots_;
  std::size_t oldest_ = 0, size_ = 0;
  std::uint64_t epoch_ = 0, dropped_ = 0;
};

using AttemptHistory = BoundedHistory<MissedAttempt>;
using AsyncHistory = BoundedHistory<AsyncInvalidation>;

} // namespace cgpui::detail
