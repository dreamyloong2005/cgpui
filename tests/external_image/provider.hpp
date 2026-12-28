#pragma once

#include "cgpui/renderer/external_dx12.hpp"
#include "cgpui/renderer/external_vulkan.hpp"
#if defined(CGPUI_EXTERNAL_METAL_PROBE)
#include "cgpui/renderer/external_metal.hpp"
#endif

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace lab::external {

struct Counts {
  std::atomic<unsigned> created{}, retired{}, recorded{}, errors{}, polls{};
#if defined(CGPUI_EXTERNAL_METAL_PROBE)
  std::uint64_t registry_id = 0;  // Set and checked only on the acquisition thread.
#endif
};

enum class Fault { none, size, format, sync, lease };

struct Frame {
  std::uint32_t width, height, number;
  std::vector<std::uint8_t> pixels;
};

struct Packet {
  cgpui::ExternalImageStatus status = cgpui::ExternalImageStatus::pending;
  std::shared_ptr<const Frame> frame;
  Fault fault = Fault::none;
};

struct Source {
  std::shared_ptr<Counts> counts = std::make_shared<Counts>();
  // The optional device cache owns this publication, not the application.
  std::weak_ptr<void> saved;
  std::shared_ptr<std::atomic_bool> completion;
  bool save_next = false, reuse = false;
  Packet poll() const noexcept;
  void publish(unsigned width, unsigned height, unsigned number, Fault fault = Fault::none);
  void hide();
  void close();

 private:
  void post(std::shared_ptr<const Packet> packet);
#if defined(__cpp_lib_atomic_shared_ptr)
  std::atomic<std::shared_ptr<const Packet>> mailbox;
#else
  // Some Apple libc++ SDKs lack the C++20 atomic<shared_ptr> specialization.
  mutable std::mutex lock;
  std::shared_ptr<const Packet> mailbox;
#endif
};

[[nodiscard]] cgpui::NativePass::Handle stream(cgpui::RendererBackend backend,
    const std::shared_ptr<Source>& source, unsigned width = 32);

#ifdef _WIN32
cgpui::Dx12ExternalImage acquire_dx12(const cgpui::Dx12ImageRequest& request, void* data) noexcept;
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
cgpui::VulkanExternalImage acquire_vulkan(const cgpui::VulkanImageRequest& request, void* data) noexcept;
#endif
#if defined(CGPUI_EXTERNAL_METAL_PROBE)
cgpui::MetalExternalImage acquire_metal(const cgpui::MetalImageRequest& request, void* data) noexcept;
#endif

} // namespace lab::external
