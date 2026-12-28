#include "panel.hpp"
#include "panel_async.hpp"
#include "panel_attempt.hpp"
#include "panel_cpu.hpp"
#include "panel_dispatch.hpp"
#include "timeline.hpp"
#include "cgpui/ui/style_values.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace inspector {
using namespace cgpui;
namespace {
constexpr Color ink = rgb(230, 237, 249), muted = rgb(147, 166, 195);
constexpr Color panel = rgb(28, 37, 54), field = rgb(43, 55, 77);
constexpr Color mint = rgb(99, 224, 190), sky = rgb(139, 193, 255);
constexpr Color amber = rgb(255, 202, 121), coral = rgb(255, 147, 151);
using std::to_string;

std::string element(std::optional<ElementId> id) {
  return id ? "#" + to_string(id->value) : "none";
}

struct Row {
  const char* title;
  std::string first, second;
  Color color = ink;
};

Row describe(const Dispatch& e) {
  auto [title, first, second] = dispatch_lines(e);
  return {title, std::move(first), std::move(second), e.cancelled || e.truncated || e.history_clipped ? amber : ink};
}

Row describe(const HandlerReturn& handler) {
  auto [title, first, second] = dispatch_lines(handler);
  const auto& result = handler.step.result;
  return {title, std::move(first), std::move(second), result.cancelled ? amber : result.consumed ? mint : sky};
}

Row describe(const AsyncInvalidation& request) {
  auto [first, second] = async_lines(request);
  return {"Async request", std::move(first), std::move(second), request.dropped ? amber : sky};
}

Row describe(const AttemptRun& run) {
  const auto& attempt = run.first;
  auto [first, second] = attempt_lines(attempt, run.last);
  const bool waiting = attempt.stop == AttemptStop::not_ready && !attempt.dropped;
  return {"No frame sample", std::move(first), std::move(second), waiting ? sky : amber};
}

Row describe_cpu(const Presented& f, bool ui) {
  auto [first, second] = ui ? ui_lines(f) : cpu_lines(f);
  return {ui ? "UI stages" : "CPU stages", std::move(first), std::move(second), sky};
}

Row describe(const Presented& f) {
  const auto count = [](auto n) { return n ? to_string(*n) : "N/A"; };
  return {"Presented", "Frame " + to_string(f.frame) + "    r" + to_string(f.revision) +
          "    Focus " + element(f.focus) + (f.pointer_captured ? "    Pointer captured" : "    Pointer free"),
          "CPU stages " + cpu(f.cpu_ms) + "    Draws: " + count(f.submitted) + " submitted / " +
          count(f.dropped) + " dropped    Upload " + (f.upload_bytes ? to_string(*f.upload_bytes) + " B" : "N/A")};
}

Row describe(const InputChange& change) {
  const auto keyboard = [](const InputOwners& s) {
    return element(s.focus) + (s.view ? " / view #" + to_string(s.view->value) : "") +
           (s.window_focused ? " (active)" : " (inactive)");
  };
  const auto capture = [](const InputOwners& s) -> std::string {
    if (!s.capture) return "free";
    if (const auto* id = s.capture->element_id()) return "element #" + to_string(id->value);
    return "view #" + to_string(s.capture->view_id()->value);
  };
  return {"Input changed", "Focus " + keyboard(change.before) + " -> " + keyboard(change.after),
          "Capture " + capture(change.before) + " -> " + capture(change.after) +
          "    Observed at #" + to_string(change.observed_at), mint};
}

Row describe(const Reload& r) {
  const auto revisions = "Attempted r" + to_string(r.attempted) + "     Active r" + to_string(r.active);
  switch (r.result) {
    case Commit::applied: return {"Reload applied", revisions, "New revision active", mint};
    case Commit::unchanged: return {"Reload unchanged", revisions, "No changes to apply"};
    case Commit::stale: return {"Reload stale", revisions, "Older or duplicate revision ignored", amber};
    case Commit::rejected:
      return {"Reload rejected", revisions, r.line ? "Line " + to_string(r.line) +
              (r.column ? ", column " + to_string(r.column) : "") : "Location unavailable", coral};
  }
  return {"Reload", revisions, "Unknown result"};
}
} // namespace

void Panel::paint_timeline(PaintList& list) const {
  const auto& log = session_.timeline;
  const auto& entries = log.entries();
  const auto first = std::min(log.offset(), entries.size());
  const auto end = std::min(first + Timeline::page, entries.size());
  const Color state = log.paused() ? amber : mint;
  list.fill_text({{20, 16}, {180, 32}}, ink, "Event timeline", {}, 21);
  list.fill_rounded_rect({{196, 27}, {8, 8}}, state, BorderRadii::all(4));
  list.fill_text({{214, 20}, {104, 24}}, state, log.paused() ? "Paused" : "Recording", {}, 14);
  const auto range = entries.empty() ? "No entries" : to_string(first + 1) + " - " + to_string(end) +
                                                     " of " + to_string(entries.size());
  list.fill_text({{334, 20}, {300, 24}}, muted, range + "    /    Newest first", {}, 14);
  list.fill_rounded_rect({{664, 15}, {160, 32}}, panel, BorderRadii::all(6));
  list.fill_text({{682, 20}, {138, 24}}, amber, "GPU time: N/A", {}, 15);

  list.fill_rounded_rect({{16, 60}, {808, 448}}, panel, BorderRadii::all(9));
  if (entries.empty())
    list.fill_text({{100, 266}, {670, 28}}, muted, log.paused() ? "Press Space to resume recording." :
        "Waiting for activity. Interact with Progress A or B to see events here.", {}, 16);
  for (auto i = first; i < end; ++i) {
    const auto& entry = entries[i];
    const auto* frame = log.cpu_detail(CpuView::summary) ? nullptr : std::get_if<Presented>(&entry.detail);
    const auto row = frame ? describe_cpu(*frame, log.cpu_detail(CpuView::ui)) :
        std::visit([](const auto& detail) { return describe(detail); }, entry.detail);
    const float y = 60 + 56 * float(i - first);
    const bool all = !entry.window.value, a = entry.window == session_.root;
    if (i != first) list.fill_rect({{32, y}, {768, 1}}, field);
    list.fill_rounded_rect({{30, y + 14}, {36, 28}}, field, BorderRadii::all(6));
    list.fill_text({{all ? 40.f : 43.f, y + 18}, {26, 20}}, all ? amber : a ? mint : sky,
                   all ? "All" : a ? "A" : "B", {}, 13);
    list.fill_text({{82, y + 7}, {156, 22}}, row.color, row.title, {}, 14);
    list.fill_text({{82, y + 29}, {156, 20}}, muted, "#" + to_string(entry.sequence), {}, 12);
    // A long sequence of numeric identifiers must not wrap into the next record.
    list.push_clip({{244, y}, {558, 56}});
    list.fill_text({{244, y + 7}, {1200, 22}}, ink, row.first, {}, 14);
    list.fill_text({{244, y + 29}, {1200, 20}}, muted, row.second, {}, 13);
    list.pop_clip();
  }
  if (entries.size() > Timeline::page) {
    const float step = 432.f / float(entries.size());
    list.fill_rounded_rect({{811, 68 + step * float(first)}, {4, step * Timeline::page}}, muted, BorderRadii::all(2));
  }
  list.fill_text({{24, 522}, {788, 22}}, muted,
      "A / B: Progress windows     All: session reload     Arrow keys pause recording     Limit: " +
      to_string(Timeline::capacity), {}, 13);
  list.fill_text({{24, 552}, {788, 24}}, ink, std::string(log.paused() ? "Space: resume" : "Space: pause") +
      "    Up: newer    Down: older    Home: latest    " +
      (log.cpu_detail() ? "F8: summary" : "F8: CPU stages") +
      (log.cpu_detail(CpuView::ui) ? "    F9: summary" : "    F9: UI stages") + "    F7: exit and clear", {}, 14);
}
} // namespace inspector
