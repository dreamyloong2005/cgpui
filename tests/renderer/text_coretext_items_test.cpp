#include "text/text_coretext_items_internal.hpp"

#include <iostream>
#include <string_view>

namespace {
using namespace cgpui;
using detail::CoreTextItems;
using detail::CoreTextItem;
constexpr auto ltr = TextShapingDirection::left_to_right;
constexpr auto rtl = TextShapingDirection::right_to_left;

#define CHECK(...) do { if (!(__VA_ARGS__)) { \
  std::cerr << "Core Text items " << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; \
} } while (false)

bool directions() {
  CoreTextItem item;
  CoreTextItems empty(TextShapingRequest{});
  CHECK(!empty.next(item));
  CoreTextItems plain({.text = "a(😀)"});
  CHECK(plain.next(item) && !item.control && !item.direction);
  CHECK(item.units == std::vector<std::uint16_t>{'a', '(', 0xd83d, 0xde00, ')'});
  CHECK(item.offsets == std::vector<std::size_t>{0, 1, 2, 2, 6, 7});
  CHECK(!plain.next(item));

  CoreTextItems paragraph({.text = "א(1)"});
  CHECK(paragraph.next(item) && item.direction == rtl && !item.control);
  CHECK(item.offsets == std::vector<std::size_t>{0, 2, 3});
  CHECK(paragraph.next(item) && item.direction == ltr);
  CHECK(item.offsets == std::vector<std::size_t>{3, 4});
  CHECK(paragraph.next(item) && item.direction == rtl);
  CHECK(item.offsets == std::vector<std::size_t>{4, 5});
  CHECK(!paragraph.next(item));

  CoreTextItems base({.text = "(", .direction = rtl});
  CHECK(base.next(item) && item.direction == rtl && !base.next(item));
  constexpr std::string_view slice = "١)١";
  CoreTextItems standalone({.text = slice});
  for (auto direction : {ltr, rtl, ltr})
    CHECK(standalone.next(item) && item.direction == direction);
  CHECK(!standalone.next(item));
  for (auto direction : {ltr, rtl}) {
    CoreTextItems fixed({.text = slice, .direction = direction, .fixed_direction = true});
    CHECK(fixed.next(item) && item.direction == direction);
    CHECK(item.offsets == std::vector<std::size_t>{0, 2, 3, 5});
    CHECK(!fixed.next(item));
  }
  return true;
}

bool controls() {
  CoreTextItem item;
  CoreTextItems items({.text = "a\u202e😀(\u202c\t\r\nb"});
  CHECK(items.next(item) && !item.control && item.offsets.back() == 1);
  CHECK(items.next(item) && item.control && item.units.front() == 0x202e);
  CHECK(item.offsets == std::vector<std::size_t>{1, 4});
  CHECK(items.next(item) && !item.control && item.direction == rtl);
  CHECK(item.offsets == std::vector<std::size_t>{4, 4, 8, 9});
  CHECK(items.next(item) && item.control && item.units.front() == 0x202c);
  CHECK(item.offsets == std::vector<std::size_t>{9, 12});
  std::size_t pos = 12;
  for (char c : {'\t', '\r', '\n'}) {
    CHECK(items.next(item) && item.control && item.units.size() == 1 && item.units.front() == c);
    CHECK(item.offsets == std::vector<std::size_t>{pos, pos + 1});
    ++pos;
  }
  CHECK(items.next(item) && !item.control && item.direction == ltr);
  CHECK(item.offsets == std::vector<std::size_t>{15, 16} && !items.next(item));
  return true;
}

// Simulate only the input to the portable cluster projection. These are
// synthetic glyph IDs, not evidence about fonts or a native typesetter.
bool clusters() {
  TextShapingRequest request{.text = "😀(\u202c\t"};
  NativeShapeBuilder builder(request, TextShapingBackend::deterministic_fallback);
  const auto face = builder.add_face({.space_glyph_id = 7, .space_advance = 4});
  const auto fallback = builder.add_face({.face = {.face_index = 1}});
  std::vector<detail::CoreTextGlyph> glyphs{
      {face, {.glyph_id = 3, .cluster_start = 4, .advance = 3}},
      {fallback, {.glyph_id = 1, .cluster_start = 0, .advance = 7}},
      {fallback, {.glyph_id = 2, .cluster_start = 0}}};
  detail::append_core_text_clusters(builder, glyphs, 5);
  builder.add_glyph(face, {.cluster_start = 5, .cluster_end = 8});
  builder.add_glyph(face, {.cluster_start = 8, .cluster_end = 9});
  const auto run = builder.finish();
  CHECK(run.glyphs.size() == 5 && run.total_advance == 16 && run.missing_glyphs.empty());
  for (std::size_t i = 0; i < 2; ++i) {
    const auto& g = run.glyphs[i];
    CHECK(g.byte_offset == 0 && g.byte_length == 4 && g.glyph_id == i + 1);
    CHECK(g.font_fallback_face_index == fallback);
  }
  CHECK(run.glyphs[2].byte_offset == 4 && run.glyphs[2].byte_length == 1);
  CHECK(run.glyphs[3].byte_length == 3 && run.glyphs[3].advance == 0);
  CHECK(run.glyphs[4].advance == 6 && run.glyphs[4].glyph_id == 7);
  return true;
}
} // namespace

int main() {
  return directions() && controls() && clusters() ? 0 : 1;
}
