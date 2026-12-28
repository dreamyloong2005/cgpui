// Opt-in native rendering and frame readback. Keyboard and pointer input are injected.
#include "../../examples/pdf/fixture.hpp"
#include "../../examples/pdf/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "flow_probe.hpp"
#include "link_probe.hpp"
#include "search_probe.hpp"
#include "selection_probe.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <optional>
#include <string_view>

namespace {
using namespace cgpui;
using lab::pdf::probe::Ink;
using lab::pdf::probe::sample;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
constexpr std::size_t page_bytes = 16 * 1024 * 1024;

struct Owned {
  fs::path path;
  ~Owned() { std::error_code ignored; fs::remove(path, ignored); }
};

struct Probe {
  lab::pdf::Scene scene;
  fs::path replacement;
  std::optional<RendererBackend> backend;
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  std::shared_ptr<const RendererFramePixels> first_page;
  Clock::time_point start, switched;
  std::string_view phase = "initial";
  std::uint64_t generation = 0;
  std::size_t frames = 0, cached = 0, bytes = 0, prior_wakes = 0;

  bool step(const ViewContext& cx) {
    if (++frames == 1) (void)cx.schedule_timer(45'000, [](const auto& frame) { frame.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || frames > 400 || (backend && *backend != frame->backend.backend)) return false;
    auto& reader = scene.reader;
    const auto s = reader.status();
    const auto& m = s.images;
    if (!s.error.empty() || m.entries > 8 || m.peak_resident > 3 * page_bytes ||
        m.jobs.peak_decoded > page_bytes || m.jobs.peak_active > 1 || m.jobs.peak_queued > 3) return false;
    const auto redraw = [&](std::string_view next) { phase = next; cx.request_render(); return true; };
    if (phase == "race") {
      // Switch on the first miss, then rely on worker wakeups, not test-side polling.
      if (s.page != 149) return false;
      prior_wakes = m.wakeups;
      switched = Clock::now();
      reader.open(replacement);
      return redraw("switch");
    }
    if (!s.ready) return true;
    if (!m.ready || !m.resident || !m.uploads || s.page_bounds.size.width <= 0) return false;
    const auto input = cx.test_context();
    const auto press = [&](unsigned key, std::string_view next) {
      phase = next;
      input.dispatch_keystroke({.key_code = key});
      cx.request_render();
      return true;
    };
    const auto capture = [&](std::string_view next) {
      phase = next;
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return true;
    };
    if (phase == "initial") {
      const auto node = std::ranges::find(frame->nodes, "PDF reader", &NodeSample::name);
      if (node == frame->nodes.end() || !node->focusable || !node->element_id ||
          s.pages != 300 || s.page || m.uploads != 1 || m.jobs.started > 3) return false;
      generation = s.generation;
      input.focus(*node->element_id);
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << " first_jobs=" << m.jobs.started
                << " first_renderer_ms=" << frame->statistics.frame_time_ms
                << " first_page_ms=" << std::chrono::duration<double, std::milli>(Clock::now() - start).count() << '\n';
      return capture("first");
    }
    if (ticket.status() == CaptureStatus::pending) return true;
    if (phase == "first") {
      first_page = ticket.pixels();
      return sample(ticket, s.page_bounds, Ink::blue) && press(35, "end");
    }
    if (phase == "end") return s.page == 299 && capture("last");
    if (phase == "last") {
      cached = m.uploads;
      return sample(ticket, s.page_bounds, Ink::red) && press(36, "home");
    }
    if (phase == "home") return !s.page && m.hits && m.uploads == cached && press(187, "zoom");
    if (phase == "zoom") return s.zoom == 125 && m.uploads > cached && press('R', "rotate");
    if (phase == "rotate") return s.rotation == 90 && s.page_bounds.size.width > s.page_bounds.size.height &&
                                  press('0', "reset");
    if (phase == "reset") {
      if (s.zoom != 100 || s.rotation) return false;
      cached = m.uploads;
      bytes = m.upload_bytes;
      return redraw("idle");
    }
    if (phase == "idle")
      return m.uploads == cached && m.upload_bytes == bytes && press('C', "flow-open");
    if (phase.starts_with("flow-"))
      return lab::pdf::probe::flow_step(reader, s, *frame, ticket, phase, press, redraw, capture);
    if (phase.starts_with("find-"))
      return lab::pdf::probe::search_step(scene, cx, s, *frame, ticket, *first_page, phase, redraw, capture);
    if (phase.starts_with("select-"))
      return lab::pdf::probe::selection_step(reader, cx, s, *frame, ticket, *first_page,
                                             phase, press, redraw, capture);
    if (phase.starts_with("link-"))
      return lab::pdf::probe::link_step(reader, cx, s, *frame, phase, press, redraw);
    if (s.generation <= generation || s.pages != 2 || s.page) return false;
    if (phase == "switch") return capture("new-doc");
    if (phase != "new-doc" || !sample(ticket, s.page_bounds, Ink::blue) || m.wakeups <= prior_wakes) return false;
    const auto end = Clock::now();
    const auto seconds = std::chrono::duration<double>(end - start).count();
    const auto after = std::chrono::duration<double>(end - switched).count();
    if (seconds <= 0 || after <= 0) return false;
    std::cout << "pdf.long input=injected pages=300 pixels=ok jump=ok zoom=ok rotate=ok switch=ok"
              << " continuous=ok flow_pixels=2+3 search=ok scanned=300 search_pixels=300,299,1"
              << " selection=ok selection_bytes=6 selection_pixels=ok link_prompt=ok link_cancel=ok"
              << " idle_uploads=0 cache_hits=" << m.hits << " peak_bytes=" << m.peak_resident
              << " uploads=" << m.uploads << " cancelled=" << m.jobs.cancelled
              << " stale=" << m.jobs.stale << " stale_bytes=" << m.jobs.stale_bytes
              << " peak_queued=" << m.jobs.peak_queued << " upload_bytes=" << m.upload_bytes
              << " wakeups=" << m.wakeups << " wakeups_per_s=" << m.wakeups / seconds
              << " switch_wakeups_per_s=" << (m.wakeups - prior_wakes) / after
              << " total_ms=" << seconds * 1000 << " frames=" << frames << std::endl;
    phase = "done";
    return false;
  }
};
} // namespace

int main(int argc, char** argv) {
  const auto library = lab::pdf::environment("CGPUI_PDFIUM");
  const auto fixture = lab::pdf::environment("CGPUI_PDF_FIXTURE");
  if (argc > 2 || !library.is_absolute() || !fixture.is_absolute()) return 2;
  const std::string_view backend = argc == 2 ? argv[1] : "";
  const auto path = fs::temp_directory_path() / ("cgpui-pdf-" + std::to_string(Clock::now().time_since_epoch().count()));
  if (!lab::pdf::write_fixture(path, 2)) return 3;
  const Owned owned{path};
  Probe probe{lab::pdf::Scene(fixture, library), path};
  if (backend == "dx12") probe.backend = RendererBackend::dx12;
  else if (backend == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (backend == "metal") probe.backend = RendererBackend::metal;
  else if (!backend.empty()) return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("pdf.long").size(980, 800).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  probe.start = Clock::now();
  const auto result = app->run(probe.scene, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && probe.phase == "done") return 0;
  std::cerr << "pdf.long failed phase=" << probe.phase << " frames=" << probe.frames
            << " error=" << probe.scene.reader.status().error << '\n';
  return 4;
}
