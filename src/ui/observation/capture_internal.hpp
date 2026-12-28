#pragma once

#include "cgpui/ui/observation/capture.hpp"

namespace cgpui {
class Renderer;
class RenderFrame;

namespace detail {
struct CaptureRequest {
  CaptureId id;
  CaptureStatus status = CaptureStatus::pending;
  Size framebuffer;
  RendererBackendInfo device;
  std::shared_ptr<const FrameSample> frame;
  std::shared_ptr<const RendererFramePixels> pixels;

  void reject(CaptureStatus reason);
};

class CaptureSlot {
 public:
  ~CaptureSlot();
  std::shared_ptr<CaptureRequest> enqueue(CaptureId id, Size framebuffer,
                                          RendererBackendInfo device, std::size_t max_bytes);
  std::shared_ptr<CaptureRequest> pending() const;
  void resize();

 private:
  std::uint64_t epoch_ = 1;
  std::weak_ptr<CaptureRequest> queued_;
};

// Exactly one attempt on one RenderFrame. The admission wait path leaves
// the ticket queued; a failed present must never consume the renderer history.
class CaptureAttempt {
 public:
  explicit CaptureAttempt(std::shared_ptr<CaptureRequest> request);
  ~CaptureAttempt();
  void not_ready();
  void before_present(RenderFrame& frame, const FrameSample* sample);
  void after_present(const Renderer& renderer);
  void publish(const std::shared_ptr<const FrameSample>& frame);

 private:
  std::shared_ptr<CaptureRequest> request_;
  bool armed_ = false;
  std::shared_ptr<const RendererFramePixels> copy_;
};
} // namespace detail
} // namespace cgpui
