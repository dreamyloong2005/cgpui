#include "grid_css_serialize_internal.hpp"
#include "grid_track_sections_internal.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>

namespace cgpui::grid_css {
std::string number(float value) {
  if (value == 0) return "0";
  char buffer[64];
  const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed);
  // CSSOM: keep the shortest fixed representation unless it needs
  // rounding. Always requesting six places exposes float noise (100.2).
  const auto point = std::find(buffer, result.ptr, '.');
  if (result.ptr - point <= 7) return std::string(buffer, result.ptr);
  auto end = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed, 6).ptr;
  while (end[-1] == '0') --end;
  if (end[-1] == '.') --end;
  if (end == buffer + 2 && buffer[0] == '-' && buffer[1] == '0') return "0";
  return std::string(buffer, end);
}

namespace {
std::string percent(float value, float offset) {
  auto result = number(value) + "%";
  if (offset == 0 && value >= 0) return result;
  return "calc(" + result + (offset < 0 ? " - " : " + ") + number(std::abs(offset)) + "px)";
}

std::string breadth(GridTrack::Kind kind, float value, float offset, const GridCalculation& calculation) {
  using K = GridTrack::Kind;
  switch (kind) {
    case K::fraction: return number(value) + "fr";
    case K::pixels: return number(value) + "px";
    case K::percentage: return calculation ? calculation.css() : percent(value, offset);
    case K::min_content: return "min-content";
    case K::max_content: return "max-content";
    case K::fit_content: return "fit-content(" + number(value) + "px)";
    case K::fit_percent: return "fit-content(" + (calculation ? calculation.css() : percent(value, offset)) + ")";
    default: return "auto";
  }
}

std::string count(GridTrack::Repeat mode, int n) {
  if (mode == GridTrack::Repeat::fill) return "auto-fill";
  if (mode == GridTrack::Repeat::fit) return "auto-fit";
  return std::to_string(n);
}

void append(std::string& out, const std::string& token) {
  if (!out.empty()) out += " ";
  out += token;
}

} // namespace

std::string pattern_text(const GridRepeat& group, int copies) {
  if (grid_detail::ordinary_track(group)) return size_text(group.tracks.front());
  std::string content;
  for (std::size_t i = 0; i < std::max(group.names.size(), group.tracks.size()); ++i) {
    if (i < group.names.size() && (!group.names[i].empty() || group.tracks.empty()))
      append(content, line_names_text(group.names[i]));
    if (i < group.tracks.size()) append(content, size_text(group.tracks[i]));
  }
  return "repeat(" + count(group.mode, copies) + ", " + content + ")";
}

std::string line_names_text(std::span<const std::string> names) {
  // An escaped identifier can itself end in '[' or whitespace. Insert
  // separators by list position, never by inspecting the escaped bytes.
  std::string text = "[";
  for (std::size_t i = 0; i < names.size(); ++i) {
    if (i) text += ' ';
    text += escape(names[i]);
  }
  text += ']';
  return text;
}

std::string escape(std::string_view text, bool quoted) {
  std::string out;
  if (quoted) out += '"';
  for (std::size_t i = 0; i < text.size(); ++i) {
    const unsigned char c = text[i];
    if (!c) {
      out += "\uFFFD"; // CSSOM: serialize an identifier / serialize a string.
      continue;
    }
    const bool digit = c >= '0' && c <= '9';
    if (c < 32 || c == 127 ||
        (!quoted && digit && (!i || (i == 1 && text[0] == '-')))) {
      char buffer[4];
      const auto result = std::to_chars(buffer, buffer + sizeof(buffer), c, 16);
      out += '\\';
      out.append(buffer, result.ptr);
      out += ' ';
      continue;
    }
    const bool simple = digit || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        c >= 128 || c == '_' || (c == '-' && text.size() > 1);
    if (quoted ? c == '\\' || c == '"' : !simple) out += '\\';
    out += text[i];
  }
  if (quoted) out += '"';
  return out;
}

std::string size_text(GridTrack t) {
  auto text = t.kind == GridTrack::Kind::minmax
      ? "minmax(" + breadth(t.minimum, t.lower, t.lower_offset, t.lower_calculation) + ", " +
            breadth(t.maximum, t.value, t.offset, t.calculation) + ")"
      : breadth(t.kind, t.value, t.offset, t.calculation);
  if (t.repetitions != 1 || t.repeat_mode != GridTrack::Repeat::fixed)
    return "repeat(" + count(t.repeat_mode, t.repetitions) + ", " + text + ")";
  return text;
}

} // namespace cgpui::grid_css
