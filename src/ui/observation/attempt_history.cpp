#include "attempt_history_internal.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace cgpui::detail {

template <class Record>
void BoundedHistory<Record>::configure(std::size_t entries) {
  const auto limit = std::min(entries, Record::max_entries);
  if (limit == slots_.size()) return;
  slots_ = std::vector<Record>(limit);
  oldest_ = size_ = 0;
  dropped_ = 0;
  ++epoch_;
}

template <class Record>
void BoundedHistory<Record>::push(std::uint64_t epoch, Record record, std::uint64_t& order) noexcept {
  if (slots_.empty() || epoch != epoch_) return;
  record.order = ++order;
  slots_[(oldest_ + size_) % slots_.size()] = record;
  if (size_ < slots_.size()) {
    ++size_;
  } else {
    oldest_ = (oldest_ + 1) % slots_.size();
    if (dropped_ != std::numeric_limits<std::uint64_t>::max()) ++dropped_;
  }
}

template <class Record>
std::optional<Record> BoundedHistory<Record>::take() noexcept {
  if (!size_) return {};
  auto record = slots_[oldest_];
  record.dropped = std::exchange(dropped_, 0);
  oldest_ = (oldest_ + 1) % slots_.size();
  --size_;
  return record;
}

template class BoundedHistory<MissedAttempt>;
template class BoundedHistory<AsyncInvalidation>;

} // namespace cgpui::detail
