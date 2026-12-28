#include "text_shaping_internal.hpp"

#if defined(_WIN32)
#include "text_dwrite_collection_win32_internal.hpp"
#include "text_dwrite_features_win32_internal.hpp"
#include "text_dwrite_joining_win32_internal.hpp"

#include <algorithm>
#include <map>
#endif

#include <utility>

namespace cgpui {
namespace {

TextShapeRun directwrite_failure(
    TextShapingRequest request,
    TextShapingFallbackReason reason) {
  request.backend.used = TextShapingBackend::deterministic_fallback;
  request.backend.fallback_reason = reason;
  return shape_text_with_deterministic_fallback(std::move(request));
}

#if defined(_WIN32)

// Clusters in logical (text) order from a DirectWrite cluster map.
std::vector<DWriteCluster> clusters_from_map(
    const std::vector<UINT16>& cluster_map,
    UINT32 glyph_count) {
  std::vector<DWriteCluster> clusters;
  for (UINT32 index = 0; index < cluster_map.size(); ++index) {
    if (!clusters.empty() && cluster_map[index] == clusters.back().glyph_start) {
      clusters.back().text_end = index + 1U;
      continue;
    }
    clusters.push_back({index, index + 1U, cluster_map[index], 0});
  }
  std::vector<UINT32> starts;
  for (const auto& cluster : clusters) starts.push_back(cluster.glyph_start);
  std::ranges::sort(starts);
  for (auto& cluster : clusters) {
    const auto next = std::ranges::upper_bound(starts, cluster.glyph_start);
    cluster.glyph_end = next == starts.end() ? glyph_count : *next;
  }
  return clusters;
}

struct Segment {
  const DWriteUtf16Text& text;
  std::uint32_t start = 0;
  std::uint32_t length = 0;
  const DWriteItem& item;
  const std::wstring& locale;
  float font_size = 16.0F;
  std::uint32_t space_glyph = 0;
};

bool shape_once(
    IDWriteTextAnalyzer* analyzer,
    IDWriteFontFace* face,
    const Segment& segment,
    const std::vector<FontFeature>& feature_list,
    NativeShapeBuilder& builder,
    std::size_t slot,
    const DWriteJoinBuffer* joined) {
  const WCHAR* text = joined ? joined->text().data() : segment.text.text.data() + segment.start;
  const auto length = joined ? static_cast<UINT32>(joined->text().size()) : segment.length;
  const BOOL rtl = (segment.item.bidi_level & 1U) != 0U;
  DWriteFeatures features(feature_list, {text, length}, rtl != FALSE,
                          std::wstring_view(segment.text.text).substr(0, segment.start));
  std::vector<UINT16> cluster_map(length);
  std::vector<DWRITE_SHAPING_TEXT_PROPERTIES> text_props(length);
  std::vector<UINT16> glyphs;
  std::vector<DWRITE_SHAPING_GLYPH_PROPERTIES> glyph_props;
  UINT32 capacity = length * 3U / 2U + 16U;
  UINT32 count = 0;
  HRESULT result = E_NOT_SUFFICIENT_BUFFER;
  for (int attempt = 0; attempt < 6 && result == E_NOT_SUFFICIENT_BUFFER; ++attempt) {
    glyphs.resize(capacity);
    glyph_props.resize(capacity);
    result = analyzer->GetGlyphs(text, length, face, FALSE, rtl,
        &segment.item.script, segment.locale.c_str(), nullptr, features.ranges(),
        features.lengths(), features.count(), capacity, cluster_map.data(),
        text_props.data(), glyphs.data(), glyph_props.data(), &count);
    capacity *= 2U;
  }
  if (FAILED(result)) return false;
  std::vector<FLOAT> advances(count);
  std::vector<DWRITE_GLYPH_OFFSET> offsets(count);
  if (FAILED(analyzer->GetGlyphPlacements(text, cluster_map.data(),
          text_props.data(), length, glyphs.data(), glyph_props.data(),
          count, face, segment.font_size, FALSE, rtl, &segment.item.script,
          segment.locale.c_str(), features.ranges(), features.lengths(),
          features.count(), advances.data(), offsets.data()))) {
    return false;
  }
  const auto clusters = clusters_from_map(cluster_map, count);
  if (joined && !joined->valid(clusters, advances, std::span(glyphs).first(count))) return false;
  const auto byte = [&](UINT32 index) {
    return segment.text.utf8_offsets[segment.start + (joined ? joined->original(index) : index)];
  };
  for (const auto& cluster : clusters) {
    if (joined && joined->inserted(cluster.text_start)) continue;
    const auto byte_start = byte(cluster.text_start);
    const auto byte_end = byte(cluster.text_end);
    // DirectWrite's RTL pen starts at the right edge and moves left.
    // Preserve the cluster's glyph order but express each origin relative
    // to our increasing pen. Merely negating advanceOffset puts a zero-
    // advance vowel one whole base advance too far to the right.
    float remaining = 0, consumed = 0;
    if (rtl) {
      for (auto i = cluster.glyph_start; i < cluster.glyph_end; ++i) remaining += advances[i];
    }
    for (UINT32 glyph = cluster.glyph_start; glyph < cluster.glyph_end; ++glyph) {
      // DirectWrite may shift a blank joining placeholder by the width
      // of a space. Keep its original cluster and anchor it at the pen.
      float offset_x = offsets[glyph].advanceOffset;
      if (offset_x != 0 && advances[glyph] == 0 &&
          cluster.join_placeholder({text, length}, glyphs[glyph], segment.space_glyph, advances[glyph]))
        offset_x = 0;
      remaining -= advances[glyph];
      builder.add_glyph(slot, NativeShapedGlyph{
          .glyph_id = glyphs[glyph],
          .cluster_start = byte_start,
          .cluster_end = byte_end,
          .advance = advances[glyph],
          .offset = {.x = rtl ? remaining - consumed - offset_x : offset_x,
                     .y = -offsets[glyph].ascenderOffset},
      });
      consumed += advances[glyph];
    }
  }
  return true;
}

bool shape_segment(
    IDWriteTextAnalyzer* analyzer,
    IDWriteFontFace* face,
    const Segment& segment,
    const std::vector<FontFeature>& features,
    NativeShapeBuilder& builder,
    std::size_t slot) {
  const std::wstring_view source(segment.text.text.data() + segment.start, segment.length);
  const DWriteJoinBuffer joined(source, features, (segment.item.bidi_level & 1U) != 0);
  if (!joined.text().empty() && shape_once(analyzer, face, segment, features, builder, slot, &joined))
    return true;
  return shape_once(analyzer, face, segment, features, builder, slot, nullptr);
}

#endif

} // namespace

TextShapeRun shape_text_with_directwrite(TextShapingRequest request) {
#if defined(_WIN32)
  IDWriteFactory2* factory = dwrite_factory();
  ComPtr<IDWriteTextAnalyzer> analyzer;
  if (factory == nullptr ||
      FAILED(factory->CreateTextAnalyzer(analyzer.GetAddressOf()))) {
    return directwrite_failure(std::move(request),
                               TextShapingFallbackReason::backend_unavailable);
  }
  const auto base = dwrite_select_font(request.font);
  const std::optional<DWriteUtf16Text> text = dwrite_utf16_from_utf8(request.text);
  std::optional<DWriteFace> primary;
  if (base.font) primary = dwrite_face_for_font(base.font.Get(), request.font_size);
  if (!text || !primary) {
    return directwrite_failure(std::move(request),
                               TextShapingFallbackReason::shaping_failed);
  }
  const std::wstring locale =
      request.language.empty() ? std::wstring(L"en-us") : dwrite_wide(request.language);
  NativeShapeBuilder builder(request, TextShapingBackend::directwrite);
  builder.add_face(primary->info);
  // Fonts stay referenced while their pointers key the face map.
  std::vector<ComPtr<IDWriteFont>> fonts;
  std::map<std::pair<IDWriteFont*, float>, std::optional<DWriteFace>> faces;
  for (const DWriteItem& item : dwrite_itemize(*text, locale, request)) {
    for (const DWriteFallbackSegment& piece :
         dwrite_map_fallback(text->text, locale, item, *base.collection.Get(),
                             base.family, base.font.Get())) {
      IDWriteFont* font = piece.font ? piece.font.Get() : base.font.Get();
      const float size = request.font_size * piece.scale;
      auto [entry, inserted] = faces.try_emplace({font, size});
      if (inserted) {
        fonts.emplace_back(font);
        entry->second = dwrite_face_for_font(font, size);
      }
      const DWriteFace& face = entry->second ? *entry->second : *primary;
      const std::size_t slot = builder.add_face(face.info);
      const Segment segment{*text, piece.start, piece.length, item, locale, size, face.info.space_glyph_id};
      if (!shape_segment(analyzer.Get(), face.face.Get(), segment,
              native_font_features(request.font, face.info.face.monospaced),
              builder, slot)) {
        return directwrite_failure(std::move(request),
                                   TextShapingFallbackReason::shaping_failed);
      }
    }
  }
  return builder.finish();
#else
  return directwrite_failure(std::move(request),
                             TextShapingFallbackReason::backend_unavailable);
#endif
}

} // namespace cgpui
