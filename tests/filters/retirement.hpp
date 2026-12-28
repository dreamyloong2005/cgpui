#pragma once

#include "../support/attachment_audit.hpp"
#include "../../src/renderer/filter_image_observer_internal.hpp"

namespace lab::filters {

class Retirement final : public cgpui_test::AttachmentAudit<
    cgpui::detail::FilterImageObserver, cgpui::detail::FilterImage, 3> {
 public:
  Retirement();
  bool staged(std::string_view phase, std::size_t count, std::size_t bytes) const;

 private:
  void input_staged(std::size_t bytes) noexcept override;
  std::size_t uploads_ = 0, bytes_ = 0;
};

#if defined(__APPLE__)
bool check_texture_marker();
#endif

} // namespace lab::filters
