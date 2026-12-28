#include "text/text_dwrite_features_win32_internal.hpp"

#include <iostream>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

// Positions below are UTF-16 units. A dot means caller features only.
bool expect(std::wstring_view word, std::string_view expected, bool rtl = true) {
  constexpr FontFeature caller[]{font_feature("kern", 0)};
  DWriteFeatures plan(caller, word, rtl);
  CHECK(expected.size() == word.size() && plan.count() > 0);
  std::size_t at = 0;
  for (UINT32 i = 0; i < plan.count(); ++i) {
    const auto& item = *plan.ranges()[i];
    CHECK(plan.lengths()[i] && item.featureCount >= 1);
    CHECK(item.features[0].nameTag == DWRITE_FONT_FEATURE_TAG_KERNING && !item.features[0].parameter);
    for (UINT32 j = 0; j < plan.lengths()[i]; ++j) {
      CHECK(at < expected.size());
      const auto form = expected[at++];
      if (form == '.') {
        CHECK(item.featureCount == 1);
        continue;
      }
      const auto wanted = form == 'i' ? DWRITE_MAKE_OPENTYPE_TAG('i','n','i','t') :
          form == 'm' ? DWRITE_MAKE_OPENTYPE_TAG('m','e','d','i') :
          form == '2' ? DWRITE_MAKE_OPENTYPE_TAG('m','e','d','2') :
          form == 'a' ? DWRITE_MAKE_OPENTYPE_TAG('f','i','n','2') : DWRITE_MAKE_OPENTYPE_TAG('f','i','n','a');
      CHECK(item.featureCount == 2 && item.features[1].nameTag == wanted && item.features[1].parameter == 1);
    }
  }
  CHECK(at == expected.size());
  return true;
}

bool ranges() {
  DWriteFeatures system({}, L"\u0712\u0712", true);
  CHECK(!system.count() && !system.ranges() && !system.lengths());
  CHECK(expect(L"\u0712\u0712\u0712", "..."));
  CHECK(expect(L"\u0860\u0860\u0860", "...", false));
  CHECK(expect(L"\u0860\u0860\u0860", "imf"));
  CHECK(expect(L"\u0712\u070f\u0860\u0732\u0741\u0712", "i.m..f"));
  CHECK(expect(L"\u0860\u200c\u0860", "..."));
  CHECK(expect(L"\u0860\u200d\u0860", "i.f"));
  DWriteFeatures split({}, L"\u0860\u0712", true, L"\u200d");
  CHECK(split.count() == 2 && *split.lengths() == 1);
  CHECK(split.ranges()[0]->features[0].nameTag == DWRITE_MAKE_OPENTYPE_TAG('m','e','d','i'));
  CHECK(expect(L"\u0860\u0710\u0860", "i2."));
  CHECK(expect(L"\u0710\u0710", ".a"));
  CHECK(expect(L"\u0710\u0710", "..", false));
  CHECK(expect(L"\u0710\u0710\u0712", "..."));
  CHECK(expect(L"\u0710\u0732\u0710\u0741\u0710", "....a"));
  CHECK(expect(L"\u0710\u200c\u0710", "..."));
  CHECK(expect(L"\u0867\u0732\u0710\u200c", "..a."));
  CHECK(expect(L"\u0867\u0710\u0860", "..."));
  CHECK(expect(L"\u0860\u0710\u0710", "i2a"));
  CHECK(expect(L"\u0715\u0710", "..")); // Native fin3, not fin2.
  CHECK(expect(L"\u200d\u0710\u0860", ".2."));
  DWriteFeatures leading({}, L"\u0710", true, L"\u200d\u0732");
  CHECK(leading.count() == 1 && leading.ranges()[0]->features[0].nameTag ==
        DWRITE_MAKE_OPENTYPE_TAG('f','i','n','a'));
  for (const auto* prefix : {L"\u200d\u200c\u0732", L"\u0712\u0732", L"\u200d\n\u0732"})
    CHECK(!DWriteFeatures({}, L"\u0710", true, prefix).count());
  constexpr FontFeature no_second[]{font_feature("fin2", 0)};
  DWriteFeatures no_override(no_second, L"\u0710\u0710", true);
  CHECK(no_override.count() == 1 && *no_override.lengths() == 2 &&
        no_override.ranges()[0]->featureCount == 1 && !no_override.ranges()[0]->features[0].parameter);
  CHECK(expect(L"\U0001f44b\u0860\u0710", "..if"));
  for (wchar_t c = 0x0860; c <= 0x086a; ++c) {
    const wchar_t word[]{0x0860, c, 0x0860, 0};
    CHECK(expect(word, c == 0x0861 || c == 0x0866 ? "..." :
                       c == 0x0867 || c >= 0x0869 ? "if." : "imf"));
  }
  constexpr FontFeature manual[]{font_feature("medi", 0)};
  DWriteFeatures explicit_rule(manual, L"\u0860\u0860\u0860", true);
  CHECK(explicit_rule.count() == 1 && *explicit_rule.lengths() == 3);
  CHECK(explicit_rule.ranges()[0]->featureCount == 1 && !explicit_rule.ranges()[0]->features[0].parameter);
  return true;
}
} // namespace

int main() { return ranges() ? 0 : 1; }
