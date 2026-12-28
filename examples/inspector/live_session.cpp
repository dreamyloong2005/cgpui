#include "session.hpp"

#include "cgpui/prelude.hpp"

#include <iostream>

namespace inspector {
using namespace cgpui;

const LiveProgress* Session::live_progress() const {
  return live_ ? &*live_ : nullptr;
}

void Session::watch(const ViewContext& cx) {
  live_.emplace(cx.app_theme());
  if (editing_enabled) edits_.bind(*live_);
  if (watch_effect)
    feed_ = std::make_unique<devtools::EffectFeed>(live_path, LiveProgress::schema());
  else
    file_ = std::make_unique<devtools::LiveFile>(live_path, LiveProgress::schema());
  timer_ = cx.schedule_repeating_timer(25, [this](const ViewContext& tick) {
    Window panel(tick.runtime, tool);
    if (!observer || !panel.active()) {
      stop(tick.runtime);
      return;
    }
    std::optional<devtools::EffectUpdate> change;
    if (feed_) change = feed_->take();
    else if (auto patch = file_->take()) change = devtools::EffectUpdate{std::move(*patch), {}};
    if (!change) return;
    const bool had_error = live_->error().has_value();
    const auto revision = change->live.revision;
    const auto result = live_->apply(tick.runtime, *observer, std::move(change->live),
                                     std::move(change->program));
    // Record the decision after apply: theme changes can synchronously present.
    drain_attempts();
    const auto* location = result == Commit::rejected && live_->error() ? &*live_->error() : nullptr;
    const bool recorded = timeline.record(Reload{result, revision, live_->revision(),
                                                  location ? location->line : 0, location ? location->column : 0});
    if (result == Commit::applied && editing_enabled) {
      edit_notice_.clear();
      edits_.bind(*live_);
      panel.request_render();
    } else if (result == Commit::applied && watch_effect) {
      const bool initial_program = !effect;
      effect = live_->effect();
      if (initial_program) capture(tick.runtime, false);
      else panel.request_render();
    } else if (result == Commit::rejected) {
      const auto& error = *live_->error();
      std::cerr << live_path << ':' << error.line << ':' << error.column << ": "
                << error.message << " (rejected r" << revision
                << ", keeping r" << live_->revision() << ")\n";
      panel.request_render();
    } else if (recorded || (result == Commit::unchanged && had_error)) {
      panel.request_render();
    }
  });
}

void Session::stop(WindowRuntime& runtime) {
  timeline.close();
  if (timer_.value) (void)runtime.cancel_timer(timer_);
  timer_ = {};
  file_.reset();
  feed_.reset();
  // A theme install can synchronously redraw either preview. Detach our
  // callbacks first and keep the observer alive until the restore is staged.
  auto retiring = std::move(observer);
  editing = false;
  if (live_ && retiring && edits_.dirty()) {
    edits_.bind(*live_);
    edits_.publish(*live_, runtime, *retiring);
  }
  edits_ = {};
  edit_notice_.clear();
  live_.reset();
  ticket = {};
}

std::string Session::live_status() const {
  if (!live_) return {};
  std::string label = "Live r" + std::to_string(live_->revision());
  if (editing && !edit_notice_.empty()) label += "    /    " + edit_notice_;
  if (auto& error = live_->error()) {
    label += "    /    " + std::to_string(error->line) + ":" +
             std::to_string(error->column) + " " + error->message;
  } else if (ticket.frame()) {
    label += "    /    Snapshot r" + std::to_string(ticket.frame()->resource_revision);
  }
  return label;
}

} // namespace inspector
