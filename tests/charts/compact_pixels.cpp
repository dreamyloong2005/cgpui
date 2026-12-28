// Full -> compact -> compact after append -> full after append.
// Each upload is followed immediately by a static-frame readback.
#include "../../examples/charts/scene.hpp"
#include "../support/native_probe_frames.hpp"
#include "../support/native_probe_surface.hpp"
#include "compact_pixels.hpp"
#include "transfer_checks.hpp"
#include "transfer_view.hpp"

#include <iostream>
#include <memory>
#include <string_view>

namespace charts_compact {
using namespace cgpui;
using native_probe::Result;

struct Probe {
  std::string_view backend, system;
  lab::charts::Scene scene;
  charts_transfer::TransferView view{scene};
  std::unique_ptr<FrameObserver> observer;
  PlotCaptures captures;
  FrameKey expected;
  RendererBackendInfo device;
  Size viewport;
  float scale = 0;
  std::size_t step = 0, draws = 0;
  charts::Metrics prior;

  Result fail(std::string_view why) const {
    std::cerr << "charts.compact failed step=" << step << " reason=" << why << '\n';
    return Result::failed;
  }

  Result advance(const ViewContext& cx) {
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || scene.ready == bool(view.suppressed) || frame->statistics.frame_index != cx.frame_index ||
        frame->key.window != cx.window_runtime_id || frame->statistics.present_count != 1 ||
        native_probe::backend_name(frame->backend.backend) != backend ||
        native_probe::system_of(cx, cx.window_runtime_id) != system) return fail("surface or frame");
    auto& chart = scene.chart;
    const auto m = chart.metrics();
    if (!step) {
      device = frame->backend;
      scale = frame->scale.value;
      viewport = frame->viewport;
      expected = frame->key;
      std::cout << "charts.compact backend=" << backend << " system=" << system
                << " software=" << device.software_adapter << " scale=" << scale
                << " plot=" << m.width << 'x' << m.height << " adapter=" << device.adapter_name << '\n';
    }
    if (frame->key != expected || frame->scale.value != scale || frame->viewport.width != viewport.width ||
        frame->viewport.height != viewport.height || !native_probe::same_device(device, frame->backend) ||
        frame->backend.device_generation != device.device_generation) return fail("device or sequence");
    ++expected.present_sequence;
    if (view.suppressed) {
      const auto& r = frame->statistics.renderer_frame;
      if (!r || r->upload_bytes.image_byte_count || r->submitted_draws.image_count ||
          frame->statistics.image_command_count || !r->work.exact_match() ||
          m.bytes != prior.bytes || m.uploads != prior.uploads || m.builds != prior.builds ||
          m.queries != prior.queries) return fail("suppressed plot");
      --view.suppressed;
      cx.request_render();
      return Result::pending;
    }
    if (!captures.matches(*frame, chart.plot(), m)) return fail("geometry");
    const bool compact = step >= 4 && step < 10;
    const auto points = charts_transfer::initial + (step >= 8 ? charts_transfer::batch : 0);
    const charts::Range full{0, static_cast<double>(points - 1)};
    if (scene.signal.size() != points || m.visible != points || !m.vertices || !m.inspected ||
        chart.viewport().visible() != full || chart.viewport().domain() != full ||
        !chart.enabled(0) || chart.enabled(1)) return fail("workload");
    const auto count = frame->statistics.image_command_count;
    const auto bytes = m.bytes - prior.bytes;
    const auto original = m.width * m.height * 4;
    if (step % 2 == 0) {
      const auto rebuild = step == 0 || step == 8;
      std::cout << "charts.compact.upload sequence=" << frame->key.present_sequence
                << " compact=" << compact << " points=" << points << " draws=" << count
                << " bytes=" << bytes << " full_bytes=" << original << '\n';
      if (m.queries != prior.queries + rebuild || m.builds != prior.builds + rebuild ||
          (!rebuild && (m.vertices != prior.vertices || m.inspected != prior.inspected)) ||
          m.uploads != prior.uploads + 1 || !count || count > (compact ? 24u : 1u) ||
          !bytes || (compact ? bytes > original * 3 / 4 : bytes != original) ||
          !charts_transfer::submitted(frame->statistics, bytes, count)) return fail("transfer");
      draws = count;
      prior = m;
      ++step;
      if (!captures.request(*observer, cx, expected)) return fail("capture request");
      return Result::pending;
    }
    if (chart.hover() || count != draws || bytes || m.uploads != prior.uploads ||
        m.queries != prior.queries || m.builds != prior.builds || m.vertices != prior.vertices ||
        !charts_transfer::submitted(frame->statistics, 0, count)) return fail("static frame");
    if (!captures.read(*frame, compact, step == 9, points)) return fail("ticket or pixels");
    if (step == 11) {
      std::cout << "charts.compact checks=ok frames=256 suppressed=244 captures=6 physical_input=0\n";
      return Result::passed;
    }
    if (step == 1 || step == 5) view.suppressed = 122;
    else if (step == 7) {
      if (!scene.append_signal(charts_transfer::batch)) return fail("append");
    } else chart.set_compact_uploads(step == 3);
    ++step;
    cx.request_render();
    return Result::pending;
  }
};
} // namespace charts_compact

int main(int argc, char** argv) try {
  using namespace cgpui;
  if (argc != 3) {
    std::cerr << "Usage: lab_charts_compact_pixels BACKEND SYSTEM\n";
    return 2;
  }
  const std::string_view backend = argv[1], system = argv[2];
  if ((backend != "dx12" && backend != "vulkan" && backend != "metal") ||
      (system != "win32" && system != "x11" && system != "wayland" && system != "cocoa")) return 2;
  charts_compact::Probe probe{backend, system};
  probe.scene.chart.set_compact_uploads(false);
  native_probe::Frames frames;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("Chart compact pixels").size(1160, 660).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (frames.finished_now([&] { return probe.advance(frame); })) frame.application.quit();
    });
    const auto timer = cx.runtime.schedule_timer(35'000, [](const ViewContext& frame) {
      std::cerr << "charts.compact timeout\n";
      frame.application.quit();
    });
    if (!timer.value) app->platform_application().quit();
  };
  const auto rc = app->run(probe.view, [](const RenderSurfaceDescriptor& surface) {
    return create_renderer(surface);
  }, options);
  return !rc && frames.passed() ? 0 : 4;
} catch (const std::exception& e) {
  std::cerr << "charts.compact: " << e.what() << '\n';
  return 4;
}
