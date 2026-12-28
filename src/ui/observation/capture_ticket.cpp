#include "capture_internal.hpp"

#include <cmath>
#include <limits>
#include <utility>

namespace cgpui {

CaptureId CaptureTicket::id() const { return request_ ? request_->id : CaptureId{}; }
CaptureStatus CaptureTicket::status() const {
  return request_ ? request_->status : CaptureStatus::unavailable;
}
std::shared_ptr<const FrameSample> CaptureTicket::frame() const {
  return request_ ? request_->frame : nullptr;
}
std::shared_ptr<const RendererFramePixels> CaptureTicket::pixels() const {
  return request_ ? request_->pixels : nullptr;
}
void CaptureTicket::cancel() {
  if (request_) request_->reject(CaptureStatus::cancelled);
}

namespace detail {
namespace {
bool valid_extent(float value) {
  return std::isfinite(value) && value > 0 && std::floor(value) == value &&
         double(value) <= std::numeric_limits<std::uint32_t>::max();
}
} // namespace

void CaptureRequest::reject(CaptureStatus reason) {
  if (status == CaptureStatus::pending) status = reason;
}

CaptureSlot::~CaptureSlot() {
  if (auto request = pending()) request->reject(CaptureStatus::cancelled);
}

void CaptureSlot::resize() {
  ++epoch_;
  if (auto request = pending()) request->reject(CaptureStatus::invalidated);
}

std::shared_ptr<CaptureRequest> CaptureSlot::pending() const {
  auto job = queued_.lock();
  return job && job->status == CaptureStatus::pending ? job : nullptr;
}

std::shared_ptr<CaptureRequest> CaptureSlot::enqueue(CaptureId id, Size size,
                                                    RendererBackendInfo device,
                                                    std::size_t max_bytes) {
  auto request = std::make_shared<CaptureRequest>();
  id.surface_epoch = epoch_;
  request->id = id;
  if (pending()) request->reject(CaptureStatus::busy);
  else if (!valid_extent(size.width) || !valid_extent(size.height)) {
    request->reject(CaptureStatus::unavailable);
  } else if (static_cast<std::size_t>(size.width) >
             max_bytes / 4 / static_cast<std::size_t>(size.height)) {
    request->reject(CaptureStatus::limit_exceeded);
  } else {
    request->device = std::move(device);
    request->framebuffer = size;
    queued_ = request;
  }
  return request;
}

} // namespace detail
} // namespace cgpui
