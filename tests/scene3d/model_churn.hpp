#pragma once

#include "model_patches.hpp"
#include "image_audit.hpp"
#include "process_sample.hpp"
#include "video_memory.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>

namespace lab::scene3d::probe {

// Start and finish on regatta. Every successful install alternates between
// plain GLB and textured glTF + BIN. Only the subsequent pixel probe captures.
class ModelChurn {
 public:
  bool enabled = false;

  bool step(const cgpui::ViewContext& cx, model::Viewer& viewer, const model::Source& textured,
            const ImageAudit& audit) {
    const auto pass = viewer.model.pass();
    const auto* frame = cx.renderer.last_frame_diagnostic_snapshot();
    if (!frame || !frame->dropped_resources.empty() || frame->upload_bytes.image_byte_count)
      return fail("unexpected renderer resources");
    const auto records = cx.diagnostics_snapshot().task_count;
    if (phase_ == Phase::initial) baseline_ = records;
    if (viewer.loading()) {
      if (records > baseline_ + 1 || pass != previous_.lock() || viewer.model.selected() != 3)
        return fail("pending request changed the scene or exceeded its task budget");
      return true;
    }
    if (records != baseline_) return fail("completed task retained");

    if (phase_ == Phase::failure) {
      if (!viewer.failed() || pass != previous_.lock() || viewer.model.selected() != 3)
        return fail("failed load replaced selection or scene");
      ++failures_;
      return install(cx, viewer, textured);
    }
    if (phase_ == Phase::install) {
      ++installed_;
      uploads_ += pass->texture_uploads();
      if (!previous_.expired() || !old_atlas_.expired()) return fail("previous snapshot or atlas retained");
    }
    const bool patterned = installed_ % 2 == 0;
    if (viewer.failed() || viewer.model.selected() || pass->textured != patterned ||
        pass->renders() != 1 || pass->texture_uploads() != unsigned(patterned))
      return fail("wrong model or unexpected upload");
    if (!audit.matches({1, 1, installed_ + 1})) return fail("unexpected native allocations");
    if (installed_ % 64 == 0 &&
        (!audit.sample("install", installed_, false) || !print_process_sample("install", installed_) ||
         !print_video_memory("install", installed_, cx.renderer.backend_info().adapter_luid)))
      return fail("resource sample");
    if (installed_ == cycles * 4) {
      if (uploads_ != cycles * 2 || cancelled_ != cycles || failures_ != cycles || bursts_ != cycles)
        return fail("incomplete stress sequence");
      enabled = false;
      std::cout << "scene3d.model_churn installs=" << installed_ << " texture_uploads=" << uploads_
                << " esc=" << cancelled_ << " failures=" << failures_ << " bursts=" << bursts_
                << " retired_snapshots=ok retired_atlases=ok task_records_delta=0 captures=0\n";
      return true;
    }

    previous_ = pass;
    if (patterned) old_atlas_ = pass->atlas;
    const auto input = cx.test_context();
    const auto p = offset(viewer.model.bounds(), checks[2].x, checks[2].y);
    input.dispatch_pointer_button(cgpui::MouseButton::left, true, p);
    input.dispatch_pointer_button(cgpui::MouseButton::left, false, p);
    if (viewer.model.selected() != 3) return fail("pick");
    const model::Source bad{textured.file, textured.file};
    switch (installed_ % 4) {
      case 0:
        viewer.open(textured, cx);
        if (!viewer.loading()) return fail("nothing to cancel");
        input.dispatch_keystroke({.key_code = 27});
        if (viewer.loading() || viewer.failed() || viewer.model.pass() != pass || viewer.model.selected() != 3)
          return fail("Esc did not preserve the current model");
        ++cancelled_;
        break;
      case 1:
        phase_ = Phase::failure;
        viewer.open(bad, cx);
        return viewer.loading();
      case 2:
        for (int i = 0; i < 8; ++i) viewer.open(bad, cx);
        ++bursts_;
        break;
    }
    return install(cx, viewer, textured);
  }

 private:
  enum class Phase { initial, failure, install } phase_ = Phase::initial;
  static constexpr unsigned cycles = 64;
  std::size_t baseline_ = 0;
  std::uint64_t uploads_ = 0;
  unsigned installed_ = 0, cancelled_ = 0, failures_ = 0, bursts_ = 0;
  std::weak_ptr<const cgpui::ScenePass> previous_;
  std::weak_ptr<const cgpui::SceneTexture> old_atlas_;

  bool install(const cgpui::ViewContext& cx, model::Viewer& viewer, const model::Source& textured) {
    phase_ = Phase::install;
    if (installed_ % 2) viewer.open(textured, cx);
    else viewer.open({textured.file.parent_path() / "boat.glb", {}}, cx);
    return viewer.loading();
  }

  bool fail(const char* why) const {
    std::cerr << "model churn after " << installed_ << " installs: " << why << '\n';
    return false;
  }
};

} // namespace lab::scene3d::probe
