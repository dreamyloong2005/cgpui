#include "text_bidi_internal.hpp"
#include "text_bidi_brackets_internal.hpp"
#include "text_bidi_explicit_internal.hpp"
#include "text_shaping_native_internal.hpp"
#include "../../core/text_prepend_internal.hpp"

namespace cgpui::detail {
namespace {
using C = BidiClass;

std::size_t base_offset(std::string_view text, BidiBytes column) {
  auto at = column.byte_start;
  for (std::size_t n; column.byte_end - at > 2; at += n) {
    const auto cp = text_shaping_decode_utf8(text, at, &n);
    if (at + n >= column.byte_end || (cp != 0x200d && !text_prepend(cp))) break;
  }
  return at;
}

bool whitespace(C t) {
  return t == C::ws || t == C::b || t == C::s || t >= C::bn;
}

std::vector<std::uint8_t> scalar_levels(BidiParagraph run, BidiColumns columns) {
  const std::uint8_t base = run.direction == TextShapingDirection::right_to_left ? 1 : 0;
  const auto dir = base ? C::r : C::l;
  std::vector<std::uint8_t> levels(columns.size(), base);
  const auto type = [&](std::size_t i) { return bidi_class(columns.base(run.text, i)); };
  std::vector<C> types;
  for (std::size_t first = 0; first < columns.size();) {
    types.clear();
    bool controls = false;
    auto end = first;
    for (; end < columns.size(); ++end) {
      const auto t = type(end);
      if (t == C::b) break;
      controls |= t >= C::bn;
      types.push_back(t);
    }
    auto paragraph = columns;
    paragraph.first += first;
    if (controls) {
      explicit_bidi_levels(run.text, paragraph, types,
                           std::span{levels}.subspan(first, types.size()), base);
    } else {
      resolve_bidi_sequence(run.text, paragraph, types, {base, dir, dir});
      for (auto i = first; i < end; ++i) levels[i] = implicit_level(types[i - first], base);
    }

    // L1 for the unwrapped paragraph. Each whitespace suffix is touched
    // only once, even for a whole line of tabs. Soft lines repeat L1.
    auto suffix = first;
    for (auto i = first; i < end; ++i) {
      const auto t = type(i);
      if (!whitespace(t)) suffix = i + 1;
      else if (t == C::s) {
        while (suffix <= i) levels[suffix++] = base;
      }
    }
    while (suffix < end) levels[suffix++] = base;
    first = end + 1;
  }
  return levels;
}

void project(std::span<std::uint8_t> output, std::span<const std::uint8_t> levels,
             std::span<const std::size_t> ends, std::string_view text, BidiColumns columns,
             std::size_t offset) {
  std::size_t j = 0;
  for (std::size_t i = 0; i < columns.size(); ++i) {
    const auto at = offset + base_offset(text, columns[i]);
    while (j + 1 < ends.size() && ends[j] <= at) ++j;
    output[i] = levels[j];
  }
}

bool multi_scalar(std::string_view text, BidiColumns columns) {
  for (std::size_t i = 0; i < columns.size(); ++i) {
    const auto [at, end] = columns[i];
    if (end <= at + 1) continue;
    std::size_t length = 0;
    (void)text_shaping_decode_utf8(text, at, &length);
    if (at + length < end) return true;
  }
  return false;
}
} // namespace

char32_t bidi_column_base(std::string_view text, BidiBytes column) {
  return text_shaping_decode_utf8(text, base_offset(text, column), nullptr);
}

char32_t BidiColumns::base(std::string_view text, std::size_t index) const {
  const auto column = (*this)[index];
  if (parts.empty()) return bidi_column_base(text, column);
  auto at = column.byte_start;
  for (const auto part : parts) {
    if (at < part.size()) return text_shaping_decode_utf8(part, at, nullptr);
    at -= part.size();
  }
  return 0;
}

bool text_may_need_bidi(BidiParagraph run) {
  if (run.direction == TextShapingDirection::right_to_left) return true;
  for (std::size_t i = 0; i < run.text.size(); ++i) {
    // Ordinary ASCII needs no decoding, table lookup or direction buffer.
    if (static_cast<unsigned char>(run.text[i]) < 0xd6) continue;
    const auto cp = text_shaping_decode_utf8(run.text, i, nullptr);
    if (cp >= 0x3000 && cp < 0xfb1d) continue;
    const auto type = bidi_class(cp);
    if (type == C::r || type == C::al || type == C::an || type >= C::lre) return true;
  }
  return false;
}

bool text_bidi_whitespace(BidiParagraph run, BidiBytes column) {
  return whitespace(bidi_class(bidi_column_base(run.text, column)));
}

std::vector<std::uint8_t> bidi_levels(BidiParagraph run, BidiColumns columns) {
  if (!text_may_need_bidi(run)) return {};
  if (!multi_scalar(run.text, columns)) return scalar_levels(run, columns);

  // W1 precedes W4: a separator followed by a mark is not a single
  // separator between two digits. Resolve scalars before projecting back
  // onto indivisible graphemes; do not manufacture cursor stops for marks.
  std::vector<std::size_t> ends;
  ends.reserve(columns.size());
  for (std::size_t at = 0, length; at < run.text.size();) {
    (void)text_shaping_decode_utf8(run.text, at, &length);
    at += length;
    ends.push_back(at);
  }
  auto levels = scalar_levels(run, {{}, ends});
  project(levels, levels, ends, run.text, columns, 0);
  levels.resize(columns.size());
  return levels;
}

std::vector<std::uint8_t> bidi_display_levels(
    std::span<const std::string_view, 3> parts, std::span<const std::size_t> scalar_ends,
    std::span<const std::size_t> display_ends) {
  const auto levels = scalar_levels({{}, TextShapingDirection::left_to_right},
                                     {{}, scalar_ends, 0, {}, parts});
  std::vector<std::uint8_t> result(display_ends.size());
  project(result, levels, scalar_ends, parts[1], {{}, display_ends}, parts[0].size());
  return result;
}
} // namespace cgpui::detail
