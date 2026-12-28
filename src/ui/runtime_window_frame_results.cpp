#include "ui_internal.hpp"
#include "observation/async_scope_internal.hpp"
#include "runtime_surface_extent_internal.hpp"
#include "runtime_window_lifetime_internal.hpp"
#include "runtime_window_store_internal.hpp"
#include "observation/render_internal.hpp"
namespace cgpui {

Result<void> WindowRuntime::try_draw_frame_for_record(
    WindowRuntimeRecord& record, View& view) {
  if (!record.active || !record.window || !record.renderer || state_->core.should_quit_) return {};
  detail::CallbackPause pause(state_->diagnostics);
  const RuntimeWindowCallbackScope callback_scope(*this);
  const detail::ChildRedraws::Frame frame_scope(state_->scheduling.child_redraws_, record.runtime_id);
  record.redraw_scheduled = false;
  if (runtime_surface_suspended(record.framebuffer_size, record.scale)) return {};
  auto sink = state_->diagnostics.observation_.lock();
  auto sample = sink ? sink->begin(record.runtime_id) : nullptr;
  if (auto resized = state_->windows.surface_resizes_.retry(record.runtime_id, *record.renderer); !resized)
    return resized;
  if (runtime_surface_suspended(record.framebuffer_size, record.scale) ||
      !record.active || !record.window || !record.renderer ||
      state_->core.should_quit_ || state_->core.shutting_down_) return {};

  FrameStatistics frame_statistics;
  frame_statistics.render_pass_count = 1;

  ViewContext render_context = context_for_record(record);
  RenderTreeKind tree_kind = RenderTreeKind::none;
  std::optional<ElementId> rendered_root_id;
  std::size_t static_node_count = 0;
  std::optional<AccessibilityTreeSnapshot> accessibility_snapshot;
  if (sample) sample->timing.begin();
  if (view.supports_static_render()) {
    const StaticElementTreeView rendered = view.render_static(render_context);
    if (!record.active) return {};
    if (!rendered.empty() && rendered.valid()) {
      install_static_tree_for_record(record, rendered);
      rendered_root_id = rendered.root_id();
      static_node_count = rendered.size();
      tree_kind = RenderTreeKind::static_element_tree;
      accessibility_snapshot = static_accessibility_snapshot_for(
          rendered, AccessibilitySnapshotOptions{
              .focused_element_id = record.input.keyboard_focus_element_owner});
    }
  }
  if (tree_kind != RenderTreeKind::static_element_tree) {
    AnyElement rendered = view.render(render_context);
    if (!record.active) return {};
    install_rendered_element_for_record(
        record, std::move(rendered), tree_kind, rendered_root_id);
  }
  if (sample) sample->timing.end(&UiTimings::build_ns);

  state_->diagnostics.last_render_record_ = RenderRecord{
      .sequence = ++state_->diagnostics.render_sequence_,
      .view_id = record.root_view_id,
      .viewport_size = record.viewport_size,
      .tree_kind = tree_kind,
      .root_element_id = rendered_root_id,
      .static_node_count = static_node_count,
  };
  if (state_->core.after_render_callback_) {
    state_->core.after_render_callback_(context_for_record(record), *state_->diagnostics.last_render_record_);
  }
  if (!record.active) return {};
  if (sample) sample->timing.begin();
  if (accessibility_snapshot.has_value()) {
    update_platform_accessibility_tree_for_record(record, *accessibility_snapshot);
  } else {
    publish_element_tree_for_record(record, sample ? sample->grid_observer : nullptr,
                                    sample ? sample->flex_observer : nullptr);
  }
  if (record.active) apply_record_ime_placement(record);
  if (sample) sample->timing.end(&UiTimings::layout_ns);
  if (!record.active) return {};
  std::vector<WindowControlRegion> window_control_regions;
  if (state_->core.should_quit_ || state_->core.shutting_down_) return {};
  if (runtime_surface_suspended(record.framebuffer_size, record.scale)) return {};
  if (state_->windows.surface_resizes_.has_pending(record.runtime_id))
    return std::unexpected(Error{ErrorCode::renderer_recovery_pending,
        "a renderer resize became pending during view callbacks"});
  if (sample) sample->stage({record.viewport_size, record.scale, record.input, *record.renderer,
      element_tree_for_record(record), static_tree_for_record(record)});
  if (sample && (!record.active || !record.renderer || !record.window ||
                 state_->core.should_quit_ || state_->core.shutting_down_)) return {};
  auto& hints = state_->windows.window_runtime_records_->paint_reservation;
  const auto hint = hints.begin(record.runtime_id);
  auto result = render_view(
      *record.renderer, view, record.viewport_size, record.scale, nullptr,
      runtime_window_clear_color(record), &window_control_regions,
      element_tree_for_record(record), &frame_statistics, sample.get(), hint.commands);
  if (!result) return std::unexpected(result.error());
  if (!record.active) return {};
  if (!state_->windows.surface_resizes_.has_pending(record.runtime_id))
    state_->scheduling.frame_readiness_.clear(*this, record.runtime_id);
  // Lifetime scope retains the record, not its renderer/window after reentrant close.
  if (!record.active || record.window == nullptr || record.renderer == nullptr ||
      state_->core.should_quit_ || state_->core.shutting_down_) return {};
  runtime_publish_window_control_regions(
      record.window, std::move(window_control_regions));
  state_->diagnostics.last_renderer_frame_diagnostics_ =
      runtime_renderer_frame_diagnostic_snapshot(*record.renderer);

  state_->diagnostics.frame_index_ += 1;
  frame_statistics.frame_index = state_->diagnostics.frame_index_;
  if (state_->diagnostics.last_render_record_.has_value()) {
    state_->diagnostics.last_render_record_->statistics = frame_statistics;
  }
  state_->diagnostics.last_frame_statistics_ = frame_statistics;
  if (hint.window.value) hints.publish(hint, frame_statistics.paint_command_count);
  if (sample) sample->publish(frame_statistics);
  if (state_->core.after_frame_callback_) {
    state_->core.after_frame_callback_(context_for_record(record));
  }
  return {};
}

} // namespace cgpui
