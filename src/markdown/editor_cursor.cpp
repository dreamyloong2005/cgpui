#include "editor_internal.hpp"
#include "line_window_internal.hpp"
#include "cgpui/ui/detail/text_grapheme.hpp"
#include "../core/text_breaks_internal.hpp"
#include "../core/text_direction_controls_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {
namespace {
using View = std::string_view;

// Unlike TextModel, Markdown attaches a skin tone to the preceding
// grapheme, unless that would hide an editable direction control.
bool modifier(View line, std::size_t at) {
  // U+1F3FB..U+1F3FF. Don't decode every four-byte scalar a second time.
  if (line.size() - at < 4) return false;
  const auto* p = line.data() + at;
  const auto last = static_cast<unsigned char>(p[3]);
  return p[0] == '\xf0' && p[1] == '\x9f' && p[2] == '\x8f' && last >= 0xbb && last <= 0xbf;
}

// U+1F1E6..U+1F1FF in a validated Markdown line. Caller checks all 12 bytes.
bool indicator(const char* bytes) {
  const auto last = static_cast<unsigned char>(bytes[3]);
  return bytes[0] == '\xf0' && bytes[1] == '\x9f' && bytes[2] == '\x87' && last >= 0xa6 && last <= 0xbf;
}

} // namespace

bool cursor_restart(View line, std::size_t at) {
  return ::cgpui::detail::can_restart_grapheme(line, at) && (!at || !modifier(line, at));
}

std::size_t next_cursor(View line, std::size_t at) {
  // From a known stop, a third adjacent RI proves that the first pair
  // has no trailing mark, skin tone or joiner. Never count backwards.
  if (at < line.size() && line[at] == '\xf0' && line.size() - at >= 12) {
    const auto* p = line.data() + at;
    if (indicator(p) && indicator(p + 4) && indicator(p + 8)) return at + 8;
  }
  const auto start = at;
  do {
    at = ::cgpui::detail::next_grapheme_boundary(line, at);
  } while (modifier(line, at) &&
           !::cgpui::detail::text_direction_control(::cgpui::detail::decode_codepoint(line, start).value));
  return at;
}

} // namespace cgpui::markdown::detail

namespace cgpui::markdown {
namespace {
bool ascii(char ch) { return static_cast<unsigned char>(ch) < 0x80; }
} // namespace

void Editor::State::index_line(std::size_t pos, int direction) {
  if (!boundaries.empty() && boundaries.front() <= pos && pos <= boundaries.back() &&
      (direction >= 0 || pos != boundaries.front()) && (direction <= 0 || pos != boundaries.back())) return;
  const auto row = document.line_at(pos);
  const auto base = document.line_start(row);
  detail::index_near(document.line(row), base, pos - base, boundaries, &checkpoints.for_line(revision, base));
}

std::size_t Editor::State::snap(std::size_t pos) {
  const auto source = document.source();
  if (!pos || pos == source.size()) return pos;
  if (::cgpui::detail::inside_crlf(source, pos)) return pos + 1;
  if ((ascii(source[pos - 1]) && ascii(source[pos])) || detail::cursor_restart(source, pos)) return pos;
  index_line(pos);
  return *std::ranges::lower_bound(boundaries, pos);
}

std::size_t Editor::State::step(int direction) {
  const auto source = document.source();
  const auto pos = selection.head;
  if (direction < 0) {
    if (!pos) return 0;
    if (::cgpui::detail::text_hard_break(source[pos - 1]))
      return pos - 1 - ::cgpui::detail::inside_crlf(source, pos - 1);
    if (ascii(source[pos - 1]) && (pos == 1 || ascii(source[pos - 2]))) return pos - 1;
    // The head is a known stop. A restart one scalar away proves the whole step.
    auto prev = pos - 1;
    while (prev && ::cgpui::detail::is_utf8_continuation(source[prev])) --prev;
    if (detail::cursor_restart(source, prev)) return prev;
  } else {
    if (pos == source.size()) return pos;
    if (::cgpui::detail::text_hard_break(source[pos]))
      return pos + 1 + ::cgpui::detail::inside_crlf(source, pos + 1);
    if (ascii(source[pos]) && (pos + 1 == source.size() || ascii(source[pos + 1]))) return pos + 1;
    const auto next = ::cgpui::detail::next_codepoint_boundary(source, pos);
    if (detail::cursor_restart(source, next)) return next;
  }
  index_line(pos, direction);
  const auto here = std::ranges::lower_bound(boundaries, pos);
  if (here == boundaries.end() || *here != pos) return pos;
  if (direction < 0 ? here == boundaries.begin() : here + 1 == boundaries.end()) return pos;
  return *(here + direction);
}

bool Editor::select(std::size_t anchor, std::size_t head) {
  if (std::max(anchor, head) > document().source().size() ||
      state_->snap(anchor) != anchor || (anchor != head && state_->snap(head) != head)) return false;
  state_->selection = {anchor, head};
  return true;
}

bool Editor::move(int direction, bool extend) {
  if (direction != -1 && direction != 1) return false;
  if (!extend && anchor() != head()) {
    const auto end = direction < 0 ? std::min(anchor(), head()) : std::max(anchor(), head());
    state_->selection = {end, end};
    return true;
  }
  const auto next = state_->step(direction);
  if (next == head()) return false;
  state_->selection = {extend ? anchor() : next, next};
  return true;
}

} // namespace cgpui::markdown
