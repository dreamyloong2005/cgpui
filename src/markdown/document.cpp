#include "document_internal.hpp"
#include "cgpui/core/utf8.hpp"

#include <algorithm>

namespace cgpui::markdown {

namespace {
bool boundary(std::string_view bytes, std::size_t index) {
  return index == bytes.size() || (static_cast<unsigned char>(bytes[index]) & 0xc0) != 0x80;
}

struct TableEdit {
  std::size_t first_line;
  std::size_t rule_end; // Zero unless changing the rule's line ending.
  std::size_t remaining_bytes;
};

std::optional<TableEdit> table_edit(const Document& doc, const Block& block,
                                    std::size_t begin, std::size_t end) {
  if (block.kind != BlockKind::table || end > block.end) return {};
  const auto row = doc.line_at(begin);
  // A row whose predecessor is strictly after the header is in the
  // body. No second line-index search or rule scan on this common path.
  if (row && doc.line_start(row - 1) > block.begin)
    return TableEdit{row, 0, block.end - end};
  const auto start = doc.line_start(row);
  if (start == block.begin) return {};
  const auto edge = start + doc.line(row).size();
  if (begin < edge) return {};
  return TableEdit{row + 1, edge, block.end - end};
}

bool keeps_table(const Document& doc, TableEdit edit, std::size_t after) {
  const auto text = doc.source();
  if (edit.rule_end && edit.rule_end < text.size() &&
      text[edit.rule_end] != '\r' && text[edit.rule_end] != '\n')
    return false;
  // Use the new line index at the left seam: an inserted LF can join a
  // preceding CR. Stop strictly beyond the right seam: the boundary at
  // 'after' alone may be new. Beyond it the old line starts are stable,
  // and crossing the shifted table end would consume the following block.
  auto row = edit.first_line, cursor = doc.line_start(row);
  const auto table_end = after + edit.remaining_bytes;
  while (cursor <= after && cursor < table_end) {
    const auto next = detail::table_row_end(doc, row++);
    if (!next) return false;
    cursor = *next;
  }
  return cursor <= table_end;
}

void shift_suffix(std::span<Block> suffix, std::size_t end, std::size_t after) {
  if (after == end) return;
  for (auto& block : suffix) {
    block.begin = after + (block.begin - end);
    block.end = after + (block.end - end);
  }
}

} // namespace

std::string_view Document::source() const { return source_; }

bool Document::reset(std::string_view utf8) {
  if (!utf8::valid(utf8)) return false;
  source_.assign(utf8);
  starts_.clear();
  update_lines(0, 0, source_.size());
  blocks_.clear();
  for (std::size_t row = 0; line_start(row) < source_.size();) {
    auto block = detail::scan_block(*this, row, !blocks_.empty() && blocks_.back().kind == BlockKind::list);
    block.id = next_id_++;
    blocks_.push_back(block);
  }
  parsed_ = blocks_.size();
  return true;
}

bool Document::replace(std::size_t begin, std::size_t end, std::string_view utf8) {
  if (begin > end || end > source_.size() || !boundary(source_, begin) ||
      !boundary(source_, end) || !utf8::valid(utf8)) return false;
  // Narrow a multi-block replacement to the actual change. This is a byte
  // diff after validation; the concatenation is always complete UTF-8.
  while (begin < end && !utf8.empty() && source_[begin] == utf8.front()) {
    ++begin;
    utf8.remove_prefix(1);
  }
  while (begin < end && !utf8.empty() && source_[end - 1] == utf8.back()) {
    --end;
    utf8.remove_suffix(1);
  }
  if (begin == end && utf8.empty()) {
    parsed_ = 0;
    return true;
  }
  return splice(begin, end, utf8, false);
}

bool Document::splice(std::size_t begin, std::size_t end, std::string_view utf8, bool checked_table) {
  if (utf8.size() > source_.max_size() - (source_.size() - (end - begin))) return false;
  const auto upper = std::ranges::upper_bound(blocks_, begin, {}, &Block::begin);
  const auto count = static_cast<std::size_t>(upper - blocks_.begin());
  // Undo of a last-row deletion inserts at the start of the next block.
  const auto owner = !checked_table && count && blocks_[count - 1].begin == begin ? count - 1 : count;
  if (checked_table && (!owner || blocks_[owner - 1].kind != BlockKind::table || end > blocks_[owner - 1].end))
    return false;
  const auto edit = !checked_table && owner ? table_edit(*this, blocks_[owner - 1], begin, end) : std::nullopt;
  const auto after = begin + utf8.size();
  source_.replace(begin, end - begin, utf8);
  update_lines(begin, end, after);

  if (checked_table || (edit && keeps_table(*this, *edit, after))) {
    auto& table = blocks_[owner - 1];
    table.end = after + (table.end - end);
    table.id = next_id_++;
    parsed_ = 1;
    shift_suffix(std::span(blocks_).subspan(owner), end, after);
    return true;
  }

  // Restart before the containing block: deleting a marker can merge two
  // paragraphs, or a changed separator can promote the previous table header.
  const auto first = count >= 2 ? count - 2 : 0;
  auto tail = static_cast<std::size_t>(
      std::ranges::lower_bound(blocks_, end, {}, &Block::begin) - blocks_.begin());
  std::vector<Block> changed;
  auto cursor = blocks_.empty() ? 0 : blocks_[first].begin;
  auto row = line_at(cursor);
  bool follows_list = first && blocks_[first - 1].kind == BlockKind::list;
  while (cursor < source_.size()) {
    if (cursor >= after) {
      const auto old = end + (cursor - after);
      while (tail < blocks_.size() && blocks_[tail].begin < old) ++tail;
      // A deep item can turn back into a paragraph on removing its parent.
      if (tail < blocks_.size() && blocks_[tail].begin == old &&
          (follows_list == (tail && blocks_[tail - 1].kind == BlockKind::list) ||
           !detail::nested_item(*this, row))) break;
    }
    auto block = detail::scan_block(*this, row, follows_list);
    follows_list = block.kind == BlockKind::list;
    const auto index = first + changed.size();
    if (block.end <= begin && index < blocks_.size() && blocks_[index].begin == block.begin &&
        blocks_[index].end == block.end && blocks_[index].kind == block.kind)
      block.id = blocks_[index].id;
    else
      block.id = next_id_++;
    changed.push_back(block);
    cursor = block.end;
  }
  if (cursor == source_.size()) tail = blocks_.size();
  parsed_ = changed.size();

  // Avoid moving the suffix at all when a local edit preserves block count.
  const auto next = first + parsed_;
  if (next < tail) blocks_.erase(blocks_.begin() + next, blocks_.begin() + tail);
  if (next > tail) blocks_.insert(blocks_.begin() + tail, next - tail, Block{});
  std::ranges::copy(changed, blocks_.begin() + first);
  shift_suffix(std::span(blocks_).subspan(next), end, after);
  return true;
}

} // namespace cgpui::markdown
