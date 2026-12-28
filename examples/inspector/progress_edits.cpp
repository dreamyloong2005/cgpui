#include "progress_edits.hpp"
#include "live_progress.hpp"

#include <algorithm>
#include <cmath>

namespace inspector {
using namespace cgpui;
using namespace cgpui::devtools;
namespace {
LiveRgb cycle(LiveRgb value, LiveRgb original, bool forward) {
  // Keep arbitrary source colours reachable in both directions.
  std::array<LiveRgb, 8> palette{{{0, 255, 0}, {255, 112, 67}, {0, 0, 255}, {99, 224, 190},
                                  {255, 193, 7}, {242, 246, 255}, {20, 26, 40}, original}};
  auto end = palette.end() - 1;
  if (std::find(palette.begin(), end, original) == end) ++end;
  auto it = std::find(palette.begin(), end, value);
  if (it == end) return original;
  if (forward) return ++it == end ? palette.front() : *it;
  return *(it == palette.begin() ? end - 1 : it - 1);
}
} // namespace

void ProgressEdits::bind(const LiveProgress& live) {
  revision_ = live.revision();
  undo_.clear();
  const auto& patch = live.active_;
  source_ = {};
  if (auto it = patch.parameters.find("fill"); it != patch.parameters.end()) source_.colors[0] = it->second;
  if (auto it = patch.parameters.find("track"); it != patch.parameters.end()) source_.colors[1] = it->second;
  const auto theme = live_theme(live.original_, patch);
  if (const auto color = theme.color(theme_token("demo.surface"))) {
    const auto byte = [](float c) {
      return std::uint8_t(std::lround(std::clamp(c, 0.f, 1.f) * 255.f));
    };
    source_.colors[2] = {byte(color->r), byte(color->g), byte(color->b)};
  }
  source_.gap = theme.spacing(theme_token("demo.gap")).value_or(source_.gap);
  if (auto it = patch.layout.find("demo/slider"); it != patch.layout.end())
    source_.width = it->second.width.value_or(source_.width);
  if (auto it = patch.layout.find("demo/hint"); it != patch.layout.end())
    source_.visible = it->second.visible.value_or(source_.visible);
  slider_ = !patch.controls || std::ranges::any_of(patch.controls->children, [](const auto& child) {
    return child.key == "demo/slider" && !child.number;
  });
  current_ = source_;
}

bool ProgressEdits::available(std::size_t row) const { return row < 6 && (row != 4 || slider_); }
bool ProgressEdits::can_undo() const { return !undo_.empty(); }
bool ProgressEdits::dirty() const { return current_ != source_; }

bool ProgressEdits::changed(std::size_t row) const {
  if (row < 3) return current_.colors[row] != source_.colors[row];
  if (row == 3) return current_.gap != source_.gap;
  if (row == 4) return current_.width != source_.width;
  return row == 5 && current_.visible != source_.visible;
}

bool ProgressEdits::change(std::size_t row, EditAction action) {
  if (action == EditAction::undo) {
    if (undo_.empty()) return false;
    current_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  auto next = current_;
  if (action == EditAction::reset) next = source_;
  else {
    if (!available(row) || (action != EditAction::next && action != EditAction::previous)) return false;
    const bool forward = action == EditAction::next;
    if (row < 3) next.colors[row] = cycle(next.colors[row], source_.colors[row], forward);
    else if (row == 3) next.gap = std::clamp(next.gap + (forward ? 1.f : -1.f), 0.f, 24.f);
    else if (row == 4) next.width = std::clamp(next.width + (forward ? 8.f : -8.f), 96.f, 200.f);
    else next.visible = !next.visible;
  }
  if (next == current_) return false;
  if (undo_.size() == 32) undo_.pop_front();
  undo_.push_back(current_);
  current_ = next;
  return true;
}

void ProgressEdits::publish(LiveProgress& live, WindowRuntime& runtime, FrameObserver& observer) const {
  if (revision_ != live.revision()) return;
  auto patch = live.active_;
  if (changed(0)) patch.parameters["fill"] = current_.colors[0];
  if (changed(1)) patch.parameters["track"] = current_.colors[1];
  if (changed(2)) patch.colors["demo.surface"] = current_.colors[2];
  if (changed(3)) patch.spacing["demo.gap"] = current_.gap;
  if (changed(4)) patch.layout["demo/slider"].width = current_.width;
  if (changed(5)) patch.layout["demo/hint"].visible = current_.visible;
  live.install(runtime, observer, patch);
}
} // namespace inspector
