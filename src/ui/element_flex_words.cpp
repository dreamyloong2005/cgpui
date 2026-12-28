#include "element_flex_words_internal.hpp"
#include "element_flex_pre_internal.hpp"
#include "element_flex_text_breaks_internal.hpp"

#include "cgpui/ui/grid_text.hpp"
#include "cgpui/ui/paint.hpp"
#include "element_stack_box_internal.hpp"
#include "ui_paint_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::flex_detail {
namespace {

// A collapsed space at a soft wrap contributes to neither line.
struct WordLines {
  std::vector<std::string_view> lines;
  Size size{};
  float height;

  WordLines(const LabelElement& label, DpiScale scale, float limit) {
    const auto text = label.text();
    const auto m = measure_text(text, label.font(), label.font_size(), scale);
    height = m.line_metrics.line_height;
    std::size_t start = 0, end = 0;
    float line = 0, candidate = 0, word = 0;
    const auto commit = [&] {
      lines.push_back(text.substr(start, end-start));
      size.width = std::max(size.width, line);
      size.height += height;
    };
    const auto append = [&](std::size_t next) {
      if (next == end) return;
      const auto begin = end + (text[end] == ' ' ? 1 : 0);
      if (end > start && candidate > limit) {
        commit();
        start = begin;
        candidate = word;
      }
      line = candidate;
      word = 0;
      end = next;
    };
    ScriptBreaks breaks(m);
    for (const auto& c : m.grapheme_columns) {
      if (breaks.before(c)) append(c.byte_start);
      const auto cluster = text.substr(c.byte_start, c.byte_end-c.byte_start);
      if (cluster == " ") append(c.byte_start);
      // Match the renderer's addition order even at an exact fit.
      candidate += c.advance;
      if (cluster != " ") {
        word += c.advance;
        if (cluster == "-") append(c.byte_end);
      }
    }
    append(text.size());
    commit();
  }
};

Size lines_size(const AnonymousText& label, DpiScale scale, float limit) {
  return label.whitespace == GridWhiteSpace::pre ? preformatted_text(label, scale)
                                                : WordLines(label, scale, limit).size;
}
} // namespace

AnonymousText::AnonymousText(std::string raw, GridWhiteSpace mode, bool enabled)
    : LabelElement(mode == GridWhiteSpace::pre ? raw : grid_anonymous_text(raw)),
      source(std::move(raw)), whitespace(mode), css(enabled) {}

float AnonymousText::grid_min_content_width(DpiScale scale) const {
  const auto size = css ? lines_size(*this, scale, 0)
                        : wrap_text_measurement(measure_text(text(), font(), font_size(), scale), 0).logical_size;
  return resolve_stack_box(size, style(), {}).outer.width;
}

LayoutOutput AnonymousText::layout(LayoutInput input) const {
  if (!css) return LabelElement::layout(input);
  const float limit = stack_box_content_max_width(input.constraints.max_size.width, style());
  const auto box = resolve_stack_box(lines_size(*this, input.scale, limit), style(), input.constraints);
  set_layout_bounds({{}, box.outer});
  return {.size=box.outer};
}

void AnonymousText::paint(PaintList& list) const {
  if (!css) return LabelElement::paint(list);
  auto bounds = text_bounds();
  if (!bounds) return;
  if (whitespace == GridWhiteSpace::pre) return (void)preformatted_text(*this, list.scale(), &list);
  const WordLines lines(*this, list.scale(), bounds->size.width);
  // Keep the stretched box without stretching the single line of glyphs.
  if (lines.lines.size() == 1 && lines.size.width <= bounds->size.width)
    return LabelElement::paint(list);
  const auto& s = effective_style();
  const auto color = s.foreground_color.value_or(Color{.r=.82f, .g=.86f, .b=.92f, .a=1});
  list.push_metadata(paint_metadata_for_style(s));
  for (const auto& line : lines.lines) {
    // Shaping a line in isolation can change the terminal advances.
    const auto m = measure_text(line, font(), font_size(), list.scale());
    const float width = std::max(bounds->size.width, wrap_text_measurement(m, 0).logical_size.width);
    list.fill_text({bounds->origin, {width, lines.height}}, color, line, font(), font_size());
    bounds->origin.y += lines.height;
  }
  list.pop_metadata();
}

} // namespace cgpui::flex_detail
