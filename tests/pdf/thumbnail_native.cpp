// Native PDFium readback. Keyboard and pointer events are injected.
#include "../../examples/pdf/outline_fixture.hpp"
#include "../../examples/pdf/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace cgpui;
namespace fs = std::filesystem;

struct Owned {
  fs::path path;
  ~Owned() { std::error_code ignored; fs::remove(path, ignored); }
};

Point midpoint(Rect box) {
  return {box.origin.x + box.size.width / 2, box.origin.y + box.size.height / 2};
}

struct Probe final : View {
  lab::pdf::Scene scene;
  std::optional<RendererBackend> backend;
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  std::vector<ImagePaint> draws;
  std::string_view phase = "initial";
  unsigned frames = 0;
  std::size_t uploaded = 0, prior = 0;

  Probe(const fs::path& path, const fs::path& library) : scene(path, library) {}
  AnyElement render(ViewContext& cx) override { return scene.render(cx); }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    return scene.handle_event(event, cx);
  }
  void paint(PaintList& list, Size size) override {
    scene.paint(list, size);
    uploaded = list.image_uploads().size();
    draws.clear();
    for (const auto& command : list.commands())
      if (command.kind == PaintCommandKind::image) draws.push_back(command.image);
  }

  bool verify(const FrameSample& frame, const pdf::ReaderStatus& s, Point& second) const {
    const auto pixels = ticket.pixels();
    const auto& stats = frame.statistics;
    if (ticket.status() != CaptureStatus::ready || !ticket.frame() || ticket.frame()->key != frame.key ||
        !pixels || !pixels->valid() || stats.present_count != 1 || draws.size() != 4 || uploaded ||
        (stats.renderer_frame && stats.renderer_frame->upload_bytes.image_byte_count) ||
        s.images.uploads != prior || draws[0].asset.pixel_height <= 256) return false;
    const auto sample = [&](Point p) {
      return pixels->pixel_rgba8(static_cast<unsigned>(p.x * pixels->width / frame.viewport.width),
                                 static_cast<unsigned>(p.y * pixels->height / frame.viewport.height));
    };
    const auto center = midpoint(s.page_bounds);
    if (!contains({{}, frame.viewport}, center) || !contains(draws[0].bounds, center)) return false;
    const auto body = sample(center);
    std::array<resources::ImageResidency, 3> slots{};
    if (scene.reader.thumbnail_residency(slots) != slots.size()) return false;
    std::size_t bytes = 0;
    for (unsigned i = 0; i < 3; ++i) {
      const auto node = std::ranges::find(frame.nodes, "Thumbnail " + std::to_string(i + 1), &NodeSample::name);
      const auto thumb = scene.reader.thumbnail(i);
      if (node == frame.nodes.end() || !node->bounds || !thumb || !thumb->id.value ||
          thumb->pixel_width > 256 || thumb->pixel_height > 256 || thumb->id == draws[0].asset.id ||
          (node->value == "Current page") != (s.page == i)) return false;
      const auto p = midpoint(*node->bounds);
      const auto slot = std::ranges::find(slots, thumb->id, &resources::ImageResidency::id);
      if (slot == slots.end() || slot->bytes < thumb->byte_size) return false;
      bytes += slot->bytes;
      const auto draw = std::ranges::find(draws, thumb->id, [](const ImagePaint& image) { return image.asset.id; });
      if (!contains({{}, frame.viewport}, p) || draw == draws.end() || !contains(draw->bounds, p) ||
          draw->asset.pixel_width != thumb->pixel_width || draw->asset.pixel_height != thumb->pixel_height)
        return false;
      const auto color = sample(p);
      if (!color || !body) return false;
      if (s.page == i && !std::ranges::equal(*body, *color, [](int a, int b) { return std::abs(a - b) <= 2; }))
        return false;
      const auto [r, g, b, a] = *color;
      if (!a || !(i == 0 ? b > r + 60 && b > g + 40 : i == 1 ? g > r + 60 && g > b + 40 :
                  r > g + 60 && r > b + 60)) return false;
      if (phase == "blue")
        std::cout << "thumbnail=" << i + 1 << " key=" << slot->key << " id=" << slot->id.value
                  << " bytes=" << slot->bytes << " size=" << thumb->pixel_width << "x" << thumb->pixel_height << '\n';
      if (i == 1) second = p;
    }
    return bytes == s.thumbnails.resident;
  }

  bool step(const ViewContext& cx) {
    if (++frames == 1) (void)cx.schedule_timer(45'000, [](const auto& frame) { frame.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || frames > 400 || (backend && *backend != frame->backend.backend)) return false;
    const auto s = scene.reader.status();
    const auto& t = s.thumbnails;
    if (!s.error.empty() || t.failures || uploaded > 1 || s.images.entries > 8 ||
        s.images.peak_resident > 48 * 1024 * 1024 || s.zoom != 100 || s.page_offset != 0) return false;
    if (!s.ready || ticket.status() == CaptureStatus::pending) return true;
    const auto find = [&](std::string_view name) { return std::ranges::find(frame->nodes, name, &NodeSample::name); };
    const auto end = frame->nodes.end(), reader = find("PDF reader"), panel = find("PDF thumbnails");
    if (s.pages != 3 || reader == end || !reader->element_id) return false;
    const auto input = cx.test_context();
    const auto press = [&](unsigned key, std::string_view next) {
      phase = next;
      input.dispatch_keystroke({.key_code = key});
      cx.request_render();
      return true;
    };
    if (phase == "initial") {
      input.focus(*reader->element_id);
      return !s.page && !t.count && panel == end && press('P', "blue");
    }
    if (phase == "closed") {
      if (s.page != 1 || t.count || panel != end || reader->element_id != input.input_state().keyboard_focus_element_owner)
        return false;
      std::cout << "pdf.thumbnails input=injected pages=3 keyboard=ok pointer=ok pixels=blue,red,green"
                << " idle_uploads=0 frames=" << frames << " adapter=" << frame->backend.adapter_name
                << " software=" << frame->backend.software_adapter << " scale=" << frame->scale.value << std::endl;
      phase = "done";
      return false;
    }
    if (panel == end || t.first || t.count != 3) return false;
    if (!panel->element_id || input.input_state().keyboard_focus_element_owner != panel->element_id) return false;
    if (t.ready < t.count) return true; // Rely on the reader's own wakeups.
    if (t.entries != 3 || !t.resident || t.resident > 3 * 256 * 256 * 4 ||
        s.page != (phase == "blue" ? 0u : phase == "red" ? 2u : 1u)) return false;
    if (ticket.status() == CaptureStatus::unavailable) {
      prior = s.images.uploads;
      ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
      return ticket.status() == CaptureStatus::pending;
    }
    Point second;
    if (!verify(*frame, s, second)) return false;
    std::cout << phase << " present=" << frame->key.present_sequence << " thumbnails=" << t.entries
              << " resident=" << t.resident << " uploads=" << prior << " body_id=" << draws[0].asset.id.value
              << " thumb_id=" << scene.reader.thumbnail(s.page)->id.value << '\n';
    ticket = {};
    if (phase == "blue") return press(35, "red");
    if (phase == "green") return press(27, "closed");
    phase = "green";
    input.dispatch_pointer_button(MouseButton::left, true, second);
    input.dispatch_pointer_button(MouseButton::left, false, second);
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
  const auto path = fs::temp_directory_path() / ("cgpui-thumbnail-native-" + std::to_string(id) + ".pdf");
  if (!lab::pdf::write_outline_fixture(path)) return 3;
  const Owned owned{path};
  Probe probe(path, library);
  if (backend == "dx12") probe.backend = RendererBackend::dx12;
  else if (backend == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (backend == "metal") probe.backend = RendererBackend::metal;
  else if (!backend.empty()) return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("pdf.thumbnails").size(980, 800).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  const auto result = app->run(probe, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && probe.phase == "done") return 0;
  const auto status = probe.scene.reader.status();
  std::cerr << "pdf.thumbnails failed phase=" << probe.phase << " frames=" << probe.frames
            << " page=" << status.page << " error=" << status.error << " ready=" << status.thumbnails.ready
            << " draws=" << probe.draws.size() << " uploads=" << probe.uploaded << '\n';
  return 4;
}
