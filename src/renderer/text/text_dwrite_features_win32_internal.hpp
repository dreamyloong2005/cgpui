#pragma once

#include "text_dwrite_win32_internal.hpp"

#include <array>
#include <span>

namespace cgpui {

// The analyzer borrows the same UTF-16 ranges for substitution and placement.
// Range pointers refer into this instance; no moves after construction.
class DWriteFeatures {
 public:
  DWriteFeatures(std::span<const FontFeature> features, std::wstring_view text, bool rtl,
                 std::wstring_view prefix = {});
  DWriteFeatures(const DWriteFeatures&) = delete;
  DWriteFeatures& operator=(const DWriteFeatures&) = delete;
  [[nodiscard]] const DWRITE_TYPOGRAPHIC_FEATURES** ranges();
  [[nodiscard]] const UINT32* lengths() const;
  [[nodiscard]] UINT32 count() const;

 private:
  std::vector<DWRITE_FONT_FEATURE> values_;
  DWRITE_TYPOGRAPHIC_FEATURES plain_{};
  const DWRITE_TYPOGRAPHIC_FEATURES* single_ = nullptr;
  UINT32 length_ = 0;
  std::array<DWRITE_TYPOGRAPHIC_FEATURES, 5> forms_{};
  std::vector<const DWRITE_TYPOGRAPHIC_FEATURES*> ranges_;
  std::vector<UINT32> lengths_;
};

} // namespace cgpui
