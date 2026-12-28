#include "cgpui/charts/scale.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>

namespace cgpui::charts {

std::string tick_label(double value, double step) {
  if (!std::isfinite(value)) return {};
  if (value == 0) return "0";
  char buffer[48];
  const auto end = buffer + sizeof(buffer);
  if (!std::isfinite(step) || step == 0) {
    const auto result = std::to_chars(buffer, end, value, std::chars_format::general);
    return {buffer, result.ptr};
  }
  // Keep enough significant digits to distinguish neighbors, without
  // exposing decimal round-off or allocating hundreds of fractional zeros.
  const auto digits = static_cast<int>(std::floor(std::log10(std::abs(value))) -
                                       std::floor(std::log10(std::abs(step)))) + 2;
  const auto precision = std::clamp(digits, 6, std::numeric_limits<double>::max_digits10);
  const auto result = std::to_chars(buffer, end, value, std::chars_format::general, precision);
  return {buffer, result.ptr};
}

} // namespace cgpui::charts
