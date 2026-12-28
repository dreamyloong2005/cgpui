#include "workspace_internal.hpp"
#include "line_window_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown {

std::optional<SourceWindow> Workspace::source_window() const {
  const auto& s = *state_;
  const auto& doc = s.editor.document();
  const auto line = doc.line_at(s.editor.head());
  if (line < s.top || line - s.top >= s.rows.size()) return {};
  const auto& row = s.rows[line - s.top];
  if (!row.literal) return {};
  return SourceWindow{row.slice, row.slice + row.raw.size(), doc.line(line).size()};
}

Workspace::State::Row Workspace::State::project_row(std::size_t line, Block block, Row* cached) {
  const auto& doc = editor.document();
  const auto at = doc.line_start(line);
  const auto raw = doc.line(line);
  const auto first = at == block.begin;
  const bool active_line = doc.line_at(editor.head()) == line;
  const auto head = active_line ? editor.head() - at : 0;
  const bool previous = active_line && visual.affinity(editor, rich) == TextCaretAffinity::upstream;
  if (cached && cached->keeps_window(head, selecting, editor.head() == last_head, previous)) {
    cached->offset = at + cached->slice;
    if (!active_line && !selecting) cached->pan = 0;
    return std::move(*cached);
  }

  ++projected;
  Row row;
  row.id = block.id;
  row.local = at - block.begin;
  auto* spans = active_line ? &projection_checkpoints.for_line(editor.revision(), at) : nullptr;
  row.prefer_previous = previous;
  const auto window = detail::line_window(raw, head, spans, previous);
  row.slice = window.begin;
  row.offset = at + window.begin;
  row.raw = raw.substr(window.begin, window.end - window.begin);
  row.more = window.end < raw.size();
  if (row.slice || row.more)
    row.direction = TextBidiWindow::resolve(raw, window.begin, window.end);
  const bool table = block.kind == BlockKind::table;
  // A rule is shared by all rows. Never parse a cut prefix as a rule
  // or pass an unbounded rule to TableLayout, even on a cold jump.
  row.literal = raw.size() > detail::line_budget ||
                (table && doc.line(doc.line_at(block.begin) + 1).size() > detail::line_budget);
  if (!row.literal) {
    const auto last = doc.line_start(line + 1) >= block.end;
    const bool alignment = table && line && doc.line_start(line - 1) == block.begin;
    // CodeFence resumes from a checkpoint, including skipped wide lines.
    const auto tokens = code.tokens(doc, block, line);
    row.preview = tokens.empty() ? detail::preview(raw, block.kind, first, last, theme, alignment)
                                 : detail::code_preview(raw, tokens, theme);
    if (!table && row.preview.text.size() > detail::line_budget) {
      row.literal = true;
      row.preview = {};
    } else if (row.preview.heading_level) {
      // The fixed 27 px pitch also has to fit selection and IME overlays.
      row.size = 20.0F - static_cast<float>(row.preview.heading_level);
    }
  }
  {
    const auto measured = row.measure(false, theme, scale);
    row.width[0] = measured.logical_size.width + 4;
    row.bidi.fill(detail::reordered(measured));
    // The panes share this exact slice. Only cache the two extremities
    // when the actual column layout fits even at its minimum paint width.
    if (row.literal && !row.raw.empty() && measured.bidi_runs.size() == 1 &&
        !measured.bidi_runs.front().embedding_level) {
      const auto layout = wrap_text_measurement(measured, row.width[0]);
      if (layout.lines.size() == 1 && layout.lines.front().byte_end == row.raw.size())
        row.literal_line = layout.lines.front().size;
    }
  }
  const auto same_font = [](const RichTextRun& run) {
    return !run.attributes.font_weight && !run.attributes.font_style;
  };
  if (row.literal || (row.size == 14 && row.preview.text == row.raw &&
                      (row.preview.shared_code || std::ranges::all_of(row.preview.runs, same_font))))
    row.width[1] = row.width[0];
  else if (row.preview.cells.empty()) {
    const auto line = row.measure(true, theme, scale);
    row.width[1] = line.logical_size.width + 4;
    row.bidi[1] = detail::reordered(line);
  }
  return row;
}

} // namespace cgpui::markdown
