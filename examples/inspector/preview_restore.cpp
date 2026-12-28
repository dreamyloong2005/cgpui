#include "preview_restore.hpp"

#include <initializer_list>

namespace inspector {
namespace {

std::optional<int> percent(std::string_view value, bool normalized) {
  if (normalized) {
    // Decode exact hundredths, without rounding or accepting exponents.
    if (value == "1.00") return 100;
    if (value.size() != 4 || !value.starts_with("0.")) return {};
    value.remove_prefix(2);
  } else if (value.empty() || value.size() > 3 || (value.size() > 1 && value.front() == '0')) {
    return {};
  }
  int result = 0;
  for (const char digit : value) {
    if (digit < '0' || digit > '9') return {};
    result = result * 10 + (digit - '0');
  }
  if (result > 100) return {};
  return result;
}

std::optional<ProgressSeed> window_seed(std::string_view value, std::string_view focus, bool normalized) {
  if (focus != "-" && focus != "demo/slider") return {};
  const auto amount = percent(value, normalized);
  if (!amount) return {};
  return ProgressSeed{*amount, focus == "demo/slider"};
}

} // namespace

std::optional<PreviewSeed> parse_preview_seed(std::string_view text) {
  constexpr std::string_view longest = "v2 1.00 demo/slider 1.00 demo/slider";
  if (text.size() > longest.size()) return {};
  std::string_view version, a_value, a_focus, b_value;
  for (auto* field : {&version, &a_value, &a_focus, &b_value}) {
    const auto space = text.find(' ');
    if (!space || space == text.npos) return {};
    *field = text.substr(0, space);
    text.remove_prefix(space + 1);
  }
  if (version != "v1" && version != "v2") return {};
  const auto a = window_seed(a_value, a_focus, version == "v2");
  const auto b = window_seed(b_value, text, version == "v2");
  if (!a || !b) return {};
  return PreviewSeed{*a, *b, version == "v1" ? 1 : 2};
}

std::optional<PreviewSeed> parse_preview_start(std::string_view first) {
  constexpr std::string_view prefix = "CG1 1 10000 0 0 windows restore ";
  if (!first.starts_with(prefix)) return {};
  return parse_preview_seed(first.substr(prefix.size()));
}

} // namespace inspector
