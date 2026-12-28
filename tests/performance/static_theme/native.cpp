// Only this program counts ordinary C++ allocations on the UI thread.
#include "scene.hpp"
#include "trace.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/renderer/renderer_backend.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#ifdef _WIN32
#include "../../support/win32_desktop_test_support.hpp"
#endif

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>

namespace {
thread_local lab::static_theme::Allocations* active = nullptr;
struct StopCounting {
  ~StopCounting() { active = nullptr; }
};
using Clock = std::chrono::steady_clock;
} // namespace

void* operator new(std::size_t bytes) {
  auto* ptr = std::malloc(bytes ? bytes : 1);
  if (!ptr) throw std::bad_alloc{};
  if (active) {
    ++active->calls;
    active->bytes += bytes;
  }
  return ptr;
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

int main(int argc, char** argv) try {
  using namespace cgpui;
  using namespace lab::static_theme;
  const bool reserve = argc == 5 && std::string_view(argv[4]) == "reserve";
  if (argc != 4 && !reserve) {
    std::cerr << "lab_static_theme BACKEND stable|alternate plain|observed [reserve]\n";
    return 2;
  }
  const std::string_view backend = argv[1], mode = argv[2], path = argv[3];
  RendererBackend requested = RendererBackend::unknown;
#if defined(_WIN32)
  if (backend == "dx12") requested = RendererBackend::dx12;
#endif
#if defined(_WIN32) || defined(__linux__)
  if (backend == "vulkan") requested = RendererBackend::vulkan;
#elif defined(__APPLE__)
  if (backend == "metal") requested = RendererBackend::metal;
#endif
  if (requested == RendererBackend::unknown || (mode != "stable" && mode != "alternate") ||
      (path != "plain" && path != "observed")) return 2;
#ifdef _WIN32
  cgpui_test::Win32DesktopTestLease desktop{cgpui_test::DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
#endif
  const bool observed = path == "observed";
  Trace trace(requested, observed);
  Scene scene(mode == "stable" ? Scenario::stable : Scenario::alternate,
              reserve ? Reservation::reserved : Reservation::baseline);
  std::unique_ptr<FrameObserver> observer;
  unsigned index = 0;
  Allocations allocations;
  const StopCounting stop_before_storage_expires;
  const auto start = Clock::now();
  active = &allocations;
  auto app = Application::create();
  if (!app) {
    std::cerr << app.error().message << '\n';
    return 3;
  }
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Static theme baseline").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    if (reserve) enable_reservation(cx.runtime);
    if (observed) {
      observer = std::make_unique<FrameObserver>(cx.runtime);
      observer->set_ui_timing(true);
    }
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
      active = nullptr;
      const auto info = frame.renderer.backend_info();
      const auto sample = observer ? observer->latest(frame.window_runtime_id) : nullptr;
      if (!scene.valid_frame(index) || !trace.append(frame.diagnostics_snapshot(), info, frame.scale.value,
              sample.get(), scene.dark(), elapsed.count(), allocations, scene.attempts())) {
        std::cerr << "Invalid static frame " << index << '\n';
        frame.application.quit();
        return;
      }
      if (++index == Trace::total) return frame.application.quit();
      allocations = {};
      active = &allocations;
      scene.advance();
      frame.request_render();
    });
  };
  const auto result = app->run(scene, [&](const RenderSurfaceDescriptor& surface) {
#ifdef _WIN32
    if (requested == RendererBackend::dx12) return create_dx12_renderer(surface);
#endif
#if defined(_WIN32) || defined(__linux__)
    return create_vulkan_renderer(surface);
#else
    return create_renderer(surface);
#endif
  }, options);
  active = nullptr;
  if (reserve) std::cout << "theme.reserve bytes=" << reserve_bytes << '\n';
  return !result && index == Trace::total && trace.write(std::cout, mode) ? 0 : 4;
} catch (const std::exception& error) {
  active = nullptr;
  std::cerr << error.what() << '\n';
  return 5;
}
