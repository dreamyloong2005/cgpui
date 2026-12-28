#pragma once

#include "cgpui/core/pixel_scale.hpp"
#include "text_cursive_samples.hpp"

#include <string_view>

namespace cgpui_test {
// Strict opt-in: a single regular face with ordinary and Supplement forms,
// combining marks and two-Lamadh ligatures, also tested with synthetic bold.
[[nodiscard]] bool syriac_words(CursiveSample sample, cgpui::DpiScale scale, std::string_view required_path);
[[nodiscard]] bool syriac_boundaries(CursiveSample sample, cgpui::DpiScale scale, std::string_view required_path);
[[nodiscard]] bool syriac_alaph(CursiveSample sample, cgpui::DpiScale scale, std::string_view required_path);
} // namespace cgpui_test
