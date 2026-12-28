#include "workspace_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::markdown {

void Workspace::State::place() {
  caret.reset();
  if (!visual.matches(editor, rich)) visual = {};
  draft.reset();
  const auto head = editor.document().line_at(editor.head());
  if (head < top || head >= top + rows.size()) return;
  const auto index = head - top;
  auto& row = rows[index];
  if (rich && !row.cells.empty()) return place_table(index);
  auto& pan = row.literal ? row.pan : scroll[rich];
  if (row.literal) scroll = {};
  const auto previous = pan;
  pan = 0;
  // Composition belongs to the active input, not the cached projection.
  draft_bounds = line_rect(index, rich);
  const auto pos = row.display(editor.head(), rich);
  if (preedit) {
    make_draft(row, row.text(rich), row.display(editor.anchor(), rich), pos);
    draft_bounds.size.width = std::max(draft_bounds.size.width, draft->width() + 4);
    caret = draft->caret_rect(draft_bounds.origin);
  } else if (row.literal_line && (!pos || pos == row.raw.size())) {
    auto origin = draft_bounds.origin;
    if (pos) origin.x += row.literal_line->width;
    caret = Rect{origin, {1, row.literal_line->height}};
  } else {
    const auto line = row.measure(rich, theme, scale);
    caret = line_caret(draft_bounds, line, pos, visual.affinity(editor, rich));
  }
  const auto& pane = panes[rich];
  const auto limit = pane.origin.x + pane.size.width - inset;
  const auto min_pan = std::max(0.0F, caret->origin.x - limit + 4);
  const auto max_pan = std::max(min_pan, caret->origin.x - pane.origin.x - inset);
  pan = selecting ? previous : std::clamp(previous, min_pan, max_pan);
  caret->origin.x -= pan;
  draft_bounds.origin.x -= pan;
}

void Workspace::paint(PaintList& list, const WorkbenchTheme& t) const {
  auto& s = *state_;
  if (!s.ready) return;
  if (s.search->open) s.search->paint(list, t);
  const auto active = s.editor.document().line_at(s.editor.head());
  for (const bool rich : {false, true}) {
    const auto pane = s.panes[rich];
    const bool focus = s.focused && rich == s.rich;
    list.fill_stroked_rounded_rect(pane, t.surface, BorderRadii::all(8),
                                    focus ? t.accent : t.border, 1);
    list.push_clip({{pane.origin.x + 4, pane.origin.y + 4},
                    {pane.size.width - 8, pane.size.height - 8}});
    for (std::size_t i = 0; i < s.rows.size(); ++i) {
      const auto& row = s.rows[i];
      const auto rect = s.line_rect(i, rich);
      const bool current = i + s.top == active;
      const auto size = rich ? row.size : 14.0F;
      const auto text = row.text(rich);
      // Keep code backgrounds behind selections and out of the shared
      // foreground runs so the source pane keeps its ordinary surface.
      if (row.literal) {
        const auto y = rect.origin.y + 2;
        if (row.slice) list.fill_rect({{pane.origin.x + 5, y}, {3, 15}}, t.accent);
        if (row.more) list.fill_rect({{pane.origin.x + pane.size.width - 11, y}, {3, 15}}, t.accent);
      }
      if (rich && row.preview.code_background && !text.empty())
        list.fill_rect({rect.origin, {row.width[rich] - 4, size + 4}}, t.surface_alt);
      if (current && focus) {
        auto tint = t.accent;
        tint.a = 0.06F;
        list.fill_rect({{pane.origin.x, rect.origin.y - 3}, {pane.size.width, State::pitch}}, tint);
        if (s.preedit && s.draft && (!rich || row.cells.empty())) {
          s.draft->paint(list, s.draft_bounds, t.text);
          continue;
        }
      }
      if (rich && !row.cells.empty()) {
        s.paint_table(list, t, i, focus, current);
        continue;
      }
      const auto a = row.display(s.editor.anchor(), rich);
      const auto b = row.display(s.editor.head(), rich);
      const auto ink = focus ? t.selection : t.selection_inactive;
      // Never feed a contextual slice to the standalone text cache. Use
      // the same local columns for the highlight and the glyphs.
      std::optional<TextMeasurement> window;
      if (row.direction) window = row.measure(rich, t, s.scale);
      const auto* measured = window ? &*window : nullptr;
      if (const auto range = s.editor.table_range(); range && ((!rich && !row.cells.empty()) || row.literal))
        s.paint_source_range(list, i, *range, ink, rich, measured);
      else if (row.literal_line && !std::min(a, b) && std::max(a, b) == text.size()) {
        const auto width = (rect.origin.x + row.literal_line->width) - rect.origin.x;
        list.fill_text_selection({rect.origin, {std::abs(width), size + 4}}, ink, {0, text.size(), false}, size);
      } else s.paint_selection(list, rect, text, size, a, b, ink, row.runs(rich), measured);
      if (!text.empty()) {
        if (window) list.fill_measured_text(rect, t.text, std::move(*window));
        else if ((rich && !row.literal) || row.preview.shared_code)
          list.fill_rich_text(rect, t.text, text, row.runs(rich), {}, t.font, size);
        else list.fill_text(rect, t.text, text, t.font, size);
      }
      if (current && focus && s.caret) list.fill_text_caret(*s.caret, t.accent, b, size);
    }
    list.pop_clip();
    const auto total = static_cast<float>(s.editor.document().line_count());
    if (s.rows.size() < total) {
      const auto track = pane.size.height - 16;
      const auto thumb = std::max(16.0F, track * s.rows.size() / total);
      const auto y = (track - thumb) * s.top / (total - s.rows.size());
      list.fill_rounded_rect({{pane.origin.x + pane.size.width - 7, pane.origin.y + 8 + y},
                              {3, thumb}}, t.text_disabled, BorderRadii::all(1.5F));
    }
  }
}

} // namespace cgpui::markdown
