#pragma once

#include "cgpui/renderer/native_dx12.hpp"
#include "cgpui/renderer/native_metal.hpp"
#include "cgpui/renderer/native_vulkan.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace cgpui::detail {

inline constexpr std::size_t max_frame_native_passes = 4;
inline constexpr std::uint64_t max_native_pixels = 4ull * 1024 * 1024;

// One unique identity per live renderer device, not per adapter or image.
struct NativeDevice final {
  struct Entry {
    std::weak_ptr<const NativePass> pass;
    std::shared_ptr<void> cache;
    std::optional<std::shared_ptr<void>> candidate;
  };
  std::array<Entry, max_frame_native_passes> entries{};
  void prepare(std::span<const NativePass::Handle> passes);
  std::shared_ptr<void>* slot(const NativePass& pass) noexcept;
  void commit() noexcept;
  void discard() noexcept;
};
struct NativeSubmission {
  static Result<void> bind(std::span<const NativePass::Handle> passes, RendererBackend backend,
                           std::shared_ptr<NativeDevice>& owner);
  static void record(const NativePass& pass, const Dx12NativeContext& context) noexcept;
  static void record(const NativePass& pass, const VulkanNativeContext& context) noexcept;
  static void record(const NativePass& pass, const MetalNativeContext& context) noexcept;
};

} // namespace cgpui::detail
