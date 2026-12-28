#include "vulkan_damage_benchmark_test_support.hpp"
#include "vulkan_damage_overlay_test_support.hpp"
#include "renderer_pixel_test_backend.hpp"
#include "renderer_pixel_test_window.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "cgpui/renderer/renderer_backend.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace cgpui_test {
namespace {
struct PlainSample {
  std::size_t draws = 0;
  std::int64_t wall_ns = 0, interval_ns = 0;
};

bool fixed_size(cgpui::Size size) {
  return size.width == damage_width && size.height == damage_height;
}

bool hardware(const cgpui::RendererBackendInfo& info) {
  return validate_pixel_backend_info(cgpui::RendererBackend::vulkan, info) &&
         !info.software_adapter && info.adapter_luid && *info.adapter_luid &&
         info.vendor_id && info.device_generation == 1;
}

// Each card contributes three draws with the same clip. The moving badge
// and the overlay contribute one more of each kind, without a card clip.
constexpr std::size_t per_kind = 49;
bool balanced(const cgpui::RendererDrawCounts& counts, std::size_t n, unsigned layer) {
  const auto text = layer & 1, image = layer >> 1;
  return !counts.saturated && counts.solid_rect_count == n && counts.rounded_rect_count == n &&
         counts.box_shadow_count == n && counts.total_count == 3 * n + text + image && counts.text_count == text &&
         !counts.text_selection_count && !counts.text_caret_count && counts.image_count == image &&
         !counts.backdrop_blur_count && !counts.effect_count;
}
} // namespace

int measure_plain_damage_workload(bool partial, bool mixed) {
  using namespace cgpui;
  using Clock = std::chrono::steady_clock;
  using Ns = std::chrono::nanoseconds;
  if (_putenv_s("CGPUI_VULKAN_PARTIAL_REDRAW", partial ? "1" : "") ||
      !AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(),
                                    DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return 50;
  RendererPixelTestWindow window(L"CGPUIDamagePlain", L"Vulkan damage measurement");
  if (!window.valid()) return 51;
  const auto size = window.resize_client(damage_width, damage_height);
  if (!fixed_size(size)) return 52;
  auto renderer = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = size, .scale = {1}, .transparent_background = false});
  if (!renderer || !*renderer) return 53;
  const auto info = (*renderer)->backend_info();
  if (!hardware(info)) return 54;

  std::vector<PlainSample> samples(damage_warmup + damage_frames);
  Clock::time_point previous{};
  bool reduced = false;
  for (unsigned i = 0; i < samples.size(); ++i) {
    pump_messages();
    if (!fixed_size(window.framebuffer_size())) return 52;
    const auto start = Clock::now();
    auto frame = wait_for_test_frame(**renderer);
    if (!frame || !*frame) return 55;
    paint_damage_workload(**frame, i, mixed);
    if (!(*frame)->present()) return 56;
    const auto finish = Clock::now();
    auto& sample = samples[i];
    sample.wall_ns = std::chrono::duration_cast<Ns>(finish - start).count();
    if (i) sample.interval_ns = std::chrono::duration_cast<Ns>(finish - previous).count();
    previous = finish;
    if (sample.wall_ns <= 0 || (i && sample.interval_ns < sample.wall_ns)) return 57;

    const auto* snapshot = (*renderer)->last_frame_diagnostic_snapshot();
    const auto layer = mixed ? damage_overlay(i) : 0;
    if (!snapshot || (*renderer)->last_frame_pixels() || !balanced(snapshot->planned_draws, per_kind, layer) ||
        (mixed && !damage_overlay_ok(*snapshot, i))) return 58;
    const auto n = snapshot->submitted_draws.solid_rect_count;
    if (n != per_kind) {
      // The badge's damage spans two card rows and two to four columns.
      if (!partial || !i || layer || (n != 5 && n != 7 && n != 9)) return 58;
      if (i >= damage_warmup) reduced = true;
    }
    if (!balanced(snapshot->submitted_draws, n, layer)) return 58;
    sample.draws = snapshot->submitted_draws.total_count;
  }
  if (partial && !reduced) return 59;
  // The backend identity reads driver properties. Keep it out of the series.
  const auto last = (*renderer)->backend_info();
  if (!hardware(last) || last.adapter_luid != info.adapter_luid || last.vendor_id != info.vendor_id ||
      last.adapter_name != info.adapter_name || !fixed_size(window.framebuffer_size())) return 60;
  renderer->reset();

  std::cout << "damage.plain mode=" << (partial ? "plain-partial" : "plain-full")
      << " luid=" << *info.adapter_luid << " vendor=" << info.vendor_id << " software=0"
      << " width=" << damage_width << " height=" << damage_height
      << " warmup=" << damage_warmup << " frames=" << damage_frames << " period=" << damage_period
      << (mixed ? " mixed=1" : "") << '\n';
  for (std::size_t i = 0; i < samples.size(); ++i) {
    const auto& sample = samples[i];
    std::cout << "damage.return i=" << i << " draws=" << sample.draws
        << " wall_ns=" << sample.wall_ns << " interval_ns=" << sample.interval_ns << '\n';
  }
  std::cout << "damage.end frames=" << samples.size() << std::endl;
  return std::cout ? 0 : 61;
}

} // namespace cgpui_test
