#include "atlas_sequence.hpp"
#include "atlas_probe.hpp"
#include "probe_loop.hpp"

namespace lab::scene3d::texture_probe {
namespace {
constexpr unsigned total = 64 * 7;

// Give the compositor a turn between attempts. Do not replace the atlas,
// update the camera or count a reuse until we actually own a frame.
struct Sequence {
  probe::TargetAdmission admission;
  Pass scene;
  unsigned completed = 0;

  bool submit(Renderer& renderer, RenderFrame& frame) {
    const auto step = completed % 7;
    if (!step) {
      std::weak_ptr<const SceneTexture> previous = scene->atlas;
      scene = square((completed / 7) % 2);
      if (!scene || !previous.expired()) return false;
    } else if (step % 2) {
      auto camera = identity;
      camera[3] = .02f * ((step + 1) / 2);
      scene = scene->with_camera(camera).value_or(nullptr);
    }
    return scene && present(renderer, frame, scene) && scene->renders() == 1 &&
           scene->texture_uploads() == unsigned(!step) &&
           scene->reuses() == unsigned(step && !(step % 2));
  }

  bool advance(PlatformApplication& app, Renderer& renderer) {
    auto frame = admission.try_begin(renderer, false);
    if (admission.pending()) {
      app.request_wakeup_after(2);
      return true;
    }
    if (!frame || !submit(renderer, **frame) || ++completed == total) return false;
    if (renderer.backend_info().backend == RendererBackend::metal) app.request_wakeup_after(16);
    else app.request_wakeup();
    return true;
  }
};
} // namespace

bool run(PlatformApplication& app, Renderer& renderer, PlatformEventCallback& listener) {
  probe::guard_probe_exit();
  Sequence sequence;
  if (!setup(renderer, sequence.scene)) return false;
  bool active = true;
  listener = [&](const PlatformEvent& event) {
    if (!active) return;
    if (std::holds_alternative<WindowCloseRequested>(event) ||
        (std::holds_alternative<WindowWakeupRequested>(event) && !sequence.advance(app, renderer))) {
      active = false;
      probe::stop_platform_probe(app);
    }
  };
  app.request_wakeup_after(1);
  const auto result = app.run();
  listener = {};
  if (result || sequence.completed != total) {
    std::cerr << "atlas sequence result=" << result << " completed=" << sequence.completed << '\n';
    return false;
  }
  return finish(renderer, sequence.scene);
}
} // namespace lab::scene3d::texture_probe
