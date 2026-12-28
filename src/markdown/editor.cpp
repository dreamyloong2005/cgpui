#include "editor_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown {

Editor::Editor() : state_(std::make_unique<State>()) {}
Editor::~Editor() = default;

const Document& Editor::document() const { return state_->document; }
std::uint64_t Editor::revision() const { return state_->revision; }
std::size_t Editor::anchor() const { return state_->selection.anchor; }
std::size_t Editor::head() const { return state_->selection.head; }
bool Editor::can_undo() const { return state_->applied != 0; }
bool Editor::can_redo() const { return state_->applied < state_->history.size(); }

std::size_t Editor::history_bytes() const {
  std::size_t bytes = 0;
  for (const auto& edit : state_->history) bytes += edit.removed.size() + edit.inserted.size();
  return bytes;
}

void Editor::State::source_changed() {
  ++revision;
  boundaries.clear();
}

bool Editor::reset(std::string_view utf8) {
  auto& s = *state_;
  if (!s.document.reset(utf8)) return false;
  s.selection = {};
  s.source_changed();
  s.history.clear();
  s.applied = 0;
  return true;
}

bool Editor::State::apply(const Edit& edit, bool inverse) {
  const auto end = edit.begin + (inverse ? edit.inserted : edit.removed).size();
  const auto& text = inverse ? edit.removed : edit.inserted;
  // Column edits and cell formatting verify the table before committing.
  // Their exact inverses preserve the same block and UTF-8 boundaries.
  if (edit.splice == Splice::checked_table) return document.splice(edit.begin, end, text, true);
  const bool carry = checkpoints.can_rebase(revision, document.source(), edit.begin, end);
  if (!document.replace(edit.begin, end, text)) return false;
  if (carry && checkpoints.can_rebase(revision, document.source(), edit.begin, edit.begin + text.size()))
    checkpoints.rebase(end - edit.begin, text.size());
  else
    checkpoints.keep_prefix(revision, edit.begin);
  return true;
}

bool Editor::State::commit(std::size_t begin, std::size_t end, std::string_view text,
                           Selection after, Splice splice) {
  auto removed = document.source().substr(begin, end - begin);
  if (removed == text) {
    selection = after;
    return true;
  }
  // The caller may replace a complete projected block to edit one word.
  // Trim only whole code points: each inverse splice must also be legal.
  const auto continuation = [](char c) { return (static_cast<unsigned char>(c) & 0xc0) == 0x80; };
  std::size_t prefix = 0;
  while (prefix < std::min(removed.size(), text.size()) && removed[prefix] == text[prefix]) ++prefix;
  while (prefix && prefix < removed.size() && continuation(removed[prefix])) --prefix;
  begin += prefix;
  removed.remove_prefix(prefix);
  text.remove_prefix(prefix);
  std::size_t suffix = 0;
  while (suffix < std::min(removed.size(), text.size()) &&
         removed[removed.size() - suffix - 1] == text[text.size() - suffix - 1]) ++suffix;
  while (suffix && continuation(removed[removed.size() - suffix])) --suffix;
  removed.remove_suffix(suffix);
  text.remove_suffix(suffix);
  // Copy borrowed input before mutating the document: it may itself be
  // selected from the current source. Failed validation preserves redo.
  Edit edit{begin, std::string(removed), std::string(text), selection, after, splice};
  if (!apply(edit, false)) return false;
  source_changed();
  // A splice can join two old units into one (CR + LF, base + mark, ZWJ).
  // Keep the edit's exact byte ranges for undo; snap only the new caret.
  const auto anchor = snap(after.anchor);
  selection = edit.after = {anchor, after.anchor == after.head ? anchor : snap(after.head), after.range};
  history.resize(applied);
  constexpr std::size_t limit = 256;
  if (history.size() == limit) history.erase(history.begin());
  history.push_back(std::move(edit));
  applied = history.size();
  return true;
}

bool Editor::replace(std::string_view text) {
  const auto start = std::min(anchor(), head());
  const auto pos = start + text.size();
  return state_->commit(start, std::max(anchor(), head()), text, {pos, pos});
}

bool Editor::backspace() {
  if (anchor() != head()) return replace({});
  if (!head()) return false;
  const auto from = state_->step(-1);
  return state_->commit(from, head(), {}, {from, from});
}

bool Editor::erase_forward() {
  if (anchor() != head()) return replace({});
  if (head() == document().source().size()) return false;
  return state_->commit(head(), state_->step(1), {}, {head(), head()});
}

bool Editor::undo() {
  if (!can_undo()) return false;
  auto& s = *state_;
  const auto& edit = s.history[s.applied - 1];
  if (!s.apply(edit, true)) return false;
  s.source_changed();
  s.selection = edit.before;
  --s.applied;
  return true;
}

bool Editor::redo() {
  if (!can_redo()) return false;
  auto& s = *state_;
  const auto& edit = s.history[s.applied];
  if (!s.apply(edit, false)) return false;
  s.source_changed();
  s.selection = edit.after;
  ++s.applied;
  return true;
}

} // namespace cgpui::markdown
