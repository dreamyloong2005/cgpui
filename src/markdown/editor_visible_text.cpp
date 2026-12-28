#include "editor_visible_internal.hpp"
#include "inline_delimiters_internal.hpp"

#include <algorithm>

namespace cgpui::markdown::detail {

VisibleText::VisibleText(std::string_view body)
    : source(body), mates(inline_mates(body)), spans(inline_spans(body, mates)) {
  text.reserve(body.size());
  bytes.reserve(body.size());
  for (const auto& span : spans) {
    text.append(body.substr(span.begin, span.end - span.begin));
    for (auto i = span.begin; i < span.end; ++i) bytes.push_back(i);
  }
  // A joiner or combining mark can reach across a style boundary. Segment
  // after projection, never independently for the individual style runs.
  stops.push_back(0);
  // Regional indicators can pair differently before markup was stripped.
  // Coalesce a projected stop if its source affinity splits a raw grapheme;
  // otherwise select() would reject the arrow and trap the caret there.
  std::size_t raw = 0;
  auto boundary = [&](std::size_t at) {
    while (raw < at) raw = next_cursor(source, raw);
    return raw == at;
  };
  for (std::size_t at = 0; at < text.size();) {
    at = next_cursor(text, at);
    if (at == text.size() || (boundary(bytes[at - 1] + 1) && boundary(start(at))))
      stops.push_back(at);
  }
}

std::size_t VisibleText::display(std::size_t raw) const {
  return static_cast<std::size_t>(std::ranges::lower_bound(bytes, raw) - bytes.begin());
}

std::size_t VisibleText::start(std::size_t visible) const {
  const auto at = bytes[visible];
  // An escaped punctuation owns its hidden slash. A visible preceding
  // slash (e.g. in literal code) is a separate character.
  return at && source[at - 1] == '\\' && (!visible || bytes[visible - 1] != at - 1) ? at - 1 : at;
}

std::optional<LineWindow> VisibleText::adjacent(std::size_t visible, int direction) const {
  const auto it = direction < 0 ? std::ranges::lower_bound(stops, visible)
                                : std::ranges::upper_bound(stops, visible);
  if (it == stops.begin() || it == stops.end()) return {};
  return LineWindow{it[-1], *it};
}

std::optional<LineWindow> VisibleText::placeholder(std::size_t raw) const {
  // An intentional empty pair is visible up to the first insertion.
  // Reuse the same proof as the command that removes a placeholder.
  for (std::string_view marker : {"**", "__", "~~", "*", "_"}) {
    if (!source.substr(0, raw).ends_with(marker) || !source.substr(raw).starts_with(marker)) continue;
    if (toggle_placeholder(source, raw, marker))
      return LineWindow{display(raw - marker.size()), display(raw + marker.size())};
  }
  return {};
}

} // namespace cgpui::markdown::detail
