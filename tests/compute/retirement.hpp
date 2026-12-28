#pragma once

#include "../support/attachment_audit.hpp"
#include "../../src/renderer/compute_resource_observer_internal.hpp"

namespace lab::compute {
class Retirement final : public cgpui_test::AttachmentAudit<cgpui::detail::ComputeResourceObserver,
                                                           cgpui::detail::ComputeResource, 3> {
 public:
  Retirement() : AttachmentAudit("compute", {"input","sums","output"}) {}
  // The Metal probe marks both MTLBuffers and MTLTextures. Other consumers
  // of this observer, e.g. render graph, need not link an Objective-C marker.
  explicit Retirement(bool (*mark)(void*, std::shared_ptr<std::atomic<std::uint64_t>>) noexcept)
      : AttachmentAudit("compute", {"input","sums","output"}, mark) {}
  std::size_t uploads = 0, bytes = 0;

 private:
  void input_uploaded(std::size_t payload) noexcept override {
    ++uploads;
    bytes += payload;
  }
};
} // namespace lab::compute
