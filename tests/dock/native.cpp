// Opt-in desktop probe. Input is injected, never a physical-input claim.
#include "../../examples/dock/workspace.hpp"
#include "restore_probe.hpp"
#include "drop_desktop.hpp"
#include "native_progress.hpp"
#include "../support/native_probe_loop.hpp"

#include "cgpui/dock/persistence.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;
using namespace lab::dock;

enum class Phase { start, root, moved, floating, closing, done };

Point center(Rect r) {
  return {r.origin.x + r.size.width / 2, r.origin.y + r.size.height / 2};
}

struct Probe {
  dock_test::DropDesktop desktop{native_desktop()};
  dock_test::NativeProgress progress;
  Workspace workspace{desktop};
  std::unique_ptr<Scene> main = make_workspace(workspace);
  RendererBackend backend{};
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  RuntimeDiagnosticsSnapshot baseline;
  Phase phase = Phase::start;
  int cycles = 0;
  int goal = 1;
  int frames = 0;
  std::string_view expected_system;
  RestoreProbe startup;
  std::string saved;
  std::string original;
  std::vector<double> float_frame_ms;
  bool busy = false;
  bool stopped = false;

  bool readback(WindowRuntimeId id, int count) const {
    auto frame = ticket.frame();
    auto pixels = ticket.pixels();
    if (!frame || !pixels || frame->key.window != id || frame->backend.backend != backend ||
        std::ranges::count(frame->nodes, AccessibilityRole::tab, &NodeSample::role) != count)
      return false;
    // Compare the panel's accent stripe against its neighboring background.
    auto sample = [&](float x) {
      return pixels->pixel_rgba8(static_cast<unsigned>(x * pixels->width / frame->viewport.width),
                                 static_cast<unsigned>(63 * pixels->height / frame->viewport.height));
    };
    if (!sample(21) || !sample(31) || sample(21) == sample(31)) return false;
    std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
              << " scale=" << frame->scale.value << " tabs=" << count << " pixels=ok\n";
    return true;
  }

  bool redock(const ViewContext& cx, Scene& floating) {
    // TestContext routes to the root. Dispatch directly to this additional
    // view using its own context and the same client-to-client drop adapter.
    if (!workspace.native_drop_available()) {
      if (workspace.system != System::wayland) return false;
      const auto result = floating.handle_event(
          KeyboardKey{.key_code = 'M', .modifiers = {.control = true}}, cx);
      return result.consumed && workspace.session.layout().windows.size() == 1;
    }
    const auto fail = [](std::string_view reason) {
      std::cerr << "dock.workspace redock failed: " << reason << '\n';
      return false;
    };
    const auto tab = floating.host.tab_rect(3);
    if (!tab) return fail("missing tab");
    const auto root = cx.runtime.window_runtime_record(workspace.windows.at(dock_main));
    const auto source = cx.runtime.window_runtime_record(cx.window_runtime_id);
    if (!root || !source) return fail("missing window record");
    const auto a = native_desktop().frame(*root);
    const auto b = native_desktop().frame(*source);
    if (!a || !b) return fail("missing desktop frame");
    const auto outputs = desktop.ordered_displays(*root);
    int covered = 0, missed = 0, rejected = 0;
    for (const auto& pane : main->host.panes()) {
      const Point end = b->client.from_desktop(a->client.to_desktop(center(pane.content)));
      if (contains(Rect{{}, cx.viewport_size}, end)) {
        ++covered;
        continue;
      }
      desktop.begin();
      auto target = workspace.outside(2, 3, end);
      const auto sample = desktop.finish(a->id, b->id, outputs);
      std::cerr << "dock.workspace group=" << pane.group << " hit=" << sample.hit
                << " work=" << sample.work << " outputs=" << outputs.size() << '\n';
      if (!target || target->window != dock_main || target->drop.edge != DockEdge::center) {
        if (target && !target->window) ++missed;
        else ++rejected;
        continue;
      }
      const auto button = [&](bool down, Point p) {
        return floating.handle_event(PointerButton{.button = MouseButton::left,
                                                    .pressed = down, .position = p}, cx).consumed;
      };
      if (!button(true, center(*tab))) return fail("press");
      if (!floating.handle_event(PointerMoved{end}, cx).consumed) return fail("move");
      if (!floating.host.preview() || floating.host.preview()->window != dock_main) return fail("preview");
      return button(false, end) || fail("release");
    }
    std::cerr << "dock.workspace pane centers: inside-child=" << covered
              << " no-native-target=" << missed << " rejected=" << rejected << '\n';
    return fail("no eligible pane");
  }

  bool step(const ViewContext& cx) {
    if (++frames > 200 + 30 * goal) return false;
    const auto root = cx.runtime.root_window_runtime_id();
    const bool primary = cx.window_runtime_id == root;
    auto& session = workspace.session;
    const auto& layout = session.layout();
    auto& doc = workspace.documents.at(3);
    if (!layout.valid()) return false;
    if (phase == Phase::floating) {
      if (primary || ticket.status() == CaptureStatus::pending) return true;
      auto* view = static_cast<Scene*>(cx.runtime.find_view(cx.view_id));
      if (!view || layout.window_of(layout.group_of(3)) != 2) return false;
      if (cycles) {
        const auto current = observer->latest(cx.window_runtime_id);
        if (!current || current->backend.backend != backend) return false;
        float_frame_ms.push_back(current->statistics.frame_time_ms);
      }
      if (!cycles) {
        if (!readback(cx.window_runtime_id, 1) || !redock(cx, *view)) return false;
      } else if (cycles % 2) {
        cx.platform_window.request_close();
      } else if (!session.return_window(2)) return false;
      phase = Phase::closing;
      return progress.check_close_on_root(cx.runtime);
    }
    if (!primary) return true;
    if (phase == Phase::start) {
      if (!expected_system.empty() && expected_system != system_name(workspace.system)) {
        std::cerr << "Expected " << expected_system << ", got " << system_name(workspace.system) << '\n';
        return false;
      }
      if (!workspace.file.empty()) {
        const auto result = startup.step(workspace, cx, *observer, backend);
        if (result == RestoreProbe::Result::passed) phase = Phase::done;
        return result == RestoreProbe::Result::waiting;
      }
      baseline = cx.runtime.diagnostics_snapshot();
      ticket = observer->request_capture(cx.runtime, root);
      phase = Phase::root;
      return true;
    }
    if (phase == Phase::closing) {
      const auto now = cx.runtime.diagnostics_snapshot();
      if (now.active_runtime_window_count != baseline.active_runtime_window_count ||
          now.runtime_window_record_count != baseline.runtime_window_record_count ||
          now.retired_native_child_window_count != baseline.retired_native_child_window_count) {
        // Some backends redraw synchronously. Let the platform wake up
        // and collect retired windows before sampling the counters again.
        (void)cx.schedule_timer(5, [](const ViewContext& root) { root.request_render(); });
        return true;
      }
      if (workspace.windows.size() != 1 || layout.windows.size() != 1 ||
          now.connected_subscription_count != baseline.connected_subscription_count ||
          now.window_observer_count != baseline.window_observer_count ||
          layout.window_of(layout.group_of(3)) != dock_main || !doc.can_undo()) return false;
      if (++cycles == goal) {
        if (!float_frame_ms.empty()) {
          std::ranges::sort(float_frame_ms);
          std::cout << "float-first-frame renderer_ms n=" << float_frame_ms.size()
                    << " p50=" << float_frame_ms[float_frame_ms.size() / 2]
                    << " p95=" << float_frame_ms[float_frame_ms.size() * 95 / 100] << '\n';
        }
        auto restored = decode_dock_layout(saved);
        if (!restored || !session.restore(*restored) || encode_dock_layout(layout) != saved ||
            doc.text() != original + "!" || !doc.undo() || doc.text() != original) return false;
        std::cout << "dock.workspace cycles=" << cycles << " records=" << now.runtime_window_record_count
                  << " subscriptions=" << now.connected_subscription_count
                  << " restore=ok undo=ok system=" << system_name(workspace.system)
                  << " redock=" << (workspace.native_drop_available() ? "native" : "command")
                  << " input=injected" << std::endl;
        phase = Phase::done;
        return false;
      }
      if (!session.detach(3, {{48, 60}, {480, 300}})) return false;
      phase = Phase::floating;
      return true;
    }
    const auto drag = [&](Point to) {
      auto input = cx.test_context();
      input.dispatch_pointer_button(MouseButton::left, true, center(*main->host.tab_rect(3)));
      input.dispatch_pointer_move(to);
      input.dispatch_pointer_button(MouseButton::left, false, to);
    };
    if (phase == Phase::root) {
      if (ticket.status() == CaptureStatus::pending) return true;
      if (!readback(root, 6) || main->host.panes().size() != 3) return false;
      original = doc.text();
      doc.insert_text("!");
      drag(center(main->host.panes().front().content));
      if (layout.group_of(3) != 1) return false;
      saved = encode_dock_layout(workspace.snapshot());
      phase = Phase::moved;
      return true;
    }
    if (phase == Phase::moved) {
      drag({-48, 80});
      if (workspace.windows.size() != 2) return false;
      ticket = observer->request_capture(cx.runtime, workspace.windows.at(2));
      phase = Phase::floating;
      return true;
    }
    return false;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc < 2) return 2;
  Probe probe;
  for (int i = 2; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (arg == "--stress") probe.goal = 100;
    else if (arg == "--system" && i + 1 < argc) probe.expected_system = argv[++i];
    else if (arg == "--restore" && i + 1 < argc) probe.workspace.file = argv[++i];
    else return 2;
  }
  if (probe.goal != 1 && !probe.workspace.file.empty()) return 2;
  const std::string_view backend = argv[1];
  if (backend == "dx12") probe.backend = RendererBackend::dx12;
  else if (backend == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (backend == "metal") probe.backend = RendererBackend::metal;
  else return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  native_probe::configure_probe_loop(options);
  WindowOptions window;
  window.title("dock.workspace").size(960, 520);
  if (probe.workspace.file.empty()) native_desktop().prepare(window, {{64, 64}, {960, 520}}, nullptr);
  else probe.workspace.prepare(window);
  options.window = window.to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.workspace.attach(cx);
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    const auto watchdog = cx.runtime.schedule_repeating_timer(2'000, [&](const ViewContext& tick) {
      if (!probe.stopped && probe.progress.stalled(dock_test::NativeProgress::Clock::now())) {
        probe.stopped = true;
        probe.progress.report(tick);
        native_probe::stop_platform_probe(tick.application);
      }
    });
    if (!watchdog.value) { app->platform_application().quit(); return; }
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (probe.stopped) return;
      probe.progress.frame(probe.busy, frame.window_runtime_id == frame.runtime.root_window_runtime_id());
      if (probe.busy) return;
      probe.busy = true;
      if (!probe.step(frame)) {
        probe.stopped = true;
        native_probe::stop_platform_probe(frame.application);
      }
      probe.progress.advance(int(probe.phase), probe.cycles, dock_test::NativeProgress::Clock::now());
      probe.busy = false;
    });
  };
  const int result = app->run(*probe.main, [](const RenderSurfaceDescriptor& s) {
    return create_renderer(s);
  }, options);
  if (!result && probe.phase == Phase::done) return 0;
  std::cerr << "dock.workspace failed: phase=" << static_cast<int>(probe.phase)
            << " cycles=" << probe.cycles << " frames=" << probe.frames << '\n';
  return 4;
}
