#include "preview_internal.hpp"

#include <numeric>

namespace cgpui::markdown::detail {
namespace {
Color ink(CodeToken token, const WorkbenchTheme& theme) {
  if (theme.high_contrast) return theme.text;
  switch (token) {
    case CodeToken::keyword: return theme.accent;
    case CodeToken::comment: return theme.text_muted;
    case CodeToken::literal: return theme.dark ? rgb(140, 211, 171) : rgb(24, 107, 72);
    case CodeToken::number: return theme.dark ? rgb(244, 185, 128) : rgb(151, 70, 22);
  }
  return theme.text;
}
} // namespace

Preview code_preview(std::string_view raw, std::span<const CodeSpan> tokens, const WorkbenchTheme& theme) {
  Preview out;
  out.shared_code = true;
  out.code_background = true;
  out.text = raw;
  out.bytes.resize(raw.size() + 1);
  std::iota(out.bytes.begin(), out.bytes.end(), std::size_t{});
  std::size_t start = 0;
  const auto append = [&](std::size_t end, Color color) {
    if (start == end) return;
    const RichTextAttributes style{.foreground = color};
    if (!out.runs.empty() && out.runs.back().attributes == style)
      out.runs.back().byte_end = end;
    else out.runs.push_back({start, end, style});
    start = end;
  };
  for (const auto& token : tokens) {
    append(token.begin, theme.text);
    append(token.end, ink(token.token, theme));
  }
  append(raw.size(), theme.text);
  return out;
}

} // namespace cgpui::markdown::detail
