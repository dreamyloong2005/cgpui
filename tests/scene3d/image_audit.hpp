#pragma once

#include "../../src/renderer/scene_image_observer_internal.hpp"

#include <array>
#include <atomic>
#include <memory>
#include <string_view>

namespace lab::scene3d::probe {

using RetireCount = std::atomic<std::uint64_t>;
bool mark_texture(void* borrowed, std::shared_ptr<RetireCount> retired) noexcept;

// One probe renderer, from before creation until after destruction. The
// native marker never owns the texture or a pointer to this observer.
class ImageAudit final : private cgpui::detail::SceneImageObserver {
 public:
  using Counts = std::array<std::uint64_t, 3>; // color, depth, atlas
  ImageAudit();
  ~ImageAudit();
  ImageAudit(const ImageAudit&) = delete;
  ImageAudit& operator=(const ImageAudit&) = delete;
  bool matches(Counts expected) const;
  bool sample(std::string_view stage, unsigned cycle, bool drained) const;

 private:
  using Kind = cgpui::detail::SceneImage;
  void native_texture(Kind, void*) noexcept override;
  void vulkan_memory(Kind, std::uint64_t, bool) noexcept override;
  Counts created_{};
  std::shared_ptr<std::array<RetireCount, 3>> retired_;
  std::array<std::array<std::uint64_t, 8>, 3> keys_{};
  bool error_ = false;
};

} // namespace lab::scene3d::probe
