#include <iostream>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
#include "scene.hpp"
#include "subtitle_file.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#ifdef _WIN32
#include "cgpui/media/mf.hpp"
#include "cgpui/media/xaudio.hpp"
#include <windows.h>
#include <shellapi.h>

int main() {
  int argc = 0;
  std::unique_ptr<wchar_t*, decltype(&LocalFree)> args(CommandLineToArgvW(GetCommandLineW(), &argc), &LocalFree);
  if (!args) return 2;
  const auto argv = args.get();
  const auto fallback = _wgetenv(L"CGPUI_MEDIA_FILE");
  constexpr auto enumerate = cgpui::media::xaudio_devices;
  constexpr auto subscribe = cgpui::media::watch_xaudio_devices;
  constexpr auto pinned = cgpui::media::open_xaudio_device;
#else
#include "cgpui/media/mjpeg.hpp"
#ifdef __APPLE__
#include "cgpui/media/audiofile.hpp"
#include "cgpui/media/coreaudio.hpp"
#include "cgpui/media/coreaudio_devices.hpp"
#else
#include "cgpui/media/pulse.hpp"
#include "cgpui/media/sndfile.hpp"
#endif

int main(int argc, char** argv) {
  const auto fallback = std::getenv("CGPUI_MEDIA_FILE");
#ifdef __APPLE__
  constexpr auto enumerate = cgpui::media::coreaudio_devices;
  constexpr auto subscribe = cgpui::media::watch_coreaudio_devices;
  constexpr auto pinned = cgpui::media::open_coreaudio_device;
  constexpr auto sound = cgpui::media::open_audiofile;
  constexpr auto output = cgpui::media::open_coreaudio;
#else
  constexpr auto enumerate = cgpui::media::pulse_devices;
  constexpr auto subscribe = cgpui::media::watch_pulse_devices;
  constexpr auto pinned = cgpui::media::open_pulse_device;
  constexpr auto sound = cgpui::media::open_sndfile;
  constexpr auto output = cgpui::media::open_pulse;
#endif
#endif
  using namespace cgpui;
  using media::Phase;
  const bool choose = argc > 1 && std::filesystem::path(argv[1]) == "--outputs";
  const int first = choose ? 2 : 1;
  const auto path = argc > first ? argv[first] : fallback;
  if (argc > first + 2 || !path || !*path) {
    std::cerr << "Usage: lab_media [--outputs] [LOCAL_FILE [LOCAL_SRT]]  (or set CGPUI_MEDIA_FILE)\n";
    return 2;
  }
  std::shared_ptr<const media::Subtitles> track;
  if (argc == first + 2) {
    auto parsed = lab::media::load_srt(argv[first + 1]);
    if (!parsed) {
      std::cerr << "Cannot load local SRT: " << (parsed.error() == media::Error::limit ? "limit exceeded" :
          parsed.error() == media::Error::io ? "not a readable local file" : "invalid UTF-8 SRT") << '\n';
      return 2;
    }
    track = std::make_shared<media::Subtitles>(std::move(*parsed));
  }
  lab::media::OutputSource outputs;
  if (choose) outputs = {subscribe, enumerate, pinned};
  auto app = Application::create();
  if (!app) return 1;
#ifdef _WIN32
  lab::media::Scene scene(path, media::open_mf, media::open_xaudio, std::move(outputs));
#else
  // Select a decoder here; only the session worker opens the file.
  auto ext = std::filesystem::path(path).extension().string();
  for (auto& c : ext)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
  lab::media::Scene scene(path, ext == ".avi" ? media::open_avi_mjpeg : sound, output, std::move(outputs));
#endif
  if (track && !scene.player.set_subtitles(std::move(track))) {
    std::cerr << "Cannot attach subtitles to this media source\n";
    return 3;
  }
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("CGPUI   /   Media player").size(900, 660).to_descriptor();
  const bool smoke = std::getenv("CGPUI_EXIT_AFTER_FIRST_FRAME") != nullptr;
  bool started = false;
  static bool complete = false;
#ifdef __APPLE__
  // Cocoa quit may terminate the process before app->run returns. A failed
  // first-frame smoke must not be reported as a successful window close.
  if (smoke && std::atexit([] { if (!complete) std::_Exit(3); }) != 0) return 3;
#endif
  if (smoke) options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!started) {
        started = true;
        (void)frame.schedule_timer(35'000, [](const ViewContext& timeout) { timeout.application.quit(); });
      }
      const auto& p = scene.player.playback();
      // A paused timeline never advances through an initial gap. Only the
      // first-picture probe seeks; interactive playback starts at zero.
      if (scene.ready && p.phase == Phase::paused && !p.frame && p.position < p.format.video_start) {
        if (scene.session.seek(p.format.video_start)) frame.request_render();
        else frame.application.quit();
        return;
      }
      const auto available = scene.outputs_ready();
      if (available == false) {
        std::cerr << "No audio outputs available for selection\n";
        frame.application.quit();
        return;
      }
      complete = available.value_or(false) && scene.ready && p.phase == Phase::paused &&
          (p.format.width ? p.frame && scene.player.uploads() : p.format.channels && p.metrics.submitted);
      if (complete || p.phase == Phase::failed || !scene.ready) frame.application.quit();
    });
  };
  const auto result = app->run(scene, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  const bool failed = scene.player.playback().phase == Phase::failed;
  if (failed || (smoke && !complete)) std::cerr << "Media player: " << scene.player.state_label() << '\n';
  return result ? result : (failed || (smoke && !complete) ? 3 : 0);
}
#else
int main() {
  std::cerr << "lab_media requires Windows, Linux or macOS; no native adapter on this platform.\n";
  return 2;
}
#endif
