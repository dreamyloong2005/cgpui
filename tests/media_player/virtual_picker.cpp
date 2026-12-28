// Real backend, fake window. The driver owns both sinks and checks the
// server route independently of labels, session state and button events.
#include <iostream>

#if defined(__linux__) && !defined(__ANDROID__)
#include "../../examples/media/scene.hpp"
#include "private_pulse.hpp"
#include "cgpui/media/avi.hpp"
#include "cgpui/media/pulse.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using lab::media::Scene;
using Clock = std::chrono::steady_clock;

bool exercise(const std::filesystem::path& file) {
  cgpui::TestApp app;
  cgpui::FrameObserver observer(app);
  auto scene = std::make_unique<Scene>(file, open_avi, open_pulse,
      lab::media::OutputSource{watch_pulse_devices, pulse_devices, open_pulse_device});
  auto& session = scene->session;
  session.set_muted(true);
  session.set_volume(0);
  const auto source = session.status().source;
  auto w = app.open_window(cgpui::WindowOptions{}.size(720, 480), std::move(scene));
  const auto state = [&] { return session.status(); };
  const auto label = [&] {
    const auto frame = observer.latest(w);
    if (frame) for (const auto& node : frame->nodes)
      if (node.name == "Next audio output" && node.enabled) return node.value;
    return std::string{};
  };
  const auto until = [&](auto ready) {
    const auto deadline = Clock::now() + 8s;
    do {
      app.run_until_parked();
      if (ready()) return true;
      std::this_thread::sleep_for(2ms);
    } while (Clock::now() < deadline);
    return false;
  };
  const auto settle = [&](Phase phase) {
    return until([&] {
      const auto p = state();
      if (p.phase != phase || p.needs_poll() || !p.muted || p.volume != 0 || p.metrics.played ||
          p.source != source || p.wants_play || p.position != 0us) return false;
      w.draw_frame();
      return !w.root_view_as<Scene>()->ticking();
    });
  };
  const auto fail = [&](int line) {
    const auto p = state();
    std::cerr << "picker.failed line=" << line << " phase=" << int(p.phase) << " generation=" << p.generation
              << " frames=" << w.render_snapshot().present_count << " lost=" << p.output_lost << '\n';
    return false;
  };
#define CHECK(...) do { if (!(__VA_ARGS__)) return fail(__LINE__); } while (false)
  CHECK(source && settle(Phase::paused) && until([&] { return label() == "System default"; }));
  // Sink ordering is not part of the PulseAudio protocol.
  for (int i = 0; i < 2 && label() != "CGPUI_Initial_B"; ++i) {
    const auto generation = state().generation;
    w.dispatch_keystroke({.key_code = 'D'});
    CHECK(settle(Phase::paused) && state().generation == generation + 1);
  }
  CHECK(label() == "CGPUI_Initial_B" && state().metrics.submitted > 0);
  const auto generation = state().generation;
  std::cout << "picker.paused b" << std::endl;
  // No timer advance, draw_frame, input or redraw between the server
  // transition and seeing the new accessible value on the paused window.
  CHECK(until([&] { return label() == "Missing  /  CGPUI_Initial_B"; }));
  CHECK(state().phase == Phase::paused && state().generation == generation);
  w.dispatch_keystroke({.key_code = 'O'});
  CHECK(settle(Phase::failed) && state().output_lost && state().generation == generation + 1);
  std::cout << "picker.missing b" << std::endl;
  CHECK(until([&] { return label() == "CGPUI_Restored_B"; }));
  CHECK(state().phase == Phase::failed && state().output_lost && state().generation == generation + 1);
  std::cout << "picker.restored b" << std::endl;
  CHECK(private_pulse::acknowledge('R'));
  w.dispatch_keystroke({.key_code = 'O'});
  CHECK(settle(Phase::paused) && !state().output_lost && state().generation == generation + 2);
  CHECK(label() == "CGPUI_Restored_B" && state().metrics.submitted > 0);
  std::cout << "picker.retry b" << std::endl;
  CHECK(private_pulse::acknowledge('Q'));
  session.close();
  return state().phase == Phase::closed;
#undef CHECK
}
} // namespace
#endif

int main() {
#if defined(__linux__) && !defined(__ANDROID__)
  const auto folder = private_pulse::env("CGPUI_MEDIA_FIXTURE");
  std::error_code ec;
  const auto file = std::filesystem::path(folder) / "sync.avi";
  if (private_pulse::env("CGPUI_TEST_PRIVATE_PULSE") != "1" || !private_pulse::socket_ready() ||
      folder.empty() || !std::filesystem::is_regular_file(file, ec)) return 2;
  if (!exercise(file)) return 1;
  std::cout << "picker.ok virtual=1 hotplug=untested" << std::endl;
  return 0;
#else
  std::cerr << "Private PulseAudio picker test requires Linux\n";
  return 2;
#endif
}
