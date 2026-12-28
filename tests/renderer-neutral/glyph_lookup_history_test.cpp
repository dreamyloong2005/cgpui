#include "cgpui/renderer/planning/glyph_geometry.hpp"
#include "../../src/renderer/planning/glyph_lookup_internal.hpp"

#include <iostream>

namespace {
using namespace cgpui;

bool same(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
         a.size.width == b.size.width && a.size.height == b.size.height;
}

bool repeated_draws() {
  GlyphCache planning, frames;
  // Keep a prior user request alive. Skipping a trace must not clear it.
  GlyphAtlasKey prior{.text = "A record that does not fit in a short string"};
  if (frames.lookup(prior).hit) return false;
  const auto* previous = frames.lookups().data();
  TextDraw draw{.content = "ABA"};
  for (unsigned i = 0; i < 3; ++i) {
    GlyphAtlasKey key{.font_family = "CGPUI repeat draw control", .font_size = 12,
                      .scale = 1, .device_font_size = 12, .byte_offset = i, .byte_length = 1,
                      .text = draw.content.substr(i, 1), .raster_advance = 8};
    draw.glyphs.push_back({.key = key, .device_origin = {8.0F * i, 12}, .device_advance = 8});
  }
  const auto expected = build_textured_glyph_quads(draw, planning);
  if (expected.size() != 3 || planning.lookup_count() != 3 ||
      planning.lookups()[0].hit || planning.lookups()[1].hit || !planning.lookups()[2].hit) return false;
  for (unsigned i = 0; i < 1200; ++i) {
    const auto actual = build_textured_glyph_quads(draw, frames, GlyphLookupHistory::skip);
    if (frames.lookup_count() != 1 || frames.lookups().data() != previous || frames.lookups()[0].key != prior ||
        frames.entries().size() != 2 || frames.upload_records().size() != 2 || frames.rasterization_error() ||
        actual.size() != expected.size()) return false;
    for (unsigned j = 0; j < actual.size(); ++j) {
      const auto& a = actual[j];
      const auto& b = expected[j];
      if (a.key != b.key || a.page_index != b.page_index || !same(a.device_bounds, b.device_bounds) ||
          !same(a.atlas_bounds, b.atlas_bounds) || !same(a.atlas_uv_bounds, b.atlas_uv_bounds)) return false;
    }
  }
  // Returning to the public API still records all hit keys in draw order.
  const auto again = build_textured_glyph_quads(draw, frames);
  if (again.size() != 3 || frames.lookup_count() != 4) return false;
  for (unsigned i = 0; i < 3; ++i)
    if (!frames.lookups()[i + 1].hit || frames.lookups()[i + 1].key != planning.lookups()[i].key) return false;
  return frames.upload_records().size() == 2;
}
} // namespace

int main() {
  if (repeated_draws()) return 0;
  std::cerr << "Native glyph reuse changed geometry, upload history or public lookup tracing\n";
  return 1;
}
