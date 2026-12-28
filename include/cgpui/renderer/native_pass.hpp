#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"
#include "cgpui/renderer/renderer_types.hpp"

#include <cstdint>
#include <memory>

namespace cgpui {
namespace detail {
struct NativeFactory;
struct NativeSubmission;
struct ExternalSubmission;
}

// Only work recorded inline on the renderer's graphics command stream is
// supported. Never assume an external producer, queue or fence is ready.
enum class NativeSync { inline_graphics, external_wait };

struct NativePassDescriptor {
  std::uint32_t width = 0, height = 0;
  ImageFormat format = ImageFormat::rgba8_unorm;
  NativeSync sync = NativeSync::inline_graphics;
};

// A trusted inline recorder or external provider. The first visible preparation
// binds the pass to one renderer device lifetime. Create a new pass after
// device loss or changing windows. Repeated draws share one result per frame.
class NativePass final {
 public:
  using Handle = std::shared_ptr<const NativePass>;
  [[nodiscard]] static Result<void> support(RendererBackend backend);
  [[nodiscard]] bool expired() const;
  ~NativePass();
  NativePass(const NativePass&) = delete;
  NativePass& operator=(const NativePass&) = delete;

  const std::uint32_t width, height;
  const RendererBackend backend;

 private:
  friend struct detail::NativeFactory;
  friend struct detail::NativeSubmission;
  friend struct detail::ExternalSubmission;
  struct State;
  NativePass(NativePassDescriptor desc, RendererBackend backend, std::unique_ptr<State> state);
  const std::unique_ptr<State> state_;
};

} // namespace cgpui
