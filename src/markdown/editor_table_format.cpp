#include "editor_internal.hpp"
#include "editor_inline_scope_internal.hpp"
#include "editor_table_transfer_internal.hpp"

namespace cgpui::markdown {

bool Editor::State::change_table_format(TableRange range, std::string_view marker) {
  const auto area = detail::table_area(document, range);
  if (!area) return false;

  // Use the same toggle policy as linear multiline selections. Already
  // styled cells stay byte-identical unless all populated cells match.
  for (bool enable_only : {true, false}) {
    detail::TablePatch patch(document, *area);
    bool populated = false, changed = false;
    for (std::size_t i = 0; i < area->height; ++i) {
      const auto line = document.line(area->line(i));
      if (line.size() > detail::inline_line_limit) return false;
      const auto fields = detail::fields_in(line, *area);
      if (!fields) return false;
      const auto offset = patch.text.size();
      std::size_t cursor = 0;
      for (const auto [begin, end] : *fields) {
        if (begin == end) continue;
        populated = true;
        const auto body = line.substr(begin, end - begin);
        const auto edit = detail::change_emphasis(body, 0, body.size(), marker, enable_only);
        if (!edit) return false;
        if (edit->text == body) continue;
        // The row check protects the outer field edges. A new marker can
        // also absorb a combining mark or be consumed by a trailing ZWJ.
        if (!detail::valid_table_field(edit->text, {edit->left, edit->right})) return false;
        if (!patch.append(line.substr(cursor, begin - cursor)) || !patch.append(edit->text)) return false;
        changed = true;
        cursor = end;
      }
      if (!patch.append(line.substr(cursor)) || patch.text.size() - offset > detail::inline_line_limit ||
          !patch.finish_row(document, *area, i)) return false;
    }
    if (!populated) return false;
    if (!changed) continue;
    // Only paired ASCII markers changed. All rows still belong to this
    // table; keep header edits independent of its unselected body length.
    return commit(patch.begin, patch.end, patch.text, {patch.anchor, patch.head, range}, Splice::checked_table);
  }
  return false;
}

} // namespace cgpui::markdown
