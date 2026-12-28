#include "filter_submission_internal.hpp"

namespace cgpui::detail {

const FilterPrograms& FilterSubmission::programs(const ImageFilter& filter) noexcept {
  return filter.programs_;
}

FilterConstants FilterSubmission::constants(const ImageFilter& filter, bool vertical) noexcept {
  return {1.F / filter.width, 1.F / filter.height,
          vertical ? filter.vertical : filter.horizontal, vertical ? 1U : 0U};
}

void FilterSubmission::record_render(const ImageFilter& filter) noexcept {
  filter.renders_.fetch_add(1, std::memory_order_relaxed);
}

} // namespace cgpui::detail
