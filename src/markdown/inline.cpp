#include "cgpui/markdown/inline.hpp"
#include "inline_delimiters_internal.hpp"

namespace cgpui::markdown {

std::vector<InlineSpan> parse_inline(std::string_view s) {
  if (s.empty()) return {};
  if (s.find_first_of("\\[`*_~") == std::string_view::npos) return {{.end = s.size()}};
  return detail::inline_spans(s, detail::inline_mates(s));
}

std::vector<InlineSpan> detail::inline_spans(std::string_view s, const std::vector<std::size_t>& mate) {
  constexpr auto none = std::string_view::npos;
  std::vector<InlineSpan> result;
  InlineSpan span;
  std::size_t bold = 0, italic = 0, strike = 0, label_end = none;
  auto flush = [&](std::size_t end) {
    span.end = end;
    if (span.begin < end) result.push_back(span);
  };
  for (std::size_t i = 0; i < s.size();) {
    const auto c = s[i];
    const bool image = c == '!' && i + 1 < s.size() && s[i + 1] == '[';
    if (i == label_end) {
      flush(i);
      span.begin = i = span.url_end + 1;
      span.link = span.image = false;
      span.label_begin = span.url_begin = span.url_end = 0;
    } else if (c == '\\' && detail::inline_escape(s, i)) {
      flush(i);
      span.begin = i + 1;
      i += 2;
    } else if ((image || c == '[') && mate[i + image] != none) {
      flush(i);
      label_end = mate[i + image];
      span.image = image;
      span.link = !image;
      span.url_begin = label_end + 2;
      span.url_end = mate[label_end + 1];
      span.label_begin = span.begin = i = i + image + 1;
    } else if (c == '`' && mate[i] != none) {
      flush(i);
      const auto n = detail::inline_run(s, i);
      span.begin = i + n;
      span.code = true;
      flush(mate[i]);
      span.code = false;
      span.begin = i = mate[i] + n;
    } else if ((c == '*' || c == '_' || c == '~') && mate[i] != none) {
      flush(i);
      const auto n = detail::inline_width(s, mate, i);
      auto update = [&](std::size_t& count) {
        if (i < mate[i]) ++count;
        else --count;
        return count != 0;
      };
      if (c == '~') span.strike = update(strike);
      else {
        if (n >= 2) span.bold = update(bold);
        if (n != 2) span.italic = update(italic);
      }
      i += n;
      span.begin = i;
    } else if (c == '`') i += detail::inline_run(s, i);
    else ++i;
  }
  flush(s.size());
  return result;
}
} // namespace cgpui::markdown
