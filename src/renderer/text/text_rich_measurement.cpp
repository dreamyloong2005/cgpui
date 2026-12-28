#include "cgpui/renderer/text/text_rich_text.hpp"

#include "text_measurement_internal.hpp"
#include "text_bidi_shaping_internal.hpp"
#include "text_rich_joining_internal.hpp"

#include <optional>
#include <utility>

namespace cgpui {
namespace {

struct FaceStyle {
  std::uint16_t weight;
  FontStyle style;
  bool operator==(const FaceStyle&) const = default;
};

FaceStyle effective(const FontDescriptor& base, const RichTextAttributes& attrs) {
  return {attrs.font_weight.value_or(base.weight), attrs.font_style.value_or(base.style)};
}

} // namespace

TextMeasurement measure_rich_text(std::string_view text, std::span<const RichTextRun> runs,
                                  FontDescriptor font, float font_size, DpiScale scale) {
  const auto plain = [&] { return measure_text(text, std::move(font), font_size, scale); };
  const FaceStyle normal{font.weight, font.style};
  std::size_t end = 0;
  bool styled = false;
  for (const auto& run : runs) {
    if (run.byte_start >= run.byte_end) continue;
    if (run.byte_start < end) return plain(); // Not a normalized run list.
    end = run.byte_end;
    if (run.byte_start < text.size() && effective(font, run.attributes) != normal) styled = true;
  }
  if (!styled) return plain();
  const auto backend = select_text_shaping_backend();
  if (backend.used == TextShapingBackend::deterministic_fallback) return plain();

  // Color changes do not interrupt shaping. Same-script cursive boundaries
  // borrow native context and can advance past an indivisible cluster.
  // A boundary inside a UTF-8 scalar, combining sequence or ZWJ cluster
  // takes effect only at the next grapheme. Keep emoji modifiers attached.
  auto columns = segment_text_graphemes(text);
  auto run = runs.begin();
  const auto style_at = [&](std::size_t at) {
    while (run != runs.end() && (run->byte_start >= run->byte_end || run->byte_end <= at)) ++run;
    return run != runs.end() && run->byte_start <= at ? effective(font, run->attributes) : normal;
  };
  TextShapingRequest request{.text = text, .font = font, .font_size = font_size, .scale = scale,
                             .backend = backend};
  // A fully styled label normally needs just one shape. A tab is an
  // exception: use paragraph stops even if every glyph is bold. Otherwise
  // merely appending a plain suffix could move the already shaped prefix.
  const bool has_tabs = text.contains('\t');
  std::optional<NativeShapeBuilder> builder;
  auto style = style_at(0);
  std::size_t begin = 0;
  const auto styled_face = [&] {
    auto face = font;
    face.weight = style.weight;
    face.style = style.style;
    return face;
  };
  const auto finish = [&](TextShapeRun&& run) {
    assign_text_grapheme_columns(run, columns);
    return measure_shaped_text(std::move(run), std::move(columns));
  };
  const auto spans = detail::bidi_shape_spans({text, request.direction}, columns);
  auto span = spans.begin();
  while (begin < columns.size()) {
    while (span != spans.end() && span->byte_end <= columns[begin].byte_start) ++span;
    std::optional<TextShapingDirection> direction;
    if (span != spans.end()) direction = span->direction;
    auto stop = begin + 1;
    for (; stop < columns.size(); ++stop) {
      const auto at = columns[stop].byte_start;
      if (span != spans.end() && at >= span->byte_end) break;
      if (style == style_at(at)) continue;
      const auto cp = text_shaping_decode_utf8(text, at, nullptr);
      if (cp < 0x1F3FB || cp > 0x1F3FF) break;
    }
    if (!builder && !has_tabs && stop == columns.size()) {
      auto full = shape_text(text, styled_face(), font_size, scale);
      full.font = std::move(font);
      return finish(std::move(full));
    }
    if (!builder) builder.emplace(request, backend.used);
    const auto after = detail::append_rich_piece(*builder, request, styled_face(), columns, begin, stop, direction);
    if (!after) return plain();
    begin = *after;
    if (begin < columns.size()) style = style_at(columns[begin].byte_start);
  }
  if (!builder) return plain();
  float tab_stop = 0;
  if (has_tabs) {
    const auto tab = shape_text("\t", font, font_size, scale);
    if (tab.used_backend != backend.used) return plain();
    tab_stop = tab.total_advance;
  }
  return finish(builder->finish(tab_stop));
}

} // namespace cgpui
