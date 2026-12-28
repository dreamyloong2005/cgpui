#pragma once

#include "text_dwrite_win32_internal.hpp"

namespace cgpui {

// Stack-bound on the shaping thread. Only matching families shadow system
// fonts. Use immutable files: the glyph rasterizer caches faces by path for
// the lifetime of the process. Do not retain layouts across a scope change.
class ScopedDWriteFontCollection {
 public:
  explicit ScopedDWriteFontCollection(IDWriteFontCollection& collection);
  ~ScopedDWriteFontCollection();
  ScopedDWriteFontCollection(const ScopedDWriteFontCollection&) = delete;
  ScopedDWriteFontCollection& operator=(const ScopedDWriteFontCollection&) = delete;

 private:
  ComPtr<IDWriteFontCollection> collection_;
  IDWriteFontCollection* previous_;
};

// MapCharacters must see the same collection and family as the base font.
struct DWriteFontSelection {
  ComPtr<IDWriteFontCollection> collection;
  std::wstring family;
  ComPtr<IDWriteFont> font;
};

[[nodiscard]] DWriteFontSelection dwrite_select_font(const FontDescriptor& descriptor);

} // namespace cgpui
