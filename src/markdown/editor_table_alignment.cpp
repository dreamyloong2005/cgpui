#include "editor_internal.hpp"
#include "editor_table_transfer_internal.hpp"
#include "table_internal.hpp"

namespace cgpui::markdown {
namespace {

struct Delimiter {
  std::size_t begin;
  std::string_view text;
};

std::optional<Delimiter> delimiter_at_head(const Editor& editor) {
  const auto cell = editor.table_cell();
  if (!cell) return {};
  const auto& doc = editor.document();
  const auto table = detail::table_location(doc, editor.head());
  if (!table) return {};
  const auto row = table->first + 1;
  const auto line = doc.line(row);
  const auto field = detail::table_field(line, cell->column);
  if (!field) return {}; // The body may have more cells than the header.
  const auto [begin, end] = field->content(line);
  const auto marker = line.substr(begin, end - begin);
  if (!detail::alignment_cell(marker)) return {};
  return Delimiter{doc.line_start(row) + begin, marker};
}

} // namespace

std::optional<TableAlignment> Editor::table_alignment() const {
  const auto field = delimiter_at_head(*this);
  if (!field) return {};
  return detail::alignment_of(field->text);
}

bool Editor::set_table_alignment(TableAlignment alignment) {
  const auto field = delimiter_at_head(*this);
  if (!field || detail::alignment_of(field->text) == alignment) return false;
  const bool left = alignment == TableAlignment::left || alignment == TableAlignment::center;
  const bool right = alignment == TableAlignment::right || alignment == TableAlignment::center;
  if (!left && !right && alignment != TableAlignment::automatic) return false;

  const auto [begin, marker] = *field;
  const auto end = begin + marker.size();
  const auto prefix = marker.starts_with(':') ? 1U : 0U;
  const auto suffix = marker.ends_with(':') ? 1U : 0U;
  std::string replacement;
  replacement.reserve(marker.size() - prefix - suffix + left + right);
  if (left) replacement += ':';
  replacement += marker.substr(prefix, marker.size() - prefix - suffix);
  if (right) replacement += ':';

  const auto range = table_range();
  if (range && replacement.size() > marker.size() &&
      !detail::table_area(document(), *range, replacement.size() - marker.size())) return false;

  // A selection can span the delimiter in either direction. Keep an
  // interior endpoint on the same dash, even if a colon changes sides.
  const auto remap = [&](std::size_t pos) {
    if (pos <= begin) return pos;
    if (pos >= end) return pos - marker.size() + replacement.size();
    return pos - prefix + left;
  };
  return state_->commit(begin, end, replacement, {remap(anchor()), remap(head()), range});
}

} // namespace cgpui::markdown
