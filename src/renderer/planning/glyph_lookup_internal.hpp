#pragma once

#include "cgpui/renderer/glyph_cache.hpp"

namespace cgpui {

// Public planning reports consume the trace. Persistent backend caches
// need atlas entries and uploads, not a record for every glyph ever drawn.
enum class GlyphLookupHistory { record, skip };

[[nodiscard]] const GlyphAtlasEntry* find_cached_glyph(
    const GlyphCache& cache, const GlyphAtlasKey& key);
[[nodiscard]] std::vector<TexturedGlyphQuad> build_textured_glyph_quads(
    const TextDraw& text, GlyphCache& cache, GlyphLookupHistory history);

} // namespace cgpui
