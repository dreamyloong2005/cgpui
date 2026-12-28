#include "cgpui/renderer/planning/glyph_geometry.hpp"
#include "cgpui/renderer/planning/text_geometry.hpp"

#include <array>
#include <iostream>
#include <iterator>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
constexpr Color base{0.2F, 0.3F, 0.4F, 0.8F}, red{1, 0, 0, 0.25F}, blue{0, 0, 1, 0.5F};

auto rgba(Color c) { return std::array{c.r, c.g, c.b, c.a}; }

bool same(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
         a.size.width == b.size.width && a.size.height == b.size.height;
}

bool verify(bool native) {
  TextDraw text{.color = base, .content = "A猫ABA"};
  text.byte_length = text.content.size();
  CHECK(text.byte_length == 7);
  // Reverse byte order, two glyphs in one UTF-8 cluster and three instances
  // of A. The repeated glyphs share an atlas entry, not a foreground.
  struct Cell { std::size_t offset, length; unsigned slot; };
  constexpr Cell cells[]{{6, 1, 0}, {5, 1, 2}, {4, 1, 0}, {1, 3, 1}, {1, 3, 1}, {0, 1, 0}};
  GlyphCache cache;
  for (const auto [offset, length, slot] : cells) {
    // Seed both placement paths. No installed font or display is required.
    GlyphAtlasKey key;
    if (native) {
      key.shaping_backend = TextShapingBackend::native;
      key.glyph_id = slot + 1;
    } else {
      key.text = text.content.substr(offset, length);
      key.byte_length = length;
      key.raster_advance = 8;
    }
    cache.store({.key = key, .atlas_bounds = {{slot * 8.0F, 16}, {7, 12}}});
    key.glyph_index = text.glyphs.size();
    key.byte_offset = offset;
    key.byte_length = length;
    text.glyphs.push_back({.key = key, .device_origin = {8.0F * static_cast<float>(key.glyph_index), 10},
                           .device_advance = 8});
  }

  const auto plain = build_textured_glyph_quads(text, cache);
  CHECK(plain.size() == text.glyphs.size() && cache.entries().size() == 3);
  const auto original = build_text_vertices(plain);
  CHECK(original.size() == plain.size() * text_vertices_per_quad);
  for (const auto& quad : plain) CHECK(rgba(quad.color) == rgba(base));
  using Colors = std::array<Color, std::size(cells)>;
  const auto check = [&](Colors expected) {
    const auto before = cache.lookup_count();
    const auto quads = build_textured_glyph_quads(text, cache);
    CHECK(quads.size() == plain.size() && cache.lookup_count() == before + plain.size());
    CHECK(cache.entries().size() == 3 && cache.upload_records().empty() && !cache.rasterization_error());
    const auto vertices = build_text_vertices(quads);
    CHECK(vertices.size() == quads.size() * text_vertices_per_quad);
    for (std::size_t i = 0; i < quads.size(); ++i) {
      const auto& q = quads[i];
      CHECK(q.key == text.glyphs[i].key && q.page_index == plain[i].page_index);
      CHECK(cache.lookups()[before + i].hit && cache.lookups()[before + i].key == cache.lookups()[i].key);
      CHECK(same(q.device_bounds, plain[i].device_bounds) && same(q.atlas_bounds, plain[i].atlas_bounds));
      CHECK(same(q.atlas_uv_bounds, plain[i].atlas_uv_bounds) && rgba(q.color) == rgba(expected[i]));
      for (std::size_t j = 0; j < text_vertices_per_quad; ++j) {
        const auto k = i * text_vertices_per_quad + j;
        CHECK(vertices[k].color == rgba(expected[i]) && vertices[k].atlas_uv == original[k].atlas_uv &&
              vertices[k].position == original[k].position);
      }
    }
    return true;
  };
  text.rich_text_runs = {{0, 1, {.foreground = blue}}, {1, 4, {.foreground = red}},
                         {5, 6, {.background = red}}, {6, 7, {.foreground = red}}};
  CHECK(check({red, base, base, red, red, blue}));
  text.rich_text_runs = {{1, 5, {.foreground = blue}}, {5, 6, {.foreground = red}}};
  CHECK(check({base, red, blue, blue, blue, base}));

  // Invalid input invalidates the entire run list, including a valid prefix.
  const RichTextRun first{0, 1, {.foreground = red}}, last{6, 7, {.foreground = blue}};
  for (const auto& invalid : std::vector<std::vector<RichTextRun>>{
           {last, first}, {first, {0, 4, {.foreground = blue}}},
           {first, {4, 4, {.foreground = blue}}}, {first, {5, 4, {.foreground = blue}}},
           {first, {2, 4, {.foreground = blue}}}, {first, {1, 3, {.foreground = blue}}},
           {first, {6, 8, {.foreground = blue}}}}) {
    text.rich_text_runs = invalid;
    CHECK(check({base, base, base, base, base, base}));
  }
  return true;
}
} // namespace

int main() { return verify(false) && verify(true) ? 0 : 1; }
