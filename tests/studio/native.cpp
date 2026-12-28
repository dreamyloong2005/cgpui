// Opt-in native windows and renderer. Injected events, not physical input.
#include "probe_data.hpp"
#include "probe_field.hpp"
#include "cgpui/renderer/renderer_backend.hpp"

#include <cstdlib>
#include <filesystem>

namespace {
using namespace studio_probe;

bool validate(std::string_view backend, std::string_view system, Files& files) {
  const auto local = [](const auto& file) {
    std::error_code error;
    return file.is_absolute() && std::filesystem::is_regular_file(file, error);
  };
  if (!local(files.library) || !local(files.document)) {
    std::cerr << "Set absolute CGPUI_PDFIUM and CGPUI_PDF_FIXTURE (300-page lab_pdf fixture)\n";
    return false;
  }
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (!enabled || std::string_view(enabled) != "1") {
#ifdef _WIN32
    std::cerr << "Studio on Windows requires CGPUI_TEST_AUDIO=1\n";
    return false;
#else
    // Never open a device just because a movie path was inherited.
    files.movie.clear();
#endif
  } else if (!local(files.movie)) {
    std::cerr << "Set absolute CGPUI_MEDIA_FILE (audio + video, at least 2 s)\n";
    return false;
  }
#else
  files.movie.clear();
#endif
#ifdef _WIN32
  return (backend == "dx12" || backend == "vulkan") && system == "win32";
#elif defined(__linux__)
  return backend == "vulkan" && (system == "x11" || system == "wayland");
#else
  return backend == "metal" && system == "cocoa";
#endif
}

int run(Probe& probe, std::string_view name) {
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("studio.native").size(1200, 690).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.workspace.attach(cx);
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_error_callback([](const cgpui::Error& error) { std::cerr << error.message << '\n'; });
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (probe.stopped) return;
      if (probe.busy) {
        // Wayland may present the first child frame inside Ctrl+F.
        if (probe.phase == "child" && frame.window_runtime_id != frame.runtime.root_window_runtime_id())
          (void)frame.schedule_timer(1, [](const ViewContext& child) { child.request_render(); });
        return;
      }
      probe.busy = true;
      if (!probe.step(frame)) probe.stop(frame);
      probe.busy = false;
    });
  };
  configure_loop(options);
  std::cout << "studio requested_backend=" << name << " requested_system=" << probe.system << std::endl;
  probe.start = Clock::now();
  const auto result = app->run(*probe.main, [&](const RenderSurfaceDescriptor& surface) {
#ifdef _WIN32
    if (probe.backend == RendererBackend::dx12) return create_dx12_renderer(surface);
#endif
#if defined(_WIN32) || defined(__linux__)
    return create_vulkan_renderer(surface);
#else
    return create_renderer(surface);
#endif
  }, options);
  if (!result && probe.stopped && probe.phase == "done") return 0;
  const auto pdf = probe.panels.book.reader.status();
  const auto movie = probe.panels.movie.status();
  const auto map = probe.panels.atlas.map.stats();
  std::cerr << "studio failed result=" << result << " phase=" << probe.phase
            << " frames=" << probe.frames << " windows=" << probe.workspace.windows.size()
            << " system=" << lab::dock::system_name(probe.workspace.system)
            << " dock=" << probe.workspace.status << " map=" << probe.panels.atlas.map.visible_error()
            << " tiles=" << map.ready << "/" << map.visible << " deferred=" << probe.panels.deferred
            << " rounds=" << probe.rounds << " page=" << pdf.page << "/" << pdf.pages << " pdf=" << pdf.error
            << " movie=" << int(movie.phase) << " error=" << (movie.error ? int(*movie.error) : -1)
            << " played=" << movie.metrics.played << " elapsed_ms=" << elapsed(probe.start) << '\n';
  return 4;
}
} // namespace

int main(int argc, char** argv) try {
  auto files = lab::studio::environment();
  if (argc != 4 || std::string_view(argv[2]) != "--system" || !validate(argv[1], argv[3], files)) {
    std::cerr << "Expected lab_studio_probe dx12|vulkan|metal --system win32|x11|wayland|cocoa\n";
    return 2;
  }
  studio_probe::Probe probe(std::move(files));
  const std::string_view name = argv[1];
  probe.backend = name == "dx12" ? cgpui::RendererBackend::dx12 :
                  name == "vulkan" ? cgpui::RendererBackend::vulkan : cgpui::RendererBackend::metal;
  probe.system = argv[3];
  return run(probe, name);
} catch (const std::exception& e) {
  std::cerr << "studio failed: " << e.what() << '\n';
  return 4;
}
