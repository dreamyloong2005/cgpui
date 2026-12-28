#include "../../examples/inspector/timeline.hpp"

#include <limits>
#include <type_traits>

namespace {
using namespace cgpui;
using namespace inspector;
constexpr WindowRuntimeId root{3}, other{17}, foreign{24};
constexpr Reload failed{Commit::rejected, 12, 8, 4, 20};
static_assert(Timeline::capacity == 128 && Timeline::page == 8);
static_assert(std::is_trivially_copyable_v<Entry>); // No owning event routes, strings or frame data.

bool sessions() {
  Timeline log;
  EventDispatchRecord event;
  FrameSample frame{.key = {.window = root, .present_sequence = 1}};
  if (log.active() || log.paused() || log.offset() || log.record(root, event) ||
      log.record(frame) || log.record(failed) || !log.entries().empty()) return false;
  log.open(root, {});
  if (log.active()) return false;
  log.open({}, other);
  if (log.active()) return false;
  log.open(root, root);
  if (log.active()) return false;
  log.open(root, other);
  if (!log.active() || log.record({}, event) || log.record(foreign, event)) return false;
  frame.key.window = foreign;
  if (log.record(frame) || !log.record(other, event) || log.entries().front().sequence != 1) return false;
  log.pause();
  frame.key.window = root;
  if (!log.paused() || log.record(root, event) || log.record(frame) || log.record(failed) ||
      log.entries().size() != 1) return false;
  log.pause();
  if (log.paused() || !log.record(frame) || log.entries().front().sequence != 2) return false;
  log.pause();
  log.close();
  if (log.active() || log.paused() || !log.entries().empty() || log.offset() || log.record(failed)) return false;
  log.open(other, foreign);
  return !log.record(frame) && log.record(foreign, event) && log.entries().front().sequence == 1;
}

bool metadata() {
  Timeline log;
  log.open(root, other);
  {
    EventDispatchRecord e{.sequence = 90, .view_id = {14}, .event_kind = EventKind::text_input,
                          .route = {.target_view_id = {14}, .target_element_id = ElementId{75},
                                    .element_ancestry = {{2}, {75}}, .view_ancestry = {{14}}},
                          .result = EventResult::cancelled_event()};
    FrameSample f{.key = {.window = other, .present_sequence = 63}, .resource_revision = 8};
    f.input.keyboard_focus_element_owner = ElementId{7};
    f.input.pointer_captured = true;
    f.input.pointer_capture_owner = PointerCaptureOwner::element({5});
    f.nodes.push_back({.text = "Not timeline content"});
    f.statistics.frame_time_ms = 3.25;
    f.statistics.submitted_command_count = 19;
    auto& renderer = f.statistics.renderer_frame.emplace();
    renderer.submitted_draws.total_count = 12;
    renderer.dropped_draws.total_count = 4;
    renderer.upload_bytes.total_byte_count = 8192;
    if (!log.record(root, e) || !log.record(f) || !log.record(failed)) return false;
  }
  const auto& rows = log.entries();
  if (rows.size() != 3 || rows[0].window.value || rows[1].window != other || rows[2].window != root ||
      rows[0].sequence != 3 || rows[1].sequence != 2 || rows[2].sequence != 1) return false;
  const auto* r = std::get_if<Reload>(&rows[0].detail);
  const auto* f = std::get_if<Presented>(&rows[1].detail);
  const auto* e = std::get_if<Dispatch>(&rows[2].detail);
  return r && r->result == Commit::rejected && r->attempted == 12 && r->active == 8 && r->line == 4 &&
         r->column == 20 && f && f->frame == 63 && f->revision == 8 && f->focus == ElementId{7} &&
         f->pointer_captured && f->cpu_ms == 3.25 && f->submitted == 12 && f->dropped == 4 &&
         f->upload_bytes == 8192 && e && e->kind == EventKind::text_input && e->view == 14 &&
         e->target == ElementId{75} && e->depth == 2 && e->consumed && e->cancelled;
}

bool unavailable() {
  Timeline log;
  log.open(root, other);
  FrameSample f{.key = {.window = root}};
  for (double ms : {0., -1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
    ++f.key.present_sequence;
    f.statistics.frame_time_ms = ms;
    if (!log.record(f)) return false;
    const auto& row = std::get<Presented>(log.entries().front().detail);
    if (row.cpu_ms || row.submitted || row.dropped || row.upload_bytes || row.focus || row.pointer_captured)
      return false;
  }
  f.statistics.frame_time_ms = 1.5;
  auto& renderer = f.statistics.renderer_frame.emplace();
  for (unsigned mask = 0; mask < 16; ++mask) {
    ++f.key.present_sequence;
    renderer.submitted_draws.saturated = (mask & 1) != 0;
    renderer.dropped_draws.saturated = (mask & 2) != 0;
    renderer.upload_bytes.saturated = (mask & 4) != 0;
    renderer.timings.saturated = (mask & 8) != 0;
    if (!log.record(f)) return false;
    const auto& row = std::get<Presented>(log.entries().front().detail);
    const auto zero = [](bool saturated) { return saturated ? std::nullopt : std::optional<std::size_t>{0}; };
    if (row.cpu_ms != (renderer.timings.saturated ? std::nullopt : std::optional<double>{1.5}) ||
        row.submitted != zero(renderer.submitted_draws.saturated) ||
        row.dropped != zero(renderer.dropped_draws.saturated) ||
        row.upload_bytes != zero(renderer.upload_bytes.saturated)) return false;
  }
  return true;
}

bool paging() {
  Timeline log;
  log.open(root, other);
  if (!log.record(failed)) return false;
  log.scroll(3);
  if (!log.paused() || log.offset()) return false;
  log.pause();
  for (int i = 2; i <= 137; ++i)
    if (!log.record(failed)) return false;
  const auto& rows = log.entries();
  if (rows.size() != 128) return false;
  for (std::size_t i = 0; i < rows.size(); ++i)
    if (rows[i].sequence != 137 - i) return false;
  log.scroll(12);
  log.scroll(-2);
  if (!log.paused() || log.offset() != 10 || log.record(failed)) return false;
  log.scroll(std::numeric_limits<int>::max());
  if (log.offset() != 120) return false;
  log.scroll(std::numeric_limits<int>::min());
  if (log.offset() || !log.paused()) return false;
  log.scroll(6);
  log.home();
  if (!log.paused() || log.offset()) return false;
  log.scroll(5);
  log.pause();
  if (log.paused() || log.offset()) return false;
  log.home();
  return !log.paused() && !log.offset() && log.record(failed) && rows.front().sequence == 138;
}
} // namespace

int main() {
  if (!sessions()) return 1;
  if (!metadata()) return 2;
  if (!unavailable()) return 3;
  return paging() ? 0 : 4;
}
