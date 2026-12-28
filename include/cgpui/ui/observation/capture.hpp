#pragma once

#include "cgpui/renderer/renderer_frame_pixels.hpp"
#include "cgpui/ui/observation/frame.hpp"

#include <memory>

namespace cgpui {
namespace detail { struct CaptureRequest; }

enum class CaptureStatus {
  unavailable, pending, busy, unsupported, failed, invalidated, cancelled, limit_exceeded, ready,
};

struct CaptureId {
  std::uint64_t request = 0;
  FrameKey earliest;
  std::uint64_t surface_epoch = 0;
  friend bool operator==(const CaptureId&, const CaptureId&) = default;
};

// UI-thread receipt. Completed data is owned, immutable and survives the window.
class CaptureTicket {
 public:
  CaptureTicket() = default;
  [[nodiscard]] CaptureId id() const;
  [[nodiscard]] CaptureStatus status() const;
  [[nodiscard]] std::shared_ptr<const FrameSample> frame() const;
  [[nodiscard]] std::shared_ptr<const RendererFramePixels> pixels() const;
  void cancel();

 private:
  friend class FrameObserver;
  std::shared_ptr<detail::CaptureRequest> request_;
};

} // namespace cgpui
