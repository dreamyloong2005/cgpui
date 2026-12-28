#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace cgpui::markdown {

struct InlineSpan {
  std::size_t begin = 0;
  std::size_t end = 0;
  bool bold = false;
  bool italic = false;
  bool code = false;
  bool strike = false;
  bool image = false;
  bool link = false;
  std::size_t url_begin = 0;
  std::size_t url_end = 0;
  // For a link or image, [label_begin, url_begin - 2) includes all
  // formatting inside the brackets, even if this is only one styled run.
  std::size_t label_begin = 0;
  bool operator==(const InlineSpan&) const = default;
};

// Half-open byte ranges relative to this unmodified UTF-8 line or paragraph.
// Supports *, **, ***, their underscore equivalents, ~~, paired backtick
// runs, shared bold/italic edges (e.g. **a *b***), escaped ASCII
// punctuation and non-nested links/images with nonempty
// labels and balanced, whitespace-free destinations. Unmatched delimiters
// stay visible. HTML is text; a URL range is inert, not permission to load.
[[nodiscard]] std::vector<InlineSpan> parse_inline(std::string_view source);

} // namespace cgpui::markdown
