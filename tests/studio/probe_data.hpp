#pragma once

#include "probe.hpp"

namespace studio_probe {

inline bool selected(const DataGrid& grid, std::size_t row) {
  const auto active = grid.active();
  return active && active->row == row && active->column == 1 && grid.selection() &&
         grid.selection()->active == GridKey{row + 1, 2} && grid.cell_text({row, 1}).has_value();
}

inline bool Probe::child(const ViewContext& cx, const FrameSample& frame) {
  const auto& layout = workspace.session.layout();
  auto* scene = dynamic_cast<lab::dock::Scene*>(cx.runtime.find_view(cx.view_id));
  if (!scene || workspace.windows.size() != 2 || layout.windows.size() != 2 ||
      panels.owner(table) != cx.window_runtime_id || !panels.ready(table) ||
      !control(frame, "Data grid") || layout.window_of(layout.group_of(table)) == dock_main) return false;
  // TestContext targets the root. Address the real child with its own focus.
  const auto& grid = panels.data.grid;
  if (phase == "child") {
    const auto cell = grid.cell_rect({4, 1});
    if (!cell || !selected(grid, 2)) return false;
    const Point p{cell->origin.x + 12, cell->origin.y + 12};
    phase = "changed";
    return scene->handle_event(PointerButton{MouseButton::left, true, 1, p}, cx).consumed &&
           scene->handle_event(PointerButton{MouseButton::left, false, 1, p}, cx).consumed;
  }
  if (!selected(grid, 4)) return false;
  phase = "return";
  if (!scene->handle_event(KeyboardKey{.key_code = 'M', .modifiers = {.control = true}}, cx).consumed)
    return false;
  Window(cx.runtime, cx.runtime.root_window_runtime_id()).request_render();
  return true;
}

inline bool Probe::data(const ViewContext& cx, const FrameSample& frame) {
  const auto& grid = panels.data.grid;
  const auto& layout = workspace.session.layout();
  if (phase == "return") {
    const auto now = cx.diagnostics_snapshot();
    if (now.runtime_window_record_count != baseline.runtime_window_record_count ||
        now.active_runtime_window_count != baseline.active_runtime_window_count ||
        now.retired_native_child_window_count != baseline.retired_native_child_window_count) {
      // Only native window retirement needs a delayed recheck. PDF, map
      // and playback transitions rely on their own wakeups.
      (void)cx.schedule_timer(25, [](const auto& root) { root.request_render(); });
      return true;
    }
    if (workspace.windows.size() != 1 || panels.owner(table) != cx.window_runtime_id || !selected(grid, 4))
      return false;
    auto saved = decode_dock_layout(snapshot);
    phase = "restored";
    return saved && workspace.restore(std::move(*saved));
  }
  const auto metrics = panels.signal.chart.metrics();
  if (!panels.ready(table) || !panels.ready(plot) || !control(frame, "Data grid") ||
      !control(frame, "Chart") || !grid.metrics().resident_cells || grid.row_count() != 1'000'000 ||
      !metrics.vertices || !metrics.uploads || !metrics.builds || main->host.panes().size() != 2) return false;
  if (phase == "start") {
    baseline = cx.diagnostics_snapshot();
    snapshot = encode_dock_layout(workspace.snapshot());
    const auto cell = grid.cell_rect({2, 1});
    if (!cell || snapshot.empty()) return false;
    std::cout << frame.backend.adapter_name << " software=" << frame.backend.software_adapter
              << " system=" << system << " scale=" << frame.scale.value << " first_data_ms=" << elapsed(start)
              << " cells=" << grid.metrics().resident_cells << " vertices=" << metrics.vertices << std::endl;
    const Point p{cell->origin.x + 12, cell->origin.y + 12};
    phase = "selected";
    cx.test_context().dispatch_pointer_button(MouseButton::left, true, p);
    cx.test_context().dispatch_pointer_button(MouseButton::left, false, p);
    return true;
  }
  if (phase == "selected") return selected(grid, 2) && press(cx, 'F', "child");
  if (!selected(grid, 4)) return false;
  if (phase == "restored")
    return encode_dock_layout(layout) == snapshot && press(cx, '4', "documents");
  if (phase != "final" || panels.owner(paper).value || panels.owner(islands).value ||
      panels.movie.ticking() || panels.movie.status().wants_play ||
      panels.calendar.value() != DateRange{{2024, 2, 28}, {2024, 2, 29}}) return false;
  std::ranges::sort(frame_times);
  const auto percentile = [&](std::size_t p) { return frame_times[(frame_times.size() * p - 1) / 100]; };
  std::cout << "studio input=injected physical=unverified grid=ok chart=ok float=ok restore=ok"
            << " dates=ok markdown=ok pdf=ok map=ok 3d=ok budget=ok frames=" << frames
            << " frame_p50_ms=" << percentile(50) << " frame_p95_ms=" << percentile(95)
            << " max_frame_ms=" << frame_times.back() << " total_ms=" << elapsed(start) << std::endl;
  phase = "done";
  return false;
}

inline bool Probe::documents(const ViewContext& cx, const FrameSample& frame) {
  const auto& notebook = panels.notebook.workspace;
  const auto& editor = notebook.editor();
  const auto page = panels.book.reader.status();
  const auto* source = control(frame, "Markdown source");
  const auto* reader = control(frame, "PDF reader");
  if (!panels.ready(notes)) {
    std::cerr << "Markdown pane unavailable after layout restore; viewport=" << cx.viewport_size.width
              << 'x' << cx.viewport_size.height << ". Studio needs room for the two-column Markdown pane "
              << "and PDF; provide a 1200x690 logical client area.\n";
    return false;
  }
  if (!panels.ready(paper) || !source || !control(frame, "Markdown preview") ||
      !reader || !notebook.visible_lines() || !page.error.empty() || panels.movie.ticking()) return false;
  if (!page.ready) return true;
  if (!page.images.uploads || !page.images.ready || page.pages < 2 || !page.images.wakeups) return false;
  if (phase == "documents") {
    if (page.page || editor.head() || editor.can_undo()) return false;
    std::cout << "first_pdf_ms=" << elapsed(switched) << " pages=" << page.pages
              << " markdown_blocks=" << editor.document().blocks().size() << std::endl;
    document = page.generation;
    cx.test_context().focus(*source->element_id);
    if (!main->handle_event(TextInput{.text = "Studio "}, cx).consumed) return false;
    cx.test_context().focus(*reader->element_id);
    return press(cx, 35, "turn", false); // End
  }
  if (page.page + 1 != page.pages || page.generation != document || !editor.can_undo() ||
      !editor.document().source().starts_with("Studio ") || !source->value.contains("Studio ")) return false;
  return phase == "turn" ? press(cx, '5', "field") : press(cx, '7', "journal");
}

inline bool Probe::journal(const ViewContext& cx, const FrameSample& frame) {
  const auto& calendar = panels.calendar;
  if (!panels.ready(dates) || !panels.ready(notes) || !control(frame, "Markdown source") ||
      !panels.notebook.workspace.editor().document().source().starts_with("Studio ")) return false;
  if (phase == "period") return calendar.value() == DateRange{{2024, 2, 28}, {2024, 2, 29}} &&
      press(cx, '3', "final");
  const bool first = phase == "journal";
  if (!first && (calendar.anchor() != CivilDate{2024, 2, 28} || calendar.value())) return false;
  const auto day = calendar.day_rect({2024, 2, first ? 28U : 29U});
  if (!day) return false;
  const Point point{day->origin.x + day->size.width * 0.5F, day->origin.y + day->size.height * 0.5F};
  phase = first ? "anchor" : "period";
  cx.test_context().dispatch_pointer_button(MouseButton::left, true, point);
  cx.test_context().dispatch_pointer_button(MouseButton::left, false, point);
  return true;
}

} // namespace studio_probe
