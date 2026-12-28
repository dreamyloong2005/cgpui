#pragma once

#include "text_dwrite_win32_internal.hpp"

#include <span>

namespace cgpui {

namespace syriac {
enum class Join { none, right, dual, transparent };
[[nodiscard]] Join joining(wchar_t c);
[[nodiscard]] bool supplement(wchar_t c);
[[nodiscard]] bool positional(const FontFeature& feature);
} // namespace syriac

struct DWriteCluster {
  UINT32 text_start, text_end;
  UINT32 glyph_start, glyph_end;
  [[nodiscard]] bool join_placeholder(std::wstring_view text, UINT16 glyph,
                                      std::uint32_t space_glyph, float advance) const;
};

// Private to one face/script segment. An empty buffer means use the source as-is.
class DWriteJoinBuffer {
 public:
  DWriteJoinBuffer(std::wstring_view source, std::span<const FontFeature> features, bool rtl);
  [[nodiscard]] std::wstring_view text() const;
  [[nodiscard]] UINT32 original(UINT32 boundary) const;
  [[nodiscard]] bool inserted(UINT32 unit) const;
  [[nodiscard]] bool valid(std::span<const DWriteCluster> clusters, std::span<const float> advances,
                           std::span<const UINT16> glyphs) const;

 private:
  std::wstring text_;
  std::vector<UINT32> original_;
};

} // namespace cgpui
