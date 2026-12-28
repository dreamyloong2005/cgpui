#pragma once

#include "timeline.hpp"
#include "progress_edits.hpp"
#include "cgpui/devtools/effect_feed.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/view.hpp"

#include <cstdint>
#include <string_view>

namespace cgpui { struct AppContext; }

namespace inspector {

enum class TraceControl { open, close, pause, newer, older, home };

// The example owns its callbacks and one current request, not a screenshot history.
struct Session {
  std::unique_ptr<cgpui::FrameObserver> observer;
  cgpui::WindowRuntimeId root, other, tool, target;
  cgpui::CaptureTicket ticket;
  Timeline timeline;
  bool grid_mode = false;
  bool flex_mode = false;
  bool controls_locked = false; // keep native shader trials in their requested recording mode
  bool editing_enabled = false;
  bool editing = false;
  std::size_t edit_row = 0;
  bool verified = false;
  std::filesystem::path live_path;
  bool watch_effect = false;
  cgpui::EffectHandle effect;

  [[nodiscard]] bool layout_mode() const;
  [[nodiscard]] std::unique_ptr<cgpui::View> make_scene(bool secondary) const;
  [[nodiscard]] std::string scene_title(bool secondary) const;
  void attach(cgpui::AppContext& context, bool smoke);
  void trace_control(TraceControl control);
  void edit(cgpui::WindowRuntime& runtime, EditAction action);
  [[nodiscard]] const ProgressEdits& edits() const;
  [[nodiscard]] const LiveProgress* live_progress() const;
  [[nodiscard]] std::string live_status() const;
  void capture(cgpui::WindowRuntime& runtime, bool switch_window);
  void verify_panel(const cgpui::ViewContext& context);

 private:
  std::unique_ptr<cgpui::devtools::LiveFile> file_;
  std::unique_ptr<cgpui::devtools::EffectFeed> feed_;
  std::optional<LiveProgress> live_;
  ProgressEdits edits_;
  std::string edit_notice_;
  cgpui::TimerId timer_{};
  bool drain_attempts();
  void watch(const cgpui::ViewContext& cx);
  void stop(cgpui::WindowRuntime& runtime);
  bool started_ = false;
  bool update_panel_ = false;
  bool was_live_ = false;
  enum class Smoke { disabled, first, second, dispatching, timeline, done };
  bool verify_target(const cgpui::ViewContext& context);
  bool verify_layout(const cgpui::ViewContext& context, std::string_view backend);
  std::uint64_t first_layout_request_ = 0;
  bool verify_input_trace(cgpui::WindowRuntime& runtime);
  Smoke smoke_ = Smoke::disabled;
  unsigned stale_captures_ = 0;
  void after_frame(const cgpui::ViewContext& context);
};

} // namespace inspector
