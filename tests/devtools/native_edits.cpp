// Real preview windows, injected panel input. No direct calls to the edit model.
#include "edits_capture.hpp"
#include "live_fixture.hpp"
#include "live_saves.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "../../examples/inspector/session.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
using namespace cgpui;
using Clock = std::chrono::steady_clock;
enum class Step { initial, edited, undone, back, reset, width, rejected, reloaded, override_again, closed };
constexpr auto replacement = R"({"schema":1,"scene":"progress","parameters":{"fill":"#00FF00"},
  "layout":{"demo/slider":{"width":128}}})";

struct Probe {
  const live_test::Fixture& source;
  std::string_view backend;
  bool allow_software;
  inspector::Session session;
  std::unique_ptr<FrameObserver> detached;
  RendererBackendInfo device;
  Clock::time_point deadline;
  TimerId timer;
  Step step = Step::initial;
  CaptureTicket a, b;
  std::uint64_t revision = 0;
  bool success = false;

  bool advance(const ViewContext& cx) {
    Window tool(cx.runtime, session.tool);
    auto key = [&](std::uint32_t code) {
      tool.with_context([&](const ViewContext& view) {
        view.test_context().dispatch_keystroke(KeyboardKey{.key_code = code});
      });
    };
    auto click = [&](Point point) {
      tool.with_context([&](const ViewContext& view) {
        view.test_context().dispatch_pointer_button(MouseButton::left, true, point);
        view.test_context().dispatch_pointer_button(MouseButton::left, false, point);
      });
    };
    switch (step) {
      case Step::initial: key(115); key(39); break; // F4, Right: change fill
      case Step::edited: key('Z'); break;
      case Step::undone: click({774, 136}); key(27); break; // leave the page, keep the change
      case Step::back: key(115); key('R'); break;
      case Step::reset:
        click({774, 136});
        click({703, 348});
        key('E'); // Explicit export; verify that the watched file remains intact before saving.
        break;
      case Step::width: source.replace(live_test::broken); break;
      case Step::rejected: source.replace(replacement); break;
      case Step::reloaded: click({774, 136}); click({703, 348}); break;
      case Step::override_again: {
        const auto* record = cx.runtime.window_runtime_record(session.tool);
        if (!record || !record->window) return false;
        record->window->request_close();
        break;
      }
      case Step::closed: success = true; return false;
    }
    step = Step(int(step) + 1);
    a = b = {};
    deadline = Clock::now() + std::chrono::seconds(10);
    return true;
  }

  bool tick(const ViewContext& cx) {
    if (Clock::now() > deadline || session.timeline.active()) return false;
    const bool edited = step == Step::edited || step == Step::back || step == Step::width ||
                        step == Step::rejected || step == Step::override_again;
    const auto* live = session.live_progress();
    if (step == Step::closed) {
      // Do not drive any preview frames to release the tool. Once it has
      // detached on its own, check the remaining windows with a fresh observer.
      if (Window(cx.runtime, session.tool).active() || live || session.observer) return true;
      if (!detached) detached = std::make_unique<FrameObserver>(cx.runtime);
    } else {
      if (!session.observer || !Window(cx.runtime, session.tool).active()) return false;
      if (!live || !live->revision() || session.ticket.status() == CaptureStatus::pending) return true;
      if (step == Step::rejected && !live->error()) return true;
      if (!a.id().request && (step == Step::initial || step == Step::reloaded)) {
        if (live->revision() == revision) return true;
        if (live->revision() < revision) return false;
        revision = live->revision();
      }
      if (revision != live->revision() || live->error().has_value() != (step == Step::rejected) ||
          session.editing != (step != Step::initial && step != Step::back) ||
          session.edits().dirty() != edited) return false;
      if (step == Step::initial && !a.id().request) {
        const auto system = native_probe::system_of(cx, session.root);
        device = cx.renderer.backend_info();
        std::cout << "system=" << system << " backend=" << native_probe::backend_name(device.backend)
                  << " adapter=" << device.adapter_name << " software=" << device.software_adapter
                  << " input=injected physical=unverified\n";
        if (system.empty() || native_probe::system_of(cx, session.other) != system ||
            native_probe::system_of(cx, session.tool) != system ||
            native_probe::backend_name(device.backend) != backend || (device.software_adapter && !allow_software) ||
            !native_probe::same_device(device, Window(cx.runtime, session.tool).backend_info())) return false;
      }
    }
    if (!a.id().request) {
      auto& observer = detached ? *detached : *session.observer;
      a = observer.request_capture(cx.runtime, session.root);
      b = observer.request_capture(cx.runtime, session.other);
      if (!a.id().request || !b.id().request) return false;
    }
    if (a.status() == CaptureStatus::pending || b.status() == CaptureStatus::pending) return true;
    const float width = step == Step::width || step == Step::rejected ? 192 :
                        step == Step::override_again ? 120 : step >= Step::reloaded ? 128 : 200;
    if (!edits_probe::verify(a, session.root, device, true, edited, width) ||
        !edits_probe::verify(b, session.other, device, false, edited, width)) return false;
    {
      const auto* expected = step == Step::rejected ? live_test::broken :
                             step >= Step::reloaded ? replacement : live_test::fixed;
      std::ifstream input(source.file, std::ios::binary);
      if (!input || std::string(std::istreambuf_iterator<char>(input), {}) != expected) return false;
    }
    std::cout << "phase=" << int(step) << " source=" << revision << " edited=" << edited
              << " width=" << width << " pixels=ok values=25/75 file=unchanged\n";
    return advance(cx);
  }
};
} // namespace

int main(int argc, char** argv) {
  const std::string_view backend = argc > 1 ? argv[1] : "";
  const bool software = argc == 4 && std::string_view(argv[3]) == "--allow-software";
  if ((argc != 3 && !software) || (backend != "dx12" && backend != "vulkan" && backend != "metal") ||
      !std::filesystem::is_directory(argv[2])) {
    std::cerr << "Expected lab_edits_probe dx12|vulkan|metal <directory> [--allow-software]\n";
    return 2;
  }
  live_test::Fixture source(argv[2]);
  source.replace(live_test::fixed);
  Probe probe{source, backend, software};
  auto app = Application::create();
  if (!app) return 3;
  lab::Progress scene;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Progress edits").size(400, 240).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.session.live_path = source.file;
    probe.session.editing_enabled = true;
    probe.session.attach(cx, false);
    probe.deadline = Clock::now() + std::chrono::seconds(15);
    probe.timer = cx.runtime.schedule_repeating_timer(15, [&](const ViewContext& tick) {
      if (probe.tick(tick)) return;
      (void)tick.runtime.cancel_timer(probe.timer);
      tick.application.quit();
    });
  };
  const int status = app->run(scene, [](const RenderSurfaceDescriptor& s) { return create_renderer(s); }, options);
  if (status || !probe.success) {
    std::cerr << "edits failed: status=" << status << " phase=" << int(probe.step)
              << " editing=" << probe.session.editing << " captured=" << int(probe.a.status())
              << '/' << int(probe.b.status()) << " timed_out=" << (Clock::now() > probe.deadline) << '\n';
    return 4;
  }
  std::cout << "edits ok: windows=2 phases=10 undo=ok reset=ok reload=ok close=restored\n";
}
