#include "preview_internal.hpp"
#include "block_prefix_internal.hpp"
#include "heading_internal.hpp"
#include "table_internal.hpp"

#include "cgpui/markdown/inline.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::markdown::detail {
namespace {
using View = std::string_view;
using enum BlockKind;

std::size_t skip(View raw, std::size_t pos, View chars = " \t") {
  while (pos < raw.size() && chars.contains(raw[pos])) ++pos;
  return pos;
}

// Emit disjoint runs directly. Rebuilding overlapping rich-text spans
// would rescan all styles for every segment on long, dense lines.
struct Projection {
  View raw;
  const WorkbenchTheme& theme;
  Preview out;
  std::size_t right;
  bool label_only = false;

  void append(std::size_t begin, std::size_t end, RichTextAttributes style, View marker = {}) {
    const auto offset = out.text.size();
    if (marker.empty()) {
      if (begin >= end) return;
      out.text += raw.substr(begin, end - begin);
      if (!label_only)
        for (auto i = begin; i < end; ++i) out.bytes.push_back(i);
    } else {
      out.text += marker;
      if (!label_only) out.bytes.insert(out.bytes.end(), marker.size(), begin);
    }
    right = end;
    if (label_only && !style.font_weight && !style.font_style) return;
    if (!out.runs.empty() && out.runs.back().byte_end == offset && out.runs.back().attributes == style)
      out.runs.back().byte_end = out.text.size();
    else out.runs.push_back({offset, out.text.size(), style});
  }

  void content(std::size_t begin, std::size_t end, Color color) {
    const auto text = raw.substr(begin, end - begin);
    auto destination = View::npos;
    for (const auto& span : parse_inline(text)) {
      // Multiple styled spans can describe one alt label. Its destination
      // identifies the image within this line; never fetch it or bind a link.
      if ((span.link || span.image) && destination != span.url_begin) {
        destination = span.url_begin;
        const auto label = begin + span.label_begin;
        const auto opener = label - 1 - span.image;
        if (span.image) append(opener, label, {.foreground = theme.text_muted}, "[img] ");
        if (!label_only)
          out.destinations.push_back({opener, label, begin + span.url_begin, begin + span.url_end});
      }
      RichTextAttributes style{.foreground = span.bold || span.link ? theme.accent : color};
      if (span.code || span.image) style.background = theme.surface_alt;
      if (span.bold) style.font_weight = font_weight_bold;
      if (span.italic) style.font_style = FontStyle::italic;
      if (span.link) style.decorations = RichTextDecoration::underline;
      if (span.strike) style.decorations = style.decorations | RichTextDecoration::strikethrough;
      append(begin + span.begin, begin + span.end, style);
    }
  }

  void row(bool header, bool alignment) {
    out.rule = alignment;
    TableRow cells(raw);
    auto field = cells.next();
    while (field) {
      const auto begin = out.text.size();
      const auto [start, stop] = field->content(raw);
      right = start;
      if (alignment) append(start, stop, {.foreground = theme.text_muted}, "───");
      else if (start != stop) content(start, stop, header ? theme.accent : theme.text);
      // Keep the real right edge before the semantic separator replaces
      // it. For empty cells this is the middle of the source padding.
      const auto pipe = field->end;
      out.cells.push_back({begin, out.text.size(), right, pipe});
      field = cells.next();
      if (field) append(start == stop ? start : pipe, pipe + 1, {.foreground = theme.text_muted}, " │ ");
    }
  }

  void render(BlockKind kind, bool first, bool last, bool alignment) {
    if (kind == blank) return;
    auto begin = skip(raw, 0);
    const auto end = raw.find_last_not_of(" \t") + 1;
    if (kind == fence) {
      RichTextAttributes style{.foreground = theme.text, .background = theme.surface_alt};
      if (begin < end && begin <= 3 && (raw[begin] == '`' || raw[begin] == '~')) {
        const auto stop = skip(raw, begin, raw.substr(begin, 1));
        if (first) {
          append(begin, stop, {.foreground = theme.accent}, "</> ");
          append(skip(raw, stop), end, style);
          return;
        }
        // A last line can be literal content of an unclosed fence. Keep
        // its bytes visible even when it looks like a closing marker.
        if (last && stop == end && stop - begin >= 3) style.foreground = theme.text_muted;
      }
      out.code_background = true;
      append(0, raw.size(), style);
    } else if (kind == table) row(first, alignment);
    else if (kind == heading) {
      const auto title = heading_parts(raw);
      out.heading_level = static_cast<unsigned>(title.level);
      right = title.begin;
      if (title.end > title.begin) content(title.begin, title.end, theme.accent);
    } else if (kind == quote || kind == list) {
      const auto prefix = block_prefix(raw, kind);
      if (!prefix) return content(0, raw.size(), theme.text);
      while (begin < end && raw[begin] == '>') {
        append(begin, begin + 1, {.foreground = theme.accent}, "│ ");
        begin = skip(raw, begin + 1);
      }
      if (!prefix->list) {
        content(begin, raw.size(), theme.text_muted);
        right = raw.size();
        return;
      }
      append(prefix->indent, begin, {.foreground = theme.accent});
      const auto item = prefix->first_end;
      if (prefix->punctuation > begin) append(begin, item, {.foreground = theme.accent});
      else if (!prefix->task) append(begin, begin + 1, {.foreground = theme.accent}, "• ");
      if (prefix->task)
        append(item, item + 3, {.foreground = theme.accent}, raw[item + 1] == ' ' ? "☐ " : "☑ ");
      content(prefix->content, raw.size(), theme.text);
      // Enter after the last visible character must not detach a hidden
      // link destination, closing delimiter or an empty checkbox's padding.
      right = raw.size();
    } else content(0, raw.size(), theme.text);
  }
};
} // namespace

bool reordered(const TextMeasurement& line) {
  return std::ranges::any_of(line.bidi_runs, [](const auto& run) { return run.embedding_level != 0; });
}

TableLabel table_label(std::string_view trimmed, const WorkbenchTheme& theme) {
  // Offscreen columns need identical font runs, but no source or link maps.
  Projection line{trimmed, theme, {}, 0, true};
  line.content(0, trimmed.size(), theme.text);
  return {std::move(line.out.text), std::move(line.out.runs)};
}

Preview preview(std::string_view raw, BlockKind kind, bool first, bool last,
                const WorkbenchTheme& theme, bool alignment) {
  Projection line{raw, theme, {}, raw.size()};
  line.out.bytes.reserve(raw.size() + 1);
  line.render(kind, first, last, alignment);
  line.out.bytes.push_back(line.right);
  return std::move(line.out);
}

} // namespace cgpui::markdown::detail
