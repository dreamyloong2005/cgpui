#include "live_progress.hpp"
#include "prepare_progress.hpp"

#include "../component_lab/progress.hpp"
#include "cgpui/app/window.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>
#include <vector>

namespace inspector {
using namespace cgpui;
using namespace cgpui::devtools;

LiveProgress::LiveProgress(const Theme& original) : original_(original) {}

LiveSchema LiveProgress::schema() {
  return {.scene = "progress", .colors = {"demo.surface"},
          .spacing = {{"demo.gap", 0, 24}}, .color_parameters = {"fill", "track"},
          .layout = {{.key = "demo/slider", .width = WidthRange{96, 200}, .actions = {"adjust", "fine-adjust"}},
                     {.key = "demo/hint", .visibility = true}},
          .controls = ControlsField{"demo/controls", {"demo/slider", "demo/value"}, 12}};
}

std::uint64_t LiveProgress::revision() const { return revision_; }

const std::optional<LiveError>& LiveProgress::error() const { return error_; }

const EffectHandle& LiveProgress::effect() const { return effect_; }

Commit LiveProgress::apply(WindowRuntime& runtime, FrameObserver& observer, LiveUpdate update,
                           EffectHandle candidate) {
  if (update.revision <= newest_) return Commit::stale;
  newest_ = update.revision;
  if (!update.result) {
    error_ = std::move(update.result.error());
    return Commit::rejected;
  }
  error_.reset();
  if (*update.result == active_ && (!candidate || candidate == effect_)) return Commit::unchanged;
  if (candidate) {
    if (auto failure = prepare_progress(runtime, candidate)) {
      error_ = std::move(failure);
      return Commit::rejected;
    }
  }

  active_ = std::move(*update.result);
  revision_ = update.revision;
  install(runtime, observer, active_, std::move(candidate));
  return Commit::applied;
}

void LiveProgress::install(WindowRuntime& runtime, FrameObserver& observer, const LivePatch& patch,
                           EffectHandle candidate) {
  auto theme = live_theme(original_, patch);
  lab::ProgressColors colors;
  const auto& parameters = patch.parameters;
  if (auto it = parameters.find("fill"); it != parameters.end()) colors.fill = it->second.color();
  if (auto it = parameters.find("track"); it != parameters.end()) colors.track = it->second.color();

  lab::ProgressLayout layout;
  const auto& overrides = patch.layout;
  if (auto it = overrides.find("demo/slider"); it != overrides.end()) {
    layout.slider_width = it->second.width.value_or(layout.slider_width);
    layout.fine_adjust = it->second.action == "fine-adjust";
  }
  if (auto it = overrides.find("demo/hint"); it != overrides.end())
    layout.show_hint = it->second.visible.value_or(layout.show_hint);
  if (const auto& controls = patch.controls) {
    layout.grouped = true;
    layout.column = controls->column;
    layout.gap = controls->gap;
    layout.slider = lab::ProgressKey::none;
    for (const auto& child : controls->children) {
      auto& key = child.number ? layout.number : layout.slider;
      key = child.key == "demo/slider" ? lab::ProgressKey::slider : lab::ProgressKey::value;
    }
    layout.number_first = !controls->children.empty() && controls->children.front().number;
  }

  // No callbacks until all parameters and the frame stamp agree. set_app_theme
  // may cause a synchronous redraw and leaves existing per-window overrides intact.
  std::vector<WindowRuntimeId> retire;
  for (const auto& record : runtime.window_runtime_records()) {
    if (!record.active) continue;
    if (auto* view = dynamic_cast<lab::Progress*>(runtime.find_view(record.root_view_id))) {
      if (candidate) view->set_effect(candidate);
      view->set_colors(colors);
      if (view->set_layout(layout)) retire.push_back(record.runtime_id);
    }
  }
  if (candidate) effect_ = std::move(candidate);
  observer.set_resource_revision(revision_);
  runtime.set_app_theme(std::move(theme));
  // No-op after a synchronous install. If painting is deferred or suspended,
  // release stale input now, resolving each window anew across callbacks.
  for (const auto id : retire) {
    Window(runtime, id).with_context([](const ViewContext& cx) {
      if (auto* view = dynamic_cast<lab::Progress*>(cx.runtime.find_view(cx.view_id)))
        view->retire_controls(cx);
    });
  }
}

} // namespace inspector
