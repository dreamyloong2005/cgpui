#include "source.hpp"
#include "trace.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/renderer/renderer_backend.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <array>
#include <charconv>
#include <iostream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace svg_windows {
using namespace cgpui;
namespace {
class Scene final : public View {
 public:
  explicit Scene(Source make) : source(make) {}
  bool alternate = false;
  bool valid = true;
  std::uint64_t paint_ns = 0;
  std::array<bool, 2> uploaded{};
  void paint(PaintList& list, Size viewport) override {
    const auto begin = Clock::now();
    list.fill_rect({{}, viewport}, Color{0, 0, 0, 1});
    auto& image = images[alternate];
    if (!image.id.value) image = source(alternate);
    if (image.id.value != (alternate ? 402u : 401u) || image.bitmap.pixels.size() != 96 * 64 * 4) {
      valid = false;
      return;
    }
    if (!uploaded[alternate]) list.upload_image(image);
    list.draw_image({{alternate ? 176.f : 128.f, 88}, {96, 64}}, describe_image_asset(image));
    paint_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count();
  }

 private:
  Source source;
  std::array<ImageAsset, 2> images;
};

unsigned parse(int argc, char** argv, Trace& trace) {
  if (argc < 3) return 0;
  trace.backend = argv[1];
  if (trace.backend == "dx12") trace.requested = RendererBackend::dx12;
  else if (trace.backend == "vulkan") trace.requested = RendererBackend::vulkan;
  else if (trace.backend == "metal") trace.requested = RendererBackend::metal;
  else return 0;
  const std::string_view mode = argv[2];
  if (argc == 3 && mode == "start") return 1;
  if (argc != 4) return 0;
  if (mode == "pixels") {
    trace.output = argv[3];
    if (!std::filesystem::create_directory(trace.output)) return 0;
    return 4;
  }
  if (mode != "steady") return 0;
  const std::string_view count = argv[3];
  unsigned value = 0;
  const auto end = count.data() + count.size();
  const auto result = std::from_chars(count.data(), end, value);
  return result.ec == std::errc{} && result.ptr == end && value >= 3 && value <= 100000 ? value : 0;
}
} // namespace

int run(int argc, char** argv, bool vector, Source source) try {
  Trace trace;
  const auto total = parse(argc, argv, trace);
  if (!total) {
    std::cerr << "Expected BACKEND start | steady TOTAL_FRAMES | pixels NEW_DIRECTORY\n";
    return 2;
  }
  trace.rows.reserve(total);
  Scene scene(source);
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  bool done = false;
  trace.start = Clock::now();
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("SVG archive probe").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    if (!trace.output.empty()) observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_error_callback([](const Error& e) { std::cerr << e.message << '\n'; });
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!scene.valid || !trace.observe(frame, scene.alternate, !scene.uploaded[scene.alternate], scene.paint_ns)) {
        frame.application.quit();
        return;
      }
#ifdef _WIN32
      if (total == 1) {
        LARGE_INTEGER tick{}, frequency{};
        if (!QueryPerformanceCounter(&tick) || !QueryPerformanceFrequency(&frequency)) {
          frame.application.quit();
          return;
        }
        std::cout << "svg-window-qpc-v1 " << tick.QuadPart << ' ' << frequency.QuadPart << '\n';
      }
#endif
      const auto n = static_cast<unsigned>(trace.rows.size());
      scene.uploaded[scene.alternate] = true;
      if (observer && n > 1 && !trace.save(ticket, n - 2)) {
        frame.application.quit();
        return;
      }
      if (n == total) {
        done = true;
        frame.application.quit();
        return;
      }
      scene.alternate = observer ? n == 2 : n % 2 == 1;
      if (observer) ticket = observer->request_capture(frame.runtime, frame.window_runtime_id);
      else frame.request_render();
    });
  };
  const int result = app->run(scene, [&](const RenderSurfaceDescriptor& surface) {
#ifdef _WIN32
    if (trace.requested == RendererBackend::dx12) return create_dx12_renderer(surface);
#endif
#if defined(_WIN32) || defined(__linux__)
    return create_vulkan_renderer(surface);
#else
    return create_renderer(surface);
#endif
  }, options);
  if (result || !done || trace.rows.size() != total) {
    std::cerr << "Probe failed: status=" << result << " frames=" << trace.rows.size() << '/' << total
              << " capture=" << static_cast<int>(ticket.status()) << '\n';
    return 4;
  }
  trace.print(vector);
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 4;
}
} // namespace svg_windows
