#include "../../examples/media/scene.hpp"
#include "../../examples/media/subtitle_file.hpp"
#include "caption_pixels.hpp"
#include "probe_fullscreen.hpp"
#include "probe_loop.hpp"
#include "still.hpp"
#include "cgpui/prelude.hpp"

#ifdef _WIN32
#include "cgpui/media/mf.hpp"
#include "cgpui/media/xaudio.hpp"
#elif defined(__linux__) && !defined(__ANDROID__)
#include "cgpui/media/avi.hpp"
#include "cgpui/media/pulse.hpp"
#elif defined(__APPLE__) && TARGET_OS_OSX
#include "cgpui/media/avi.hpp"
#include "cgpui/media/coreaudio.hpp"
#endif

#include <cstdlib>
#include <string_view>

namespace {
using namespace cgpui;
using namespace std::chrono_literals;
using media::Phase;

struct Check {
  std::string_view text;
  media::Time position;
  unsigned next;
};
constexpr Check steps[] = {
    {"First pulse\nLeft and right", 0s, 'C'}, {"", 0s, 'R'}, {"", 0s, 'C'},
    {"First pulse\nLeft and right", 0s, 39}, {"Second pulse", 1s, 39},
    {"", 2s, 39}, {"第四秒\nFourth second", 3s, 0},
};

struct Probe {
  lab::media::Scene& scene;
  std::string_view expected;
  bool check_fullscreen;
  bool avi;
  lab::media::probe::CaptionSurface surface;
  lab::media::probe::FullscreenCycle display;
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  Rect strip{};
  std::size_t step = 0, uploads = 0;
  bool done = false;

  bool tick(const ViewContext& cx) {
    if (done) return false;
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || !surface.observe(cx, *frame, expected)) return false;
    if (step == std::size(steps)) {
      const bool pending = display.tick(cx, scene, *observer, surface);
      if (!pending) done = display.complete();
      return pending;
    }
    auto& player = scene.player;
    const auto& s = player.playback();
    if (!scene.ready || s.error || !s.muted || s.volume) return false;
    if (s.phase == Phase::opening || s.phase == Phase::buffering || s.rate_pending) return true;
    const auto& check = steps[step];
    if (s.phase != Phase::paused || s.position != check.position || !s.frame || s.frame->pts != s.position ||
        player.subtitle() != check.text || s.rate != (step < 2 ? 1 : 1.25F)) return false;
    if (avi && (s.format.width != 320 || s.format.height != 180 || s.format.duration != 6s ||
                  s.format.channels != 2 || s.format.sample_rate != 48000 || !s.metrics.submitted ||
                  s.metrics.played || s.wants_play || s.frame->duration != 40ms)) return false;
    if (ticket.status() == CaptureStatus::pending) return true;
    if (ticket.status() == CaptureStatus::unavailable) {
      if (!step) {
        const auto cue = std::ranges::find(frame->nodes, "Subtitle", &NodeSample::name);
        if (cue == frame->nodes.end() || !cue->bounds) return false;
        strip = *cue->bounds;
        uploads = player.uploads();
        if (!uploads) return false;
      }
      if (player.uploads() != uploads + static_cast<std::size_t>(check.position / 1s)) return false;
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return ticket.status() == CaptureStatus::pending;
    }
    if (!lab::media::probe::caption_pixels(ticket, strip, check.text, step == 1 || step == 2)) return false;
    if (!check.next) {
      if (check_fullscreen) {
        ++step;
        ticket = {};
        cx.request_render();
        return true;
      }
      done = true;
      return false;
    }
    ++step;
    ticket = {};
    cx.test_context().dispatch_keystroke({.key_code = check.next});
    cx.request_render();
    return true;
  }
};
} // namespace

int main(int argc, char** argv) {
  if ((argc != 2 && argc != 3) || (argc == 3 && std::string_view(argv[2]) != "--fullscreen")) return 2;
  if (!lab::media::probe::CaptionSurface::accepts(argv[1])) return 2;
  auto track = lab::media::load_srt(std::filesystem::path(CGPUI_SOURCE_ROOT) / "examples/media/sync.srt");
  if (!track) return 2;
  bool avi = false;
#ifdef _WIN32
  const auto* enabled = _wgetenv(L"CGPUI_TEST_AUDIO");
  const auto* root = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
  if (!enabled || std::wstring_view(enabled) != L"1" || !root || !*root) return 2;
  lab::media::Scene scene(std::filesystem::path(root) / "sync.avi", media::open_mf, media::open_xaudio);
  std::cout << "source=MF output=XAudio2 muted=1\n";
#else
  std::filesystem::path path = "still";
  media::OpenDecoder decode = [](const auto&, auto) { return std::make_unique<lab::media::probe::Still>(); };
  media::OpenOutput output;
#if (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
  if (const auto* enabled = std::getenv("CGPUI_TEST_AUDIO"); enabled && std::string_view(enabled) == "1") {
    const auto* root = std::getenv("CGPUI_MEDIA_FIXTURE");
    if (!root || !*root) {
      std::cerr << "CGPUI_TEST_AUDIO=1 requires CGPUI_MEDIA_FIXTURE for AVI captions\n";
      return 2;
    }
    avi = true;
    path = std::filesystem::path(root) / "sync.avi";
    decode = media::open_avi;
#if defined(__APPLE__)
    output = media::open_coreaudio;
    std::cout << "source=AVI output=CoreAudio muted=1\n";
#else
    output = media::open_pulse;
    std::cout << "source=AVI output=PulseAudio muted=1\n";
#endif
  }
#endif
  lab::media::Scene scene(std::move(path), std::move(decode), std::move(output));
  if (!avi) std::cout << "source=synthetic_still output=none\n";
#endif
  scene.session.set_muted(true);
  scene.session.set_volume(0);
  if (!scene.player.set_subtitles(std::make_shared<media::Subtitles>(std::move(*track)))) return 2;
  Probe probe{scene, argv[1], argc == 3, avi};
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("media.captions").size(900, 660).to_descriptor();
  lab::media::probe::Loop loop;
  ObservationLimits limits;
  if (probe.check_fullscreen) limits.max_capture_bytes = 128 * 1024 * 1024; // Up to 8K UHD RGBA8.
  loop.configure(options, probe, [&](const ViewContext& frame) {
    if (!probe.tick(frame)) loop.stop(frame, probe.done);
  }, 20'000, limits);
  const int result = app->run(scene, [](const RenderSurfaceDescriptor& s) { return create_renderer(s); }, options);
  if (result || loop.failed || !probe.done) {
    std::cerr << "media.captions failed step=" << probe.step << " ticket=" << int(probe.ticket.status())
              << " phase=" << int(scene.player.playback().phase) << " result=" << result << '\n';
    return 1;
  }
  std::cout << "media.captions input=injected windowed_captures=" << std::size(steps)
            << " uploads=" << scene.player.uploads() << " physical=untested\n";
  return 0;
}
