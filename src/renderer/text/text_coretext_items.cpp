#include "text_coretext_items_internal.hpp"

#include <algorithm>

namespace cgpui::detail {

CoreTextItems::CoreTextItems(const TextShapingRequest& request) : text_(request.text) {
  // Do not re-run N0 on a styled piece or a window lacking its brackets.
  if (request.fixed_direction) spans_.push_back({text_.size(), request.direction});
  else spans_ = bidi_shape_spans({text_, request.direction});
}

bool CoreTextItems::next(CoreTextItem& item) {
  if (byte_ == text_.size()) return false;
  item.units.clear();
  item.offsets.clear();
  item.direction.reset();
  auto end = text_.size();
  if (!spans_.empty()) {
    if (byte_ == spans_[span_].byte_end) ++span_;
    end = spans_[span_].byte_end;
    item.direction = spans_[span_].direction;
  }
  while (byte_ < end) {
    std::size_t length;
    auto cp = text_shaping_decode_utf8(text_, byte_, &length);
    // A forced typesetter can omit bidi controls. Preserve their exact
    // bytes, and let the shared builder place tabs from the paragraph pen.
    const bool control = native_text_control(cp);
    if (control && !item.units.empty()) break;
    item.control = control;
    if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) cp = 0xfffd;
    if (cp >= 0x10000) {
      cp -= 0x10000;
      item.offsets.push_back(byte_);
      item.units.push_back(static_cast<std::uint16_t>(0xd800 + (cp >> 10)));
      cp = 0xdc00 + (cp & 0x3ff);
    }
    item.offsets.push_back(byte_);
    item.units.push_back(static_cast<std::uint16_t>(cp));
    byte_ += length;
    if (control) break;
  }
  item.offsets.push_back(byte_);
  return true;
}

void append_core_text_clusters(NativeShapeBuilder& builder,
                               std::vector<CoreTextGlyph>& glyphs, std::size_t byte_end) {
  // CTRuns arrive in visual order. Keep glyph order within a cluster and
  // find the next distinct start once per cluster, not once per glyph.
  std::ranges::stable_sort(glyphs, {}, [](const CoreTextGlyph& g) {
    return g.glyph.cluster_start;
  });
  for (std::size_t i = 0; i < glyphs.size();) {
    auto next = i + 1;
    while (next < glyphs.size() &&
           glyphs[next].glyph.cluster_start == glyphs[i].glyph.cluster_start) ++next;
    const auto end = next == glyphs.size() ? byte_end : glyphs[next].glyph.cluster_start;
    for (; i < next; ++i) {
      glyphs[i].glyph.cluster_end = end;
      builder.add_glyph(glyphs[i].slot, glyphs[i].glyph);
    }
  }
}

} // namespace cgpui::detail
