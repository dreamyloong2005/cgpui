#include "text_dwrite_features_win32_internal.hpp"
#include "text_dwrite_joining_win32_internal.hpp"

#include <algorithm>
#include <iterator>
#include <tuple>

namespace cgpui {
namespace {
constexpr auto tag(const FontFeature& f) {
  return static_cast<DWRITE_FONT_FEATURE_TAG>(DWRITE_MAKE_OPENTYPE_TAG(
      f.tag[0], f.tag[1], f.tag[2], f.tag[3]));
}

enum Form : std::size_t { initial, medial, final_form, medial_alaph, second_final_alaph };
constexpr FontFeature forms[]{font_feature("init", 1), font_feature("medi", 1),
                              font_feature("fina", 1), font_feature("med2", 1),
                              font_feature("fin2", 1)};
} // namespace

bool syriac::positional(const FontFeature& f) {
  return std::ranges::any_of(forms, [&](auto v) { return v.tag == f.tag; }) ||
         f.tag == font_feature("isol", 1).tag || f.tag == font_feature("fin3", 1).tag;
}

DWriteFeatures::DWriteFeatures(std::span<const FontFeature> features, std::wstring_view text,
                               bool rtl, std::wstring_view prefix)
    : length_(static_cast<UINT32>(text.size())) {
  using namespace syriac;
  const bool bridge = rtl && std::ranges::any_of(text, [](wchar_t c) { return supplement(c) || c == 0x0710; }) &&
                      !std::ranges::any_of(features, positional);
  const auto n = static_cast<UINT32>(features.size());
  values_.reserve(n + (bridge ? forms_.size() * (n + 1) : 0));
  for (const auto& f : features) values_.push_back({tag(f), f.value});
  if (n) {
    plain_ = {values_.data(), n};
    single_ = &plain_;
  }
  if (!bridge) return;
  static_assert(std::tuple_size_v<decltype(forms_)> == std::size(forms));
  for (std::size_t i = 0; i < forms_.size(); ++i) {
    const auto first = values_.size();
    for (const auto& f : features) values_.push_back({tag(f), f.value});
    values_.push_back({tag(forms[i]), 1});
    forms_[i] = {values_.data() + first, n + 1};
  }

  // Walk significant letters in logical order. Each transparent span is
  // scanned once. Non-BMP text remains in the unchanged UTF-16 ranges.
  const auto next = [&](UINT32 at) {
    while (at < length_ && joining(text[at]) == Join::transparent) ++at;
    return at;
  };
  const auto add = [&](const DWRITE_TYPOGRAPHIC_FEATURES& list, UINT32 length) {
    if (!length) return;
    if (!ranges_.empty() && ranges_.back() == &list) lengths_.back() += length;
    else {
      ranges_.push_back(&list);
      lengths_.push_back(length);
    }
  };
  UINT32 start = 0;
  // A paragraph-initial ZWJ and its marks can form a separate LTR item.
  // Carry only the joiner, never a letter across a face boundary or a ZWNJ.
  while (!prefix.empty() && joining(prefix.back()) == Join::transparent) prefix.remove_suffix(1);
  wchar_t prev = prefix.ends_with(L'\u200d') ? 0x200d : 0;
  for (UINT32 i = next(0), j; i < length_; prev = text[i], i = j) {
    j = next(i + 1);
    const auto c = text[i], after = j == length_ ? L'\0' : text[j];
    const auto kind = joining(c);
    if (kind == Join::none || c == 0x200d) continue;
    const bool left = joining(prev) == Join::dual;
    const bool continued = joining(after) != Join::none;
    const bool right = kind == Join::dual && continued;
    // Alaph takes fin2 after another Alaph or a right-joining Supplement
    // letter, but only at the end of a joining sequence. Ordinary right
    // joiners (including the Dalath/Rish fin3 group) stay native.
    const bool second_final = c == 0x0710 && !continued && joining(prev) == Join::right &&
                              (prev == 0x0710 || supplement(prev));
    const bool joined_alaph = c == 0x0710 && prev == 0x200d;
    if (!second_final && !joined_alaph && !(left && (supplement(prev) || supplement(c))) &&
        !(right && (supplement(c) || supplement(after)))) continue;
    auto form = !left ? initial : right ? medial : final_form;
    if (second_final) form = second_final_alaph;
    else if (c == 0x0710 && continued) form = medial_alaph;
    add(plain_, i - start);
    add(forms_[form], 1);
    start = i + 1;
  }
  if (start) add(plain_, length_ - start);
}

const DWRITE_TYPOGRAPHIC_FEATURES** DWriteFeatures::ranges() {
  return !ranges_.empty() ? ranges_.data() : single_ ? &single_ : nullptr;
}
const UINT32* DWriteFeatures::lengths() const {
  return !lengths_.empty() ? lengths_.data() : single_ ? &length_ : nullptr;
}
UINT32 DWriteFeatures::count() const {
  return !ranges_.empty() ? static_cast<UINT32>(ranges_.size()) : single_ ? 1U : 0U;
}
} // namespace cgpui
