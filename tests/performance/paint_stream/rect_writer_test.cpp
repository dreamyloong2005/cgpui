#include "rect_snapshot.hpp"
#include "rect_writer.hpp"

namespace {
using namespace cgpui;
using namespace lab::paint_stream;
constexpr auto unlimited = ~std::size_t{0};
constexpr Rect box{{2, 7}, {64, 31}};
constexpr auto radii = BorderRadii::corners(2, 3, 4, 5);
constexpr Color red{1, 0, 0, .375F}, green{0, 1, .25F, .875F};
constexpr auto bytes = 5 * sizeof(std::uint32_t) + 2 * sizeof(SolidRect) + 3 * sizeof(RoundedRectDraw);

constexpr auto paint = [](auto& list) {
  list.pop_clip();
  list.pop_metadata();
  list.fill_rect(box, red);
  for (int i = 0; i < 11; ++i) {
    list.push_metadata({.opacity = .875F, .transform = {.skew_x = .125F, .translate_y = 1}});
    list.push_clip(box);
  }
  list.stroke_rounded_rect(box, red, radii, -1); // No command and no budget charge.
  list.stroke_rounded_rect(box, green, radii, 1.25F);
  list.fill_rect({{2, 3}, {7, 9}}, green);
  list.push_clip({{600, 700}, {9, 8}});
  list.fill_stroked_rounded_rect(box, green, radii, red, -1);
  list.pop_clip();
  for (int i = 0; i < 11; ++i) {
    list.pop_metadata();
    list.pop_clip();
  }
  list.fill_stroked_rounded_rect(box, red, radii, green, 3);
};

bool same(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
         a.size.width == b.size.width && a.size.height == b.size.height;
}
bool same(Color a, Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
bool same_context(const auto& a, const auto& b) {
  return a.metadata == b.metadata && a.composition_stack == b.composition_stack &&
         a.clip_stack == b.clip_stack && a.clip_rect.has_value() == b.clip_rect.has_value() &&
         (!a.clip_rect || same(*a.clip_rect, *b.clip_rect));
}
bool same(const PaintCommand& a, const PaintCommand& b) {
  const auto& x = a.rounded_rect;
  const auto& y = b.rounded_rect;
  return a.kind == b.kind && same_context(a, b) && same_context(a.solid_rect, b.solid_rect) &&
         same(a.solid_rect.rect, b.solid_rect.rect) && same(a.solid_rect.color, b.solid_rect.color) &&
         same(x.rect, y.rect) && same(x.color, y.color) && x.fill_enabled == y.fill_enabled &&
         x.border_width == y.border_width && x.border_color.has_value() == y.border_color.has_value() &&
         (!x.border_color || same(*x.border_color, *y.border_color)) &&
         x.radius.top_left == y.radius.top_left && x.radius.top_right == y.radius.top_right &&
         x.radius.bottom_left == y.radius.bottom_left && x.radius.bottom_right == y.radius.bottom_right;
}

bool snapshot(std::optional<RectStream> stream, const PaintList& expected) {
  if (!stream || stream->inline_bytes() != bytes || stream->size() != 5) return false;
  constexpr auto cost = 5 * sizeof(PaintCommand);
  if (read_rect_commands(*stream, cost - 1)) return false;
  auto first = read_rect_commands(*stream, cost);
  if (!first || first->size() != 5 || !first->at(1).clip_stack.truncated) return false;
  first->at(1).clip_stack.clips.clear();
  first->at(2).composition_stack.entries.clear();
  first->at(4).solid_rect.color = {};
  const auto copy = read_rect_commands(*stream, unlimited);
  stream.reset();
  if (!copy || copy->size() != expected.commands().size()) return false;
  for (std::size_t i = 0; i < copy->size(); ++i)
    if (!same((*copy)[i], expected.commands()[i])) return false;
  return true;
}
} // namespace

int main() {
  const auto empty = RectWriter::record(0, [](auto&) {});
  if (!empty || empty->size() || empty->inline_bytes()) return 1;
  const auto commands = read_rect_commands(*empty, 0);
  if (!commands || !commands->empty()) return 1;
  PaintList expected;
  paint(expected);
  if (!snapshot(RectStream::pack(expected, bytes), expected)) return 2;
  for (const auto hint : {RectCounts{}, RectCounts{2, 3}, RectCounts{1, 1}, RectCounts{4, 0}})
    if (!snapshot(RectWriter::record(bytes, paint, hint), expected)) return 3;
  unsigned calls = 0;
  const auto once = [&](auto& list) { ++calls; paint(list); };
  if (RectWriter::record(bytes - 1, once) || calls != 1) return 4;
  if (RectWriter::record(bytes, once, {2, 4}) || RectWriter::record(unlimited, once, {1, unlimited}) ||
      RectWriter::record(unlimited, once, {unlimited, 1}) || calls != 1) return 5;
  try {
    (void)RectWriter::record(bytes, [](auto& w) { w.fill_rect(box, red); throw 42; });
    return 6;
  } catch (int value) {
    if (value != 42) return 7;
  }
  return snapshot(RectWriter::record(bytes, once), expected) && calls == 2 ? 0 : 8;
}
