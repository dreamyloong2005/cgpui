#include "text_dwrite_collection_win32_internal.hpp"
#include "text_shape_cache_internal.hpp"

#include "cgpui/renderer/text/text_font_defaults.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"

#include <algorithm>

namespace cgpui {
namespace {
thread_local IDWriteFontCollection* local_collection = nullptr;

ComPtr<IDWriteFontCollection> system_collection() {
  ComPtr<IDWriteFontCollection> collection;
  auto* factory = dwrite_factory();
  if (!factory || FAILED(factory->GetSystemFontCollection(collection.GetAddressOf()))) return {};
  return collection;
}

ComPtr<IDWriteFont> match(IDWriteFontCollection* collection, const std::wstring& name,
                          std::uint16_t weight, FontStyle style) {
  UINT32 index = 0;
  BOOL exists = FALSE;
  ComPtr<IDWriteFontFamily> family;
  ComPtr<IDWriteFont> font;
  if (!collection || name.empty() ||
      FAILED(collection->FindFamilyName(name.c_str(), &index, &exists)) ||
      !exists || FAILED(collection->GetFontFamily(index, family.GetAddressOf())) ||
      FAILED(family->GetFirstMatchingFont(
          static_cast<DWRITE_FONT_WEIGHT>(std::clamp<int>(weight, 1, 999)),
          DWRITE_FONT_STRETCH_NORMAL,
          style == FontStyle::italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
          font.GetAddressOf()))) return {};
  return font;
}
} // namespace

ScopedDWriteFontCollection::ScopedDWriteFontCollection(IDWriteFontCollection& collection)
    : collection_(&collection), previous_(local_collection) {
  // Shape keys contain the requested family, not the resolved file. A
  // same-named face can change on both entry and exit, including nesting.
  clear_text_shape_cache();
  local_collection = collection_.Get();
}

ScopedDWriteFontCollection::~ScopedDWriteFontCollection() {
  local_collection = previous_;
  clear_text_shape_cache();
}

bool dwrite_has_local_collection() {
  return local_collection != nullptr;
}

bool native_font_family_installed(std::string_view family) {
  // Generic aliases may cache this answer for the lifetime of the process.
  return static_cast<bool>(match(system_collection().Get(), dwrite_wide(family),
                                 font_weight_normal, FontStyle::normal));
}

DWriteFontSelection dwrite_select_font(const FontDescriptor& descriptor) {
  DWriteFontSelection result;
  result.family = dwrite_wide(resolve_platform_font_family(descriptor.family));
  const auto find = [&](IDWriteFontCollection* collection) {
    return match(collection, result.family, descriptor.weight, descriptor.style);
  };
  if (local_collection) {
    result.font = find(local_collection);
    if (result.font) {
      result.collection = local_collection;
      return result;
    }
  }
  result.collection = system_collection();
  result.font = find(result.collection.Get());
  if (!result.font) {
    result.family = dwrite_wide(resolve_platform_font_family({}));
    result.font = find(result.collection.Get());
  }
  return result;
}
} // namespace cgpui
