#include "retirement.hpp"

#if defined(__APPLE__)
#include "../scene3d/image_audit.hpp"
#endif

namespace lab::filters {

Retirement::Retirement()
#if defined(__APPLE__)
    : AttachmentAudit("filter", {"source", "scratch", "output"}, lab::scene3d::probe::mark_texture) {}
#else
    : AttachmentAudit("filter", {"source", "scratch", "output"}) {}
#endif

void Retirement::input_staged(std::size_t bytes) noexcept {
  ++uploads_;
  bytes_ += bytes;
}

bool Retirement::staged(std::string_view phase, std::size_t count, std::size_t bytes) const {
  std::cout << "filter.staged phase=" << phase << " uploads=" << uploads_ << " rgba_bytes=" << bytes_ << '\n';
  return uploads_ == count && bytes_ == bytes;
}

} // namespace lab::filters
