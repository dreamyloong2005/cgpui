#include "grid_calculation_internal.hpp"

#include <atomic>
#include <utility>

namespace cgpui {
using namespace grid_detail;

struct GridCalculation::Data {
  std::vector<MathTerm> code;
  mutable std::atomic<std::size_t> users{1};
};

void GridCalculation::retain() const noexcept {
  data_->users.fetch_add(1, std::memory_order_relaxed);
}

void GridCalculation::release() const noexcept {
  if (data_->users.fetch_sub(1, std::memory_order_acq_rel) == 1) delete data_;
}

std::span<const MathTerm> Formula::terms(const GridCalculation& calc) {
  if (!calc) return {};
  return calc.data_->code;
}

void Formula::append(const GridCalculation& calc, float px, float percent, bool percentage) {
  if (calc) {
    const auto other = terms(calc);
    code.insert(code.end(), other.begin(), other.end());
  } else {
    code.push_back({MathOp::length, px, percent, 0, percentage});
  }
}

GridCalculation Formula::finish() && {
  GridCalculation result;
  if (!code.empty()) result.data_ = new GridCalculation::Data{std::move(code)};
  return result;
}

} // namespace cgpui
