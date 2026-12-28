// Opt-in measurement executable only. Never link these replacements into the scenes.
#include "progress.hpp"
#include "window.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <optional>
#include <string_view>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
struct Allocations {
  std::size_t calls = 0;
  std::size_t bytes = 0;
};
thread_local Allocations* active = nullptr;

struct Metrics {
  std::uint64_t backend_ns;
  std::uint64_t submit_ns;
  std::size_t upload_bytes;
  std::size_t draws;
};
struct Sample {
  long long elapsed_ns;
  Allocations allocations;
  std::size_t commands;
  int percent;
  std::optional<Metrics> metrics;
};

int count(std::string_view arg) {
  int n = 0;
  const auto end = arg.data() + arg.size();
  auto result = std::from_chars(arg.data(), end, n);
  return result.ec == std::errc{} && result.ptr == end && n >= 0 && n <= 100000 ? n : -1;
}

const char* backend_name(cgpui::RendererBackend backend) {
  switch (backend) {
    case cgpui::RendererBackend::dx12: return "dx12";
    case cgpui::RendererBackend::vulkan: return "vulkan";
    case cgpui::RendererBackend::metal: return "metal";
    default: return "unknown";
  }
}
} // namespace

// Count successful ordinary C++ allocations on the thread driving the UI.
// Aligned allocation, malloc, other threads and GPU allocations are not observed.
void* operator new(std::size_t size) {
  void* data = std::malloc(size ? size : 1);
  if (!data) throw std::bad_alloc{};
  if (active) {
    ++active->calls;
    active->bytes += size;
  }
  return data;
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

int main(int argc, char** argv) {
  const int warmup = argc == 3 ? count(argv[1]) : -1;
  const int samples = argc == 3 ? count(argv[2]) : -1;
  if (warmup < 0 || samples < 1) {
    std::cerr << "Usage: lab_progress_probe WARMUP SAMPLES (0..100000, samples > 0)\n";
    return 2;
  }
  const int total = 1 + warmup + samples;
  std::vector<Sample> rows;
  rows.reserve(total);
  lab::Progress scene;
  cgpui::RendererBackendInfo backend;
  cgpui::Size size;
  float scale = 0;
  bool failed = false;
  Allocations allocations;
  const auto start = Clock::now();
  active = &allocations;
  const int result = lab::run(scene, "CGPUI - Progress baseline", [&](const cgpui::ViewContext& cx) {
    const auto now = Clock::now();
    active = nullptr;
    const auto info = cx.renderer.backend_info();
    const auto stats = cx.diagnostics_snapshot().last_frame_statistics;
    if (rows.empty()) {
      backend = info;
      size = cx.viewport_size;
      scale = cx.scale.value;
    }
    if (!stats || stats->present_count != 1 || !stats->submitted_command_count ||
        stats->skipped_command_count || stats->frame_index != static_cast<int>(rows.size()) + 1 ||
        info.backend == cgpui::RendererBackend::unknown || info.backend != backend.backend ||
        info.device_generation != backend.device_generation || info.adapter_luid != backend.adapter_luid ||
        info.vendor_id != backend.vendor_id || info.adapter_name != backend.adapter_name ||
        info.software_adapter != backend.software_adapter ||
        cx.scale.value != scale || size.width != cx.viewport_size.width ||
        size.height != cx.viewport_size.height) {
      failed = true;
      cx.application.quit();
      return;
    }
    std::optional<Metrics> metrics;
    if (const auto& frame = stats->renderer_frame) {
      if (frame->timings.saturated || frame->upload_bytes.saturated ||
          frame->submitted_draws.saturated || frame->dropped_resource_count ||
          frame->unsupported_primitive_count || frame->missing_submission_resource_count) {
        failed = true;
        cx.application.quit();
        return;
      }
      metrics = Metrics{frame->timings.total_nanoseconds, frame->timings.queue_submission_nanoseconds,
                        frame->upload_bytes.total_byte_count, frame->submitted_draws.total_count};
    }
    rows.push_back({std::chrono::duration_cast<std::chrono::nanoseconds>(now - start).count(),
                    allocations, stats->submitted_command_count, scene.percent(), metrics});
    if (rows.size() == total) {
      cx.application.quit();
      return;
    }
    allocations = {};
    active = &allocations;
    scene.set_percent(scene.percent() == 25 ? 75 : 25);
    cx.request_render();
  });
  active = nullptr;
  if (result || failed || rows.size() != total) {
    std::cerr << "Incomplete run or presentation, device, scale or viewport changed\n";
    return 3;
  }
  std::cout << "progress-v1 " << backend_name(backend.backend) << ' ' << backend.software_adapter
            << ' ' << backend.vendor_id << ' ' << backend.adapter_luid.value_or(0)
            << ' ' << size.width << ' ' << size.height << ' ' << scale << '\t'
            << backend.adapter_name << '\n';
  for (const auto& row : rows) {
    std::cout << row.elapsed_ns << ' ' << row.allocations.calls << ' ' << row.allocations.bytes
              << ' ' << row.commands << ' ' << row.percent;
    if (const auto& m = row.metrics) {
      std::cout << ' ' << m->backend_ns << ' ' << m->submit_ns << ' ' << m->upload_bytes
                << ' ' << m->draws;
    }
    std::cout << '\n';
  }
  return 0;
}
