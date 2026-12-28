// Native readback with real PDFium; keyboard and pointer events are injected.
#include "../../examples/pdf/outline_fixture.hpp"
#include "../../examples/pdf/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <optional>
#include <string_view>

namespace {
using namespace cgpui;
using cgpui::pdf::OutlinePhase;
namespace fs = std::filesystem;
constexpr std::array<std::string_view, 6> titles{
    "Blue Harbor", "Field Notes", "Green Trail", "红峰 🚀", "Return to Harbor", "External"};

struct Owned {
  fs::path path;
  ~Owned() { std::error_code ignored; fs::remove(path, ignored); }
};

Point midpoint(Rect box) {
  return {box.origin.x + box.size.width / 2, box.origin.y + box.size.height / 2};
}

bool page_pixel(const CaptureTicket& ticket, const FrameSample& frame, Rect page, bool green) {
  const auto pixels = ticket.pixels();
  if (ticket.status() != CaptureStatus::ready || !ticket.frame() || ticket.frame()->key != frame.key ||
      !pixels || !pixels->valid() || frame.statistics.present_count != 1) return false;
  const auto p = midpoint(page);
  if (!contains({{}, frame.viewport}, p)) return false;
  const auto rgba = pixels->pixel_rgba8(static_cast<unsigned>(p.x * pixels->width / frame.viewport.width),
                                        static_cast<unsigned>(p.y * pixels->height / frame.viewport.height));
  if (!rgba) return false;
  const auto [r, g, b, a] = *rgba;
  return a && (green ? g > r + 60 && g > b + 40 : r > g + 60 && r > b + 60);
}

struct Probe {
  lab::pdf::Scene scene;
  std::optional<RendererBackend> backend;
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  std::string_view phase = "initial";
  unsigned frames = 0;

  bool step(const ViewContext& cx) {
    if (++frames == 1) (void)cx.schedule_timer(45'000, [](const auto& frame) { frame.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || frames > 400 || (backend && *backend != frame->backend.backend)) return false;
    const auto s = scene.reader.status();
    if (!s.error.empty() || !s.outline.error.empty() || s.outline.phase == OutlinePhase::error) return false;
    if (!s.ready || ticket.status() == CaptureStatus::pending) return true;
    const auto find = [&](std::string_view name) { return std::ranges::find(frame->nodes, name, &NodeSample::name); };
    const auto end = frame->nodes.end(), reader = find("PDF reader"), tree = find("PDF outline");
    if (s.pages != 3 || !s.images.ready || s.page_bounds.size.width <= 0 ||
        reader == end || !reader->focusable || !reader->element_id) return false;
    const auto input = cx.test_context();
    const auto press = [&](unsigned key, std::string_view next) {
      phase = next;
      input.dispatch_keystroke({.key_code = key});
      cx.request_render();
      return true;
    };
    if (phase == "initial") {
      if (s.page || tree != end || s.outline.phase != OutlinePhase::idle) return false;
      input.focus(*reader->element_id);
      return press('B', "open");
    }
    if (phase == "closed") {
      if (s.page != 2 || tree != end || reader->element_id != input.input_state().keyboard_focus_element_owner)
        return false;
      std::cout << "pdf.outline input=injected rows=6 keyboard=ok pointer=ok pixels=green,red"
                << " external=ignored focus=restored frames=" << frames
                << " adapter=" << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << std::endl;
      phase = "done";
      return false;
    }
    // No polling frames: wait for the outline worker's own wakeup.
    if (phase == "open" && s.outline.phase == OutlinePhase::loading) return true;
    const auto bookmarks = scene.reader.bookmarks();
    if (s.outline.phase != OutlinePhase::ready || bookmarks.size() != titles.size() || bookmarks[5].page ||
        tree == end || tree->role != AccessibilityRole::tree || !tree->bounds) return false;
    std::array<Point, titles.size()> centers{};
    for (std::size_t i = 0; i < titles.size(); ++i) {
      const auto row = find(titles[i]);
      if (bookmarks[i].title != titles[i] || row == end || row->role != AccessibilityRole::tree_item ||
          !row->bounds || row->bounds->size.width <= 0 || row->bounds->size.height <= 0) return false;
      centers[i] = midpoint(*row->bounds);
      if (!contains(*tree->bounds, centers[i]) || !contains({{}, frame->viewport}, centers[i]) ||
          (i && centers[i - 1].y >= centers[i].y)) return false;
    }
    if (phase == "open") return !s.page && press(40, "group");
    if (phase == "group") return !s.page && press(40, "trail");
    if (phase == "trail") return !s.page && press(13, "green");
    if (phase == "green" || phase == "red") {
      if (s.page != (phase == "green" ? 1u : 2u)) return false;
      phase = phase == "green" ? "green-pixels" : "red-pixels";
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return true;
    }
    if (phase == "external") return s.page == 2 && press(27, "closed");
    const bool green = phase == "green-pixels";
    if (s.page != (green ? 1u : 2u) || !page_pixel(ticket, *frame, s.page_bounds, green)) return false;
    const auto at = centers[green ? 3 : 5];
    phase = green ? "red" : "external";
    input.dispatch_pointer_button(MouseButton::left, true, at);
    input.dispatch_pointer_button(MouseButton::left, false, at);
    cx.request_render();
    return !input.input_state().pointer_captured;
  }
};
} // namespace

int main(int argc, char** argv) {
  const auto library = lab::pdf::environment("CGPUI_PDFIUM");
  if (argc > 2 || !library.is_absolute()) return 2;
  const std::string_view backend = argc == 2 ? argv[1] : "";
  const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto path = fs::temp_directory_path() / ("cgpui-outline-native-" + std::to_string(id) + ".pdf");
  if (!lab::pdf::write_outline_fixture(path)) return 3;
  const Owned owned{path};
  Probe probe{lab::pdf::Scene(path, library)};
  if (backend == "dx12") probe.backend = RendererBackend::dx12;
  else if (backend == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (backend == "metal") probe.backend = RendererBackend::metal;
  else if (!backend.empty()) return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("pdf.outline").size(980, 800).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  const auto result = app->run(probe.scene, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && probe.phase == "done") return 0;
  const auto status = probe.scene.reader.status();
  std::cerr << "pdf.outline failed phase=" << probe.phase << " frames=" << probe.frames
            << " page=" << status.page << " error=" << status.error << " outline=" << status.outline.error << '\n';
  return 4;
}
