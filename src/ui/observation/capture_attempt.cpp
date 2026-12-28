#include "capture_internal.hpp"

#include "cgpui/renderer/renderer_frame.hpp"

#include <utility>

namespace cgpui::detail {
namespace {
bool same_device(const RendererBackendInfo& a, const RendererBackendInfo& b) {
  return a.backend == b.backend && a.device_generation == b.device_generation &&
         a.adapter_luid == b.adapter_luid && a.software_adapter == b.software_adapter &&
         a.vendor_id == b.vendor_id && a.adapter_name == b.adapter_name;
}
} // namespace

CaptureAttempt::CaptureAttempt(std::shared_ptr<CaptureRequest> request)
    : request_(std::move(request)) {}

CaptureAttempt::~CaptureAttempt() {
  if (request_) request_->reject(CaptureStatus::failed);
}

void CaptureAttempt::not_ready() { request_.reset(); }

void CaptureAttempt::before_present(RenderFrame& frame, const FrameSample* sample) {
  if (!request_ || request_->status != CaptureStatus::pending) return;
  if (!sample) return request_->reject(CaptureStatus::limit_exceeded);
  const auto& expected = request_->id.earliest;
  if (sample->key.session != expected.session || sample->key.window != expected.window ||
      sample->key.generation != expected.generation ||
      sample->key.present_sequence < expected.present_sequence ||
      !same_device(sample->backend, request_->device)) {
    return request_->reject(CaptureStatus::invalidated);
  }
  auto result = frame.request_pixel_capture();
  if (!result) {
    return request_->reject(result.error().code == ErrorCode::unsupported_platform
        ? CaptureStatus::unsupported : CaptureStatus::failed);
  }
  armed_ = true;
}

void CaptureAttempt::after_present(const Renderer& renderer) {
  if (!armed_ || request_->status != CaptureStatus::pending) return;
  if (!same_device(renderer.backend_info(), request_->device)) {
    return request_->reject(CaptureStatus::invalidated);
  }
  const auto* pixels = renderer.last_frame_pixels();
  if (!pixels || !pixels->valid()) return request_->reject(CaptureStatus::failed);
  if (pixels->width != static_cast<std::uint32_t>(request_->framebuffer.width) ||
      pixels->height != static_cast<std::uint32_t>(request_->framebuffer.height)) {
    return request_->reject(CaptureStatus::invalidated);
  }
  copy_ = std::make_shared<RendererFramePixels>(*pixels);
}

void CaptureAttempt::publish(const std::shared_ptr<const FrameSample>& frame) {
  if (!copy_ || request_->status != CaptureStatus::pending) return;
  request_->frame = frame;
  request_->pixels = std::move(copy_);
  request_->status = CaptureStatus::ready;
}

} // namespace cgpui::detail
