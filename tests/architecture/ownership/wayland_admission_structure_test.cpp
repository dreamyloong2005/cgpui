#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& path, int limit = 0) {
  std::ifstream stream(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  std::string text{std::istreambuf_iterator<char>(stream), {}};
  if (text.empty() || (limit && std::ranges::count(text, '\n') + !text.ends_with('\n') > limit))
    throw std::runtime_error("Missing or oversized: " + path);
  return text;
}

void ordered(const std::string& source, std::initializer_list<const char*> tokens) {
  std::size_t start = 0;
  for (const auto* word : tokens) {
    start = source.find(word, start);
    if (start == std::string::npos) throw std::runtime_error(std::string("Missing or misplaced: ") + word);
    ++start;
  }
}
} // namespace

int main() try {
  const std::string dir = "src/renderer/vulkan/vulkan_";
  const auto admission = read(dir + "wayland_admission.cpp", 85);
  ordered(admission, {"#if defined(__linux__)", "WaylandSurfaceHandle", "presentation_blocked_",
      "wayland_image_->borrower", "vkWaitForFences(", "VK_TRUE, 0)", "frame_not_ready",
      "vkAcquireNextImageKHR(device_, swapchain_, 0,", "VK_NOT_READY", "VK_TIMEOUT",
      "frame_not_ready", "VK_SUBOPTIMAL_KHR", "complete_frame_acquisition", "timer.timings()"});
  for (const auto* token : {"vkResetFences", "vkQueueSubmit", "vkQueuePresentKHR", "vkDeviceWaitIdle",
                            "sleep_for", "while (", "cgpui/ui/"})
    if (admission.contains(token)) throw std::runtime_error(std::string("Unexpected in admission: ") + token);
  const auto renderer = read(dir + "renderer.cpp", 240);
  ordered(renderer, {"abandon_wayland_frame", "admit_wayland_frame", "claim_wayland_frame", "state_->present_frame"});
  if (renderer.contains("vkAcquireNextImageKHR") || renderer.contains("vkWaitForFences")) return 2;
  const auto present = read(dir + "presentation.cpp", 180);
  ordered(present, {"wayland_image_->timings", "if (!wayland_image_)", "wait_for_present_pacing()",
      "prepare_image_texture_frame", "wayland_image_->index", "wayland_image_->status",
      "vkAcquireNextImageKHR", "submit_frame(", "wayland_image_.reset()", "vkQueuePresentKHR"});
  if (present.contains("frame_not_ready")) return 3;
  ordered(read(dir + "swapchain_create.cpp"), {"*retired_old_swapchain = true", "vkCreateSwapchainKHR("});
  ordered(read(dir + "swapchain_lifecycle.cpp"), {"::destroy_swapchain()", "if (wayland_image_) destroy_sync_objects()"});
  ordered(read(dir + "sync.cpp"), {"::destroy_sync_objects()", "wayland_image_.reset()", "vkDestroySemaphore"});
  ordered(read("tests/renderer/mcpp.toml"), {"cfg(os = \"linux\")'.test", "wayland_frame_admission_test.cpp"});
  ordered(read("tests/renderer/wayland_frame_admission_test.cpp", 135),
          {"VK_TIMEOUT", "VK_NOT_READY", "VK_SUBOPTIMAL_KHR", "frame_retry_required", "frame_acquisition_failed"});
  const auto monitor = read("scripts/dev/wayland_roundtrip.py", 115);
  ordered(monitor, {"wl_display_connect(None)", "wl_display_roundtrip(display)", "wl_display_disconnect(display)",
                    "def observe(", "WAYLAND_SOCKET", "worker.start()", "worker.kill()"});
  for (const auto* token : {"check_external_image_probe", "vulkan_probe", "subprocess", "VK_"})
    if (monitor.contains(token)) throw std::runtime_error("Wayland client cannot own probe validation");
  const auto driver = read("scripts/dev/measure_wayland_admission.py", 60);
  ordered(driver, {"import check_external_image_probe", "observe(", "probe.main(", "probe_exit", "failed +="});
  if (driver.contains("ctypes") || driver.contains("VK_") || driver.contains("subprocess")) return 4;
  ordered(read("tests/ci/wayland_roundtrip_fixture_test.py", 125),
          {"test_intersection_is_per_sample", "test_hung_monitor", "test_keep_each_failure"});
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
