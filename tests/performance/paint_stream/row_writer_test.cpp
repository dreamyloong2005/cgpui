#include "row_writer.hpp"
#include "../../../src/ui/ui_paint_internal.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <tuple>
#include <variant>
#include <vector>

namespace {
using namespace cgpui;
using namespace lab::paint_stream;
using Draw = std::variant<SolidRect, TextDraw, ImageDraw>;

struct Recording final : RenderFrame {
  std::vector<Draw> draws;
  bool unexpected = false;
  void draw_rect(const SolidRect& r) override { draws.emplace_back(r); }
  void draw_text(const TextDraw& t) override { draws.emplace_back(t); }
  void draw_image(const ImageDraw& i) override { draws.emplace_back(i); }
  void clear(Color) override { unexpected = true; }
  Result<void> present() override { unexpected = true; return {}; }
  void draw_rounded_rect(const RoundedRectDraw&) override { unexpected = true; }
  void draw_effect(const EffectDraw&) override { unexpected = true; }
  void draw_box_shadow(const BoxShadowDraw&) override { unexpected = true; }
  void draw_backdrop_blur(const BackdropBlurDraw&) override { unexpected = true; }
  void draw_text_selection(const TextSelectionDraw&) override { unexpected = true; }
  void draw_text_caret(const TextCaretDraw&) override { unexpected = true; }
  void upload_image(const ImageAsset&) override { unexpected = true; }
  void invalidate_image(ImageAssetId) override { unexpected = true; }
};

bool same(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
         a.size.width == b.size.width && a.size.height == b.size.height;
}
bool same(Color a, Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
bool optional_same(const auto& a, const auto& b) {
  return a.has_value() == b.has_value() && (!a || same(*a, *b));
}
auto glyph(const TextGlyphPaint& g) {
  return std::tie(g.key, g.origin.x, g.origin.y, g.advance, g.device_origin.x, g.device_origin.y,
                  g.device_advance, g.device_baseline);
}
auto line(const TextWrapLine& l) {
  const auto& m = l.metrics;
  return std::tie(l.byte_start, l.byte_end, l.glyph_start, l.glyph_end, l.column_start, l.column_end,
                  l.bidi_run_start, l.bidi_run_end, l.break_kind, l.origin.x, l.origin.y,
                  l.size.width, l.size.height, m.ascent, m.descent, m.leading, m.line_height, m.baseline,
                  m.device_ascent, m.device_descent, m.device_leading,
                  m.device_line_height, m.device_baseline);
}
bool same(const SolidRect& a, const SolidRect& b) {
  return same(a.rect, b.rect) && same(a.color, b.color);
}
bool same(const TextDraw& a, const TextDraw& b) {
  return same(a.bounds, b.bounds) && same(a.color, b.color) && a.font == b.font &&
         a.content == b.content && a.byte_length == b.byte_length && a.font_size == b.font_size &&
         a.scale.value == b.scale.value && a.device_font_size == b.device_font_size &&
         std::ranges::equal(a.glyphs, b.glyphs, {}, glyph, glyph) &&
         std::ranges::equal(a.lines, b.lines, {}, line, line) &&
         a.rich_text_runs.empty() && b.rich_text_runs.empty() &&
         a.rich_text_inline_images.empty() && b.rich_text_inline_images.empty();
}
bool same(const ImageDraw& a, const ImageDraw& b) {
  const auto& x = a.asset;
  const auto& y = b.asset;
  return same(a.bounds, b.bounds) && x.id == y.id && x.logical_size.width == y.logical_size.width &&
         x.logical_size.height == y.logical_size.height && x.pixel_width == y.pixel_width &&
         x.pixel_height == y.pixel_height && x.stride == y.stride && x.format == y.format &&
         x.byte_size == y.byte_size && optional_same(a.source_rect, b.source_rect) &&
         optional_same(a.tint, b.tint) && a.sampling == b.sampling && a.scene == b.scene &&
         a.filter == b.filter && a.mesh == b.mesh && a.compute == b.compute &&
         a.native_pass == b.native_pass;
}
bool matches(const Draw& first, const Draw& second) {
  return std::visit([&]<class T>(const T& a) {
    const auto* b = std::get_if<T>(&second);
    return b && same(a, *b) && optional_same(a.clip_rect, b->clip_rect) &&
           a.clip_stack == b->clip_stack && a.composition_stack == b->composition_stack &&
           a.metadata == b->metadata;
  }, first);
}

constexpr auto bytes = 6 + 2 * (sizeof(SolidRect) + sizeof(TextDraw) + sizeof(ImageDraw));
void paint(auto& list) {
  constexpr Rect box{{4, 7}, {52, 12}};
  constexpr Color red{1, .25F, 0, .625F}, blue{0, .125F, 1, .875F};
  ImageAssetDescriptor image{.id = {7}, .logical_size = {12, 8}, .pixel_width = 24,
                             .pixel_height = 16, .stride = 96, .byte_size = 1536};
  auto text = measure_text("wrapped row: abc \xD7\x90\xD7\x91 123\nsecond line", {}, 14, {1.5F});
  list.pop_clip();
  list.pop_metadata();
  list.fill_rect(box, red);
  for (int i = 0; i < 10; ++i) {
    list.push_metadata({.opacity = .875F, .transform = {.skew_x = .125F, .translate_y = 1}});
    list.push_clip(box);
  }
  list.fill_measured_text(box, blue, text);
  text = {};
  list.draw_image(box, image, Rect{{1, 2}, {6, 4}}, red, ImageSamplingMode::nearest);
  list.push_clip({{600, 500}, {2, 2}});
  list.fill_rect(box, blue);
  list.pop_clip();
  for (int i = 0; i < 10; ++i) {
    list.pop_clip();
    list.pop_metadata();
  }
  image.id = {19};
  list.draw_image({{6, 8}, {12, 8}}, image);
  list.fill_measured_text(box, red, text);
}
} // namespace

int main() {
  const auto empty = RowWriter::record(0, [](auto&) {});
  if (!empty || empty->size() || empty->inline_bytes()) return 1;
  Recording reference;
  empty->replay(reference);
  if (reference.unexpected || !reference.draws.empty()) return 1;
  {
    PaintList list;
    paint(list);
    for (const auto& c : list.commands()) submit_paint_command_to_frame(reference, c, nullptr);
  }
  if (reference.unexpected || reference.draws.size() != 6) return 2;
  const auto* text = std::get_if<TextDraw>(&reference.draws[1]);
  if (!text || text->glyphs.empty() || text->lines.size() < 2 ||
      !text->clip_stack.truncated || !text->composition_stack.truncated) return 3;
  unsigned calls = 0;
  const auto once = [&](auto& writer) { ++calls; paint(writer); };
  constexpr auto unlimited = ~std::size_t{0};
  if (RowWriter::record(bytes, once, {2, 2, 3}) || RowWriter::record(unlimited, once, {unlimited, 1, 1}) ||
      RowWriter::record(unlimited, once, {1, unlimited, 1}) ||
      RowWriter::record(unlimited, once, {1, 1, unlimited}) || calls) return 4;
  if (RowWriter::record(bytes - 1, once) || calls != 1) return 5;
  // A mid-row rejection cannot publish a partial prefix or resume recording.
  if (RowWriter::record(1 + sizeof(SolidRect), once) || calls != 2) return 5;
  for (auto hint : {RowCounts{}, RowCounts{1, 1, 1}, RowCounts{2, 2, 2}}) {
    const auto stream = RowWriter::record(bytes, once, hint);
    if (!stream || stream->size() != 6 || stream->inline_bytes() != bytes) return 6;
    for (int i = 0; i < 2; ++i) {
      Recording actual;
      stream->replay(actual);
      if (actual.unexpected || !std::ranges::equal(reference.draws, actual.draws, matches)) return 7;
    }
  }
  return calls == 5 ? 0 : 8;
}
