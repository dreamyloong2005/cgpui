#include "text_shaping_internal.hpp"

#include "text_coretext_items_internal.hpp"
#include "text_coretext_macos_internal.hpp"

#include <utility>
#include <vector>

namespace cgpui {
namespace {

template <typename T>
struct Cf {
  T value = nullptr;
  explicit Cf(T held = nullptr) : value(held) {}
  ~Cf() { if (value != nullptr) CFRelease(value); }
  Cf(const Cf&) = delete;
  Cf& operator=(const Cf&) = delete;
  [[nodiscard]] T get() const { return value; }
};

TextShapeRun core_text_failure(TextShapingRequest request,
                               TextShapingFallbackReason reason) {
  request.backend.used = TextShapingBackend::deterministic_fallback;
  request.backend.fallback_reason = reason;
  return shape_text_with_deterministic_fallback(std::move(request));
}

CTLineRef create_line(const detail::CoreTextItem& item, CFDictionaryRef attributes) {
  Cf<CFStringRef> string(CFStringCreateWithCharactersNoCopy(
      nullptr, item.units.data(), static_cast<CFIndex>(item.units.size()), kCFAllocatorNull));
  if (!string.get()) return nullptr;
  Cf<CFAttributedStringRef> attributed(
      CFAttributedStringCreate(nullptr, string.get(), attributes));
  if (!attributed.get()) return nullptr;
  if (!item.direction) return CTLineCreateWithAttributedString(attributed.get());

  // A paragraph base direction alone would let Core Text resolve neutral
  // punctuation again. Force the already resolved parity of the entire item.
  const int level = *item.direction == TextShapingDirection::right_to_left ? 1 : 0;
  Cf<CFNumberRef> number(CFNumberCreate(nullptr, kCFNumberIntType, &level));
  if (!number.get()) return nullptr;
  const void* keys[]{kCTTypesetterOptionForcedEmbeddingLevel};
  const void* values[]{number.get()};
  Cf<CFDictionaryRef> options(CFDictionaryCreate(
      nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
  if (!options.get()) return nullptr;
  Cf<CTTypesetterRef> typesetter(
      CTTypesetterCreateWithAttributedStringAndOptions(attributed.get(), options.get()));
  if (!typesetter.get()) return nullptr;
  return CTTypesetterCreateLine(typesetter.get(), CFRangeMake(0, 0));
}

NativeShapedFace shaped_face(CTFontRef font, const FontDescriptor& requested) {
  NativeShapedFace face{.face = core_text_face_descriptor(font, requested),
                        .metrics = core_text_font_metrics(font)};
  const UniChar space = u' ';
  CGGlyph glyph = 0;
  if (CTFontGetGlyphsForCharacters(font, &space, &glyph, 1)) {
    CGSize advance{};
    CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, &glyph, &advance, 1);
    face.space_glyph_id = glyph;
    face.space_advance = static_cast<float>(advance.width);
  }
  return face;
}

// Reuse run buffers across font changes and directional boundaries.
struct RunBuffer {
  std::vector<CGGlyph> ids;
  std::vector<CGPoint> positions;
  std::vector<CGSize> advances;
  std::vector<CFIndex> indices;
  std::vector<detail::CoreTextGlyph> glyphs;

  bool collect(CTRunRef run, std::size_t slot, const detail::CoreTextItem& item) {
    const auto count = static_cast<std::size_t>(CTRunGetGlyphCount(run));
    if (!count) return true;
    ids.resize(count);
    positions.resize(count);
    advances.resize(count);
    indices.resize(count);
    const CFRange all = CFRangeMake(0, 0);
    CTRunGetGlyphs(run, all, ids.data());
    CTRunGetPositions(run, all, positions.data());
    CTRunGetAdvances(run, all, advances.data());
    CTRunGetStringIndices(run, all, indices.data());
    double pen = positions.front().x;
    for (std::size_t index = 0; index < count; ++index) {
      const auto unit = static_cast<std::size_t>(indices[index]);
      if (unit >= item.units.size()) return false;
      glyphs.push_back({
          .slot = slot,
          .glyph = {.glyph_id = ids[index],
                    .cluster_start = item.offsets[unit],
                    .advance = static_cast<float>(advances[index].width),
                    .offset = {.x = static_cast<float>(positions[index].x - pen),
                               .y = -static_cast<float>(positions[index].y)}}});
      pen += advances[index].width;
    }
    return true;
  }
};

}  // namespace

TextShapeRun shape_text_with_core_text(TextShapingRequest request) {
  Cf<CTFontRef> primary(core_text_primary_font(request.font, request.font_size));
  if (primary.get() == nullptr) {
    return core_text_failure(std::move(request),
                             TextShapingFallbackReason::backend_unavailable);
  }
  NativeShapeBuilder builder(request, TextShapingBackend::core_text);
  const auto first = builder.add_face(shaped_face(primary.get(), request.font));
  if (request.text.empty()) return builder.finish();
  const auto fail = [&] {
    return core_text_failure(std::move(request), TextShapingFallbackReason::shaping_failed);
  };

  Cf<CFStringRef> language(request.language.empty()
      ? nullptr
      : CFStringCreateWithBytes(nullptr,
                                reinterpret_cast<const UInt8*>(request.language.data()),
                                static_cast<CFIndex>(request.language.size()),
                                kCFStringEncodingUTF8, false));
  if (!request.language.empty() && !language.get()) return fail();
  const void* keys[]{kCTFontAttributeName, kCTLanguageAttributeName};
  const void* values[]{primary.get(), language.get()};
  Cf<CFDictionaryRef> attributes(CFDictionaryCreate(
      nullptr, keys, values, language.get() == nullptr ? 1 : 2,
      &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
  if (!attributes.get()) return fail();

  detail::CoreTextItems items(request);
  detail::CoreTextItem item;
  RunBuffer buffer;
  while (items.next(item)) {
    if (item.control) {
      builder.add_glyph(first, {.cluster_start = item.offsets.front(),
                                .cluster_end = item.offsets.back()});
      continue;
    }
    // Release the line before reusing its no-copy UTF-16 backing store.
    Cf<CTLineRef> line(create_line(item, attributes.get()));
    if (!line.get()) return fail();
    const auto runs = CTLineGetGlyphRuns(line.get());
    if (!runs) return fail();
    buffer.glyphs.clear();
    for (CFIndex i = 0; i < CFArrayGetCount(runs); ++i) {
      auto run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, i));
      const auto attrs = CTRunGetAttributes(run);
      auto font = attrs ? static_cast<CTFontRef>(CFDictionaryGetValue(attrs, kCTFontAttributeName))
                        : nullptr;
      const auto slot = !font || font == primary.get() ? first
          : builder.add_face(shaped_face(font, request.font));
      if (!buffer.collect(run, slot, item)) return fail();
    }
    detail::append_core_text_clusters(builder, buffer.glyphs, item.offsets.back());
  }
  return builder.finish();
}

}  // namespace cgpui
