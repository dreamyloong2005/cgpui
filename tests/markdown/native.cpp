// Opt-in desktop probe: injected keys and text, not a physical keyboard or OS IME.
#include "../../examples/markdown/scene.hpp"
#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/window_runtime.hpp"
#include "latency.hpp"
#include "probe_sequence.hpp"
#include "probe_view.hpp"
#include "table_reflow_probe.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>

namespace {
using namespace cgpui;
constexpr std::string_view insertion = "海湾 · ";

struct Probe {
  markdown_probe::ProbeView view;
  RendererBackend backend{};
  std::unique_ptr<FrameObserver> observer;
  std::string_view phase = "initial";
  std::string original;
  std::uint64_t tail_id = 0;
  std::size_t parsed = 0, projected = 0, bottom = 0;
  unsigned frames = 0;
  markdown_probe::Sequence sequence;
  markdown_probe::TableReflowProbe reflow;
  markdown_probe::Latency latency;

  bool step(const ViewContext& cx) {
    const auto arrived = markdown_probe::Latency::Clock::now();
    const auto work = view.take_work();
    auto& scene = view.scene;
    if (++frames == 1) (void)cx.schedule_timer(60'000, [](const ViewContext& frame) {
      std::cerr << "markdown.dual timed out\n";
      frame.application.quit();
    });
    const auto frame = observer->latest(cx.window_runtime_id);
    if (!frame || frame->backend.backend != backend || !scene.ready ||
        frames > 78 + sequence.inline_edit.frames() + sequence.inline_lines.frames() + sequence.heading.frames() +
                     sequence.fence.frames() + sequence.destination.frames() + sequence.format.frames() +
                     sequence.label.frames() + sequence.visible.frames() + sequence.split.frames() +
                     sequence.lines.frames() + sequence.merge.frames() +
                     2 * markdown_probe::Latency::rounds + reflow.frames) return false;
    auto& w = scene.workspace;
    auto& editor = w.editor();
    const auto& doc = editor.document();
    const auto suite = phase == "sequence" ? sequence.phase : std::string_view{};
    const bool extra = suite == "list" ? sequence.list.extra_block() : suite == "split" && sequence.split.extra_block();
    const bool merged = suite == "merge" ? sequence.merge.merged() : suite == "fence" && sequence.fence.wrapped();
    if (doc.blocks().size() != 10'000U + extra - merged || !w.visible_lines() || w.visible_lines() > 100) return false;
    const auto source = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto preview = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (source == frame->nodes.end() || preview == frame->nodes.end() ||
        !source->bounds || !preview->bounds || source->bounds->origin.x >= preview->bounds->origin.x) return false;
    const auto press = [&](unsigned key, std::string_view next, bool ctrl = false) {
      phase = next;
      cx.test_context().dispatch_keystroke({.key_code = key, .modifiers = {.control = ctrl}});
      cx.request_render();
      return true;
    };
    if (phase == "initial") {
      if (w.preview_active() || w.first_line() || editor.head() || editor.can_undo() || editor.can_redo() ||
          !doc.source().starts_with("# ") || !source->focusable || !source->element_id) return false;
      original = doc.source();
      tail_id = doc.blocks().back().id;
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter
                << " scale=" << frame->scale.value << " viewport=" << frame->viewport.width << 'x'
                << frame->viewport.height << " nodes=" << frame->nodes.size()
                << " first_renderer_ms=" << frame->statistics.frame_time_ms << '\n';
      cx.test_context().focus(*source->element_id);
      return press(117, "preview"); // F6
    }
    if (doc.blocks().back().id != tail_id) return false;
    const auto clean = [&] {
      if (doc.source() != original || !editor.reset(original)) return false;
      tail_id = doc.blocks().back().id;
      return !editor.history_bytes() && !editor.can_undo() && !editor.can_redo();
    };
    if (phase == "sequence") {
      if (!sequence.step(scene, cx, *frame, *source, *preview, original, *observer, clean)) return false;
      return !sequence.phase.empty() || press(39, "seek");
    }
    if (phase == "latency") {
      if (!latency.observe(scene, cx, *frame, *source, *preview, arrived, work)) return false;
      if (!latency.complete()) return true;
      if (doc.source() != original) return false; // Full comparison outside the timing intervals.
      latency.report();
      phase = "reflow";
      return clean() && reflow.begin(scene, cx, *frame);
    }
    if (phase == "reflow") {
      if (!reflow.observe(scene, cx, *frame, *source, *preview, original, work)) return false;
      if (!reflow.complete()) return true;
      phase = "done";
      return false;
    }
    if (phase == "seek") return editor.head() == 1 && press(39, "sample");
    if (phase == "sample") {
      phase = "latency";
      return latency.begin(scene, cx, *frame, insertion);
    }
    if (phase == "preview" || phase == "source")
      return w.preview_active() == (phase == "preview") && doc.source() == original && !editor.can_undo() &&
             (phase == "preview" ? press(117, "source") : press(39, "right"));
    if (phase == "right") return editor.head() == 1 && press(39, "insert");
    if (phase == "insert") {
      if (editor.head() != 2 || editor.anchor() != editor.head()) return false;
      phase = "edit";
      if (!scene.handle_event(TextInput{.text = std::string(insertion)}, cx).consumed) return false;
      cx.request_render();
      return true;
    }
    if (phase == "edit" || phase == "redo") {
      parsed = doc.parsed_blocks();
      projected = std::max(projected, work.projected);
      if (!parsed || parsed > 3 || work.projected != 1 || !editor.can_undo() || editor.history_bytes() != insertion.size() ||
          editor.head() != 2 + insertion.size() || doc.source().substr(2, insertion.size()) != insertion ||
          doc.source().substr(editor.head()) != std::string_view(original).substr(2)) return false;
      return press('Z', phase == "edit" ? "undo" : "restore", true);
    }
    if (doc.source() != original || editor.can_undo() || !editor.can_redo()) return false;
    if (phase == "undo") return editor.head() == 2 && press('Y', "redo", true);
    if (phase == "restore") return press(35, "end", true);
    if (phase == "end") {
      bottom = w.first_line();
      if (!bottom || bottom + w.visible_lines() < doc.line_count() || editor.head() != doc.source().size()) return false;
      return press(36, "home", true);
    }
    if (phase != "home" || w.first_line() || editor.head()) return false;
    std::cout << "markdown.dual input=injected semantics=ok projections=ok edit=ok undo=ok redo=ok"
              << " blocks=" << doc.blocks().size() << " lines=" << doc.line_count()
              << " visible=" << w.visible_lines() << " bottom_first=" << bottom << " reparsed=" << parsed
              << " edit_projected=" << projected << " history_bytes=" << editor.history_bytes() << " frames=" << frames << std::endl;
    phase = "sequence";
    return clean() && sequence.begin(scene, cx, *frame);
  }
};
} // namespace

int main(int argc, char** argv) {
  Probe probe;
  const std::string_view backend = argc == 2 ? argv[1] : "";
  if (backend == "dx12") probe.backend = RendererBackend::dx12;
  else if (backend == "vulkan") probe.backend = RendererBackend::vulkan;
  else if (backend == "metal") probe.backend = RendererBackend::metal;
  else return 2;
  auto app = Application::create();
  if (!app) return 3;
  AppRunnerOptions options;
  options.window = WindowOptions{}.title("markdown.dual").size(1120, 720).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) { if (!probe.step(frame)) frame.application.quit(); });
  };
  const auto result = app->run(probe.view, [](const auto& surface) { return create_renderer(surface); }, options);
  if (!result && probe.phase == "done") return 0;
  std::cerr << "markdown.dual failed backend=" << backend << " phase=" << probe.phase << " suite=" << probe.sequence.phase
            << " blocks=" << probe.view.scene.workspace.editor().document().blocks().size()
            << " frames=" << probe.frames << " latency_rounds=" << probe.latency.completed() << '\n';
  return 4;
}
