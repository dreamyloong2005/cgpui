#include "grid_css_math_sum_internal.hpp"
#include "grid_css_internal.hpp"
#include "grid_css_serialize_internal.hpp"
#include "grid_math_decimal_internal.hpp"

#include <cmath>

namespace cgpui::grid_css {

bool MathSum::simple() const { return terms.size() == 1 && functions.empty(); }
bool MathSum::number_only() const { return simple() && terms.begin()->first.empty(); }

void MathSum::add(const MathSum& other, float scale) {
  for (const auto& [unit, n] : other.terms) terms[unit] = grid_detail::sum_numbers(terms[unit], n, scale < 0);
  for (const auto& f : other.functions)
    functions.push_back({f.text, scale * f.coefficient, f.product});
}

void MathSum::scale(float factor, bool divide) {
  for (auto& [unit, n] : terms) n = grid_detail::scale_number(n, factor, divide);
  for (auto& f : functions) f.coefficient = grid_detail::scale_number(f.coefficient, factor, divide);
}

void MathSum::product(MathSum rhs, bool divide) {
  if (!divide && number_only()) std::swap(*this, rhs);
  if (rhs.number_only()) {
    scale(rhs.terms.begin()->second, divide);
  } else {
    if (!divide && !simple() && rhs.simple() &&
        (functions.size() != 1 || !functions.front().product)) std::swap(*this, rhs);
    functions = {{factor() + (divide ? " / " : " * ") + rhs.factor(), 1, true}};
    terms.clear();
  }
}

// CSS Values §10.13: numeric values precede functions, which cannot take a leading minus.
std::string MathSum::text() const {
  std::string value;
  const bool sum = terms.size() + functions.size() > 1;
  const auto append = [&](float n, const std::string& unit, bool func, bool product = false) {
    if (std::isinf(n)) throw Failure{0, "infinite math term"};
    const bool first = value.empty();
    if (!first) value += n < 0 ? " - " : " + ";
    const float coefficient = first ? n : std::abs(n);
    if (std::isnan(n)) {
      value += "NaN";
      if (!unit.empty()) value += (func ? " * " : " * 1") + unit;
    } else if (!func) value += number(coefficient) + unit;
    else if (coefficient == 1) value += sum && product ? "(" + unit + ")" : unit;
    else {
      if (sum) value += '(';
      value += number(coefficient) + " * " + unit;
      if (sum) value += ')';
    }
  };
  for (const auto& [u, n] : terms) append(n, u, false);
  for (const auto& f : functions) append(f.coefficient, f.text, true, f.product);
  return value;
}

std::string MathSum::factor() const {
  if (simple() || (terms.empty() && functions.size() == 1 &&
                   !functions.front().product && functions.front().coefficient == 1)) return text();
  return "(" + text() + ")";
}

std::string MathSum::css() const {
  if (terms.empty() && functions.size() == 1 &&
      !functions.front().product && functions.front().coefficient == 1)
    return functions.front().text;
  return "calc(" + text() + ")";
}

} // namespace cgpui::grid_css
