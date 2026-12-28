#include "text_dwrite_joining_win32_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui {
namespace syriac {

bool supplement(wchar_t c) { return c >= 0x0860 && c <= 0x086a; }

// Joining_Type for the Syriac ranges in Unicode 17 ArabicShaping.txt.
Join joining(wchar_t c) {
  if (c == 0x070f || c == 0x0711 || (c >= 0x0730 && c <= 0x074a)) return Join::transparent;
  if (c == 0x200d) return Join::dual;
  if (supplement(c)) {
    if (c == 0x0861 || c == 0x0866) return Join::none;
    return c == 0x0867 || c >= 0x0869 ? Join::right : Join::dual;
  }
  if ((c < 0x0710 || c > 0x072f) && (c < 0x074d || c > 0x074f)) return Join::none;
  if (c == 0x0710 || (c >= 0x0715 && c <= 0x0719) || c == 0x071e || c == 0x0728 ||
      c == 0x072a || c == 0x072c || c == 0x072f || c == 0x074d) return Join::right;
  return Join::dual;
}
} // namespace syriac

bool DWriteCluster::join_placeholder(std::wstring_view text, UINT16 glyph,
                                     std::uint32_t space_glyph, float advance) const {
  if (!glyph || glyph != space_glyph || advance != 0 || text_start >= text.size() ||
      text_end != text_start + 1 || glyph_end <= glyph_start || glyph_end - glyph_start != 1) return false;
  return text[text_start] == L'\u200c' || text[text_start] == L'\u200d';
}

DWriteJoinBuffer::DWriteJoinBuffer(std::wstring_view source, std::span<const FontFeature> features, bool rtl) {
  using namespace syriac;
  constexpr auto limit = std::numeric_limits<UINT16>::max();
  if (!rtl || source.size() < 3 || source.size() >= limit || !std::ranges::any_of(source, supplement) ||
      std::ranges::any_of(features, positional)) return;

  // DirectWrite may already have applied init/fina to an ordinary letter
  // before a requested medi can match it. Supply joining context only at
  // the conflicting edge, never between two ordinary letters or before a mark.
  struct Boundary {
    UINT32 index;
    bool block_successor;
  };
  std::vector<Boundary> boundaries;
  std::size_t length = source.size();
  wchar_t left = 0, middle = 0;
  UINT32 at = 0;
  for (UINT32 i = 0; i < source.size(); ++i) {
    const auto right = source[i];
    if (joining(right) == Join::transparent) continue;
    if (joining(middle) == Join::dual && !supplement(middle) && middle != 0x200d &&
        joining(left) == Join::dual && joining(right) != Join::none &&
        supplement(left) != supplement(right)) {
      boundaries.push_back({supplement(left) ? at : i, false});
      ++length;
    } else if (middle == 0x0710 && !supplement(left) && joining(left) != Join::none &&
               supplement(right) && joining(right) != Join::none) {
      // Alaph is right-joining. DirectWrite must see a following letter
      // to avoid a word-final substitution, but a lone ZWJ would also
      // (incorrectly) connect the Supplement letter back to Alaph.
      boundaries.push_back({i, true});
      length += 2;
    }
    left = middle;
    middle = right;
    at = i;
  }
  if (boundaries.empty() || length >= limit) return;
  text_.reserve(length);
  original_.reserve(length + 1);
  auto next = boundaries.begin();
  for (UINT32 i = 0; i < source.size(); ++i) {
    if (next != boundaries.end() && next->index == i) {
      text_ += L'\u200d';
      original_.push_back(i);
      if (next->block_successor) {
        text_ += L'\u200c';
        original_.push_back(i);
      }
      ++next;
    }
    text_ += source[i];
    original_.push_back(i);
  }
  original_.push_back(static_cast<UINT32>(source.size()));
}

std::wstring_view DWriteJoinBuffer::text() const { return text_; }
UINT32 DWriteJoinBuffer::original(UINT32 boundary) const { return original_[boundary]; }

bool DWriteJoinBuffer::inserted(UINT32 unit) const {
  // Compare UTF-16 indices, not UTF-8 offsets (surrogates can share one).
  return original_[unit] == original_[unit + 1];
}

bool DWriteJoinBuffer::valid(std::span<const DWriteCluster> clusters, std::span<const float> advances,
                             std::span<const UINT16> glyphs) const {
  if (text_.empty() || advances.size() != glyphs.size()) return false;
  std::vector<unsigned char> seen(glyphs.size());
  UINT32 position = 0;
  // Check the complete result before committing any glyph to the builder.
  for (const auto& c : clusters) {
    if (c.text_start != position || c.text_start >= c.text_end || c.text_end > text_.size() ||
        c.glyph_start >= c.glyph_end || c.glyph_end > glyphs.size()) return false;
    for (auto j = c.glyph_start; j < c.glyph_end; ++j) {
      if (seen[j] || !glyphs[j] || !std::isfinite(advances[j])) return false;
      seen[j] = 1;
    }
    for (; position < c.text_end; ++position) {
      if (inserted(position) && (c.text_end - c.text_start != 1 || c.glyph_end - c.glyph_start != 1 ||
                                 advances[c.glyph_start] != 0)) return false;
    }
  }
  return position == text_.size() && std::ranges::all_of(seen, [](auto n) { return n != 0; });
}

} // namespace cgpui
