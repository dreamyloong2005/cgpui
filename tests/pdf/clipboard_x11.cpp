// Opt in through scripts/dev/pdf_clipboard_x11.sh. Never use the session display.
#include "../../examples/pdf/scene.hpp"
#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;

std::string_view env(const char* name) {
  const auto* value = std::getenv(name);
  return value ? value : "";
}

bool private_display() {
#if !defined(__linux__)
  return false;
#else
  const auto display = env("DISPLAY");
  const auto auth = std::filesystem::path(env("XAUTHORITY"));
  return display.size() > 1 && display[0] == ':' && display[1] != '0' &&
         display.find_first_not_of("0123456789", 1) == display.npos &&
         display == env("CGPUI_PDF_PRIVATE_DISPLAY") && env("CGPUI_LINUX_BACKEND") == "x11" &&
         !std::getenv("WAYLAND_DISPLAY") && !std::getenv("WAYLAND_SOCKET") &&
         auth.parent_path().parent_path() == "/tmp" && auth.filename() == "Xauthority" &&
         auth.parent_path().filename().string().starts_with("cgpui-pdf-x11.") &&
         std::filesystem::is_regular_file(auth);
#endif
}

struct Probe {
  lab::pdf::Scene scene;
  std::unique_ptr<Clipboard> peer;
  std::unique_ptr<FrameObserver> observer;
  std::string_view phase = "open";
  unsigned frames = 0;

  bool step(const ViewContext& cx) {
    if (++frames == 1) (void)cx.schedule_timer(30'000, [](const auto& f) { f.application.quit(); });
    const auto frame = observer->latest(cx.window_runtime_id);
    auto& reader = scene.reader;
    const auto s = reader.status();
    if (!frame || frames > 150 || !s.error.empty() || !s.selection.error.empty()) return false;
    if (!s.ready) return true;
    const auto node = std::ranges::find(frame->nodes, "PDF reader", &NodeSample::name);
    if (node == frame->nodes.end() || !node->element_id || s.page || s.pages != 300 ||
        frame->statistics.present_count != 1 || frame->backend.backend != RendererBackend::vulkan) return false;
    const auto input = cx.test_context();
    const auto next = [&](std::string_view name) { phase = name; cx.request_render(); return true; };
    const auto copy = [&] { input.dispatch_keystroke({.key_code = 'C', .modifiers = {.control = true}}); };
    if (phase == "open") {
      input.focus(*node->element_id);
      input.dispatch_keystroke({.key_code = 'T'});
      return next("drag");
    }
    if (!s.selection.enabled || input.input_state().keyboard_focus_element_owner != node->element_id)
      return false;
    using enum pdf::SelectionPhase;
    if (phase == "drag") {
      if (s.selection.phase != idle || !peer->write_text("private 海")) return false;
      copy();
      if (cx.runtime.read_clipboard_text() != "private 海") return false;
      const auto [origin, size] = s.page_bounds;
      const auto at = [&](float x) {
        return Point{origin.x + size.width * x / 612, origin.y + size.height * 120 / 792};
      };
      input.dispatch_pointer_button(MouseButton::left, true, at(269));
      if (!input.input_state().pointer_captured) return false;
      input.dispatch_pointer_move(at(191));
      input.dispatch_pointer_button(MouseButton::left, false, at(191));
      return !input.input_state().pointer_captured && next("copy");
    }
    if (phase == "copy") {
      if (s.selection.phase == loading) return true;
      if (s.selection.phase != ready || reader.selected_text() != "Page 1" ||
          !node->value.ends_with(", 6 bytes selected")) return false;
      copy();
      if (peer->read_text() != "Page 1" || !peer->write_text("replacement 🌊")) return false;
      input.dispatch_keystroke({.key_code = 27});
      return next("clear");
    }
    if (phase != "clear" || s.selection.phase != idle || !reader.selected_text().empty()) return false;
    copy();
    if (cx.runtime.read_clipboard_text() != "replacement 🌊") return false;
    std::cout << "pdf.clipboard system=x11 private_display=1 backend=vulkan software="
              << frame->backend.software_adapter << " input=injected physical=unverified frames=" << frames
              << " idle=unchanged reverse=ok copied_bytes=6 peer=verified cleared=unchanged\n";
    phase = "done";
    return false;
  }
};
} // namespace

int main(int argc, char** argv) {
  if (argc != 2 || std::string_view(argv[1]) != "--private-x11" || !private_display()) return 2;
  const auto library = lab::pdf::environment("CGPUI_PDFIUM");
  const auto file = lab::pdf::environment("CGPUI_PDF_FIXTURE");
  if (!library.is_absolute() || !file.is_absolute()) return 2;
  auto app = Application::create();
  if (!app) return 3;
  Probe probe{lab::pdf::Scene(file, library), create_platform_clipboard()};
  if (!probe.peer) return 3;
  AppRunnerOptions options;
  enable_text_clipboard(options);
  options.window = WindowOptions{}.title("pdf.clipboard").size(980, 800).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) frame.application.quit();
    });
  };
  const auto result = app->run(probe.scene, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && probe.phase == "done") return 0;
  std::cerr << "pdf.clipboard failed phase=" << probe.phase << " frames=" << probe.frames
            << " error=" << probe.scene.reader.status().error << '\n';
  return 4;
}
