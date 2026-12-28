// Explicit native check using the offline boat made by scripts/dev/scene_fixture.py.
#include "model_patches.hpp"
#include "model_churn.hpp"
#include "probe_loop.hpp"
#include "cgpui/prelude.hpp"

#include <cstdlib>
#include <iostream>
#include <utility>

namespace {
using namespace cgpui;
using namespace lab::scene3d::probe;

struct Probe {
  RendererBackend backend;
  bool patterned;
  lab::model::Viewer viewer{};
  lab::model::Source external;
  std::unique_ptr<FrameObserver> observer;
  CaptureTicket ticket;
  ScenePass::Handle saved;
  Pixel reference[std::size(checks)]{};
  unsigned phase = 0;
  ModelChurn churn;
  ImageAudit audit;
  bool started = false;

  bool sample(bool first) {
    const auto pass = viewer.model.pass();
    if (pass->vertices.size() != 138 || pass->indices.size() != 162) return false;
    if (pass->textured != patterned || pass->texture_uploads() != unsigned(patterned)) return false;
    const ProbeImage image(ticket);
    unsigned i = 0;
    for (auto c : checks) {
      if (!patterned && i == 4) break;
      const auto point = offset(viewer.model.bounds(), c.x, c.y);
      const auto pixel = image.at(point);
      if (viewer.model.pick(point) != c.id || !color(i, pixel, patterned) || (!first && !close(reference[i], pixel))) {
        std::cerr << "mesh=" << c.id << " rgb=" << +pixel[0] << ',' << +pixel[1] << ',' << +pixel[2] << '\n';
        return false;
      }
      reference[i++] = pixel;
    }
    return true;
  }

  bool step(const ViewContext& cx) {
    const auto frame = observer->latest(cx.window_runtime_id);
    const auto pass = viewer.model.pass();
    if (!frame || !viewer.ready || !pass || !pass->renders() || frame->backend.backend != backend ||
        !frame->backend.fallback_reason.empty()) return false;
    if (!started) {
      started = true;
      (void)cx.schedule_timer(churn.enabled ? 120'000 : 20'000, stop_probe);
      std::cout << frame->backend.adapter_name << " software=" << frame->backend.software_adapter << '\n';
    }
    if (churn.enabled) {
      if (!churn.step(cx, viewer, external, audit)) return false;
      if (churn.enabled) return true;
    }
    if (ticket.status() == CaptureStatus::pending) return true;
    if (phase == 0) {
      saved = pass;
    } else if (phase == 1) {
      if (pass != saved || !sample(true)) return false;
      // Submit an invalid pair, then retire it before completion dispatch.
      // Neither its failure nor its old model may win over the valid pair.
      viewer.open({external.file, external.file}, cx);
      viewer.open(external, cx);
      phase = 2;
      return viewer.loading();
    } else if (phase == 2) {
      if (viewer.loading()) return pass == saved;
      if (viewer.failed() || pass == saved) return false;
    } else if (phase == 3) {
      if (pass == saved || !sample(false)) return false;
      saved = pass;
      const auto point = offset(viewer.model.bounds(), checks[2].x, checks[2].y);
      cx.test_context().dispatch_pointer_button(MouseButton::left, true, point);
      cx.test_context().dispatch_pointer_button(MouseButton::left, false, point);
    } else {
      if (pass == saved && pass->reuses() && viewer.model.selected() == 3 && sample(false)) phase = 5;
      return false;
    }
    ++phase;
    ticket = observer->request_capture(cx.runtime, cx.window_runtime_id);
    return ticket.status() == CaptureStatus::pending;
  }
};
} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
  const auto* root = _wgetenv(L"CGPUI_SCENE_FIXTURE");
#else
  const auto* root = std::getenv("CGPUI_SCENE_FIXTURE");
#endif
  const bool stress = argc == 3 && std::string_view(argv[2]) == "--stress";
  const bool nested = argc == 3 && std::string_view(argv[2]) == "--nested";
  const bool patterned = nested || stress || (argc == 3 && std::string_view(argv[2]) == "--textured");
  const std::string_view name = argc == 2 || patterned ? argv[1] : "";
  const auto backend = name == "dx12" ? RendererBackend::dx12 : name == "vulkan" ? RendererBackend::vulkan :
      name == "metal" ? RendererBackend::metal : RendererBackend::unknown;
  if (!root || !*root || backend == RendererBackend::unknown) {
    std::cerr << "Set CGPUI_SCENE_FIXTURE to the boat directory. Usage: lab_gltf_probe dx12|vulkan|metal [--textured|--nested|--stress]\n";
    return 2;
  }
  const std::filesystem::path path(root);
  const std::string stem = nested ? "nested" : patterned ? "regatta" : "boat";
  auto embedded = lab::model::read_model(path / (stem + ".glb"));
  auto external = lab::model::read_model(path / (stem + ".gltf"), path / (stem + ".bin"));
  if (!embedded || !external) {
    std::cerr << (embedded ? external.error() : embedded.error()).message << '\n';
    return 3;
  }
  if (!same_boat(*embedded, *external, patterned)) { std::cerr << "inconsistent boat meshes\n"; return 4; }
  const auto count = embedded->size();
  Probe probe{backend, patterned};
  probe.churn.enabled = stress;
  if (!probe.viewer.prepare(std::move(*embedded))) return 4;
  probe.external = {path / (stem + ".gltf"), path / (stem + ".bin")};
  external->clear();
  auto app = Application::create();
  if (!app) return 5;
  AppRunnerOptions options;
  configure_probe_loop(options);
  options.window = WindowOptions{}.title("scene3d.model").size(900, 660).to_descriptor();
  options.setup_context = [&](AppContext& cx) {
    cx.runtime.set_error_callback([](const cgpui::Error& e) { std::cerr << e.message << '\n'; });
    probe.observer = std::make_unique<FrameObserver>(cx.runtime);
    cx.runtime.set_after_frame_callback([&](const ViewContext& frame) {
      if (!probe.step(frame)) stop_probe(frame);
    });
  };
  const auto result = app->run(probe.viewer, [](const auto& surface) { return create_renderer(surface); }, options);
  if (result || probe.phase != 5) {
    const auto pass = probe.viewer.model.pass();
    std::cerr << "model probe failed result=" << result << " phase=" << probe.phase
              << " ticket=" << int(probe.ticket.status()) << " ready=" << probe.viewer.ready
              << " selected=" << probe.viewer.model.selected().value_or(0)
              << " same=" << (pass == probe.saved) << " renders=" << (pass ? pass->renders() : 0)
              << " reuses=" << (pass ? pass->reuses() : 0)
              << " uploads=" << (pass ? pass->texture_uploads() : 0) << '\n';
    return 6;
  }
  const auto atlases = (stress ? 257u : 1u) + unsigned(patterned && backend == RendererBackend::metal);
  if (!probe.audit.matches({1, 1, atlases}) || !probe.audit.sample("model_shutdown", 0, true)) return 7;
  std::cout << "scene3d.model backend=" << name << " glb=gltf mesh_count=" << count
            << " model=" << stem << " color_patches=" << (patterned ? 6 : 4) << " selection=3 reuse=ok async=ok\n";
}
