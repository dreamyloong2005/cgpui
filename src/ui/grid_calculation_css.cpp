#include "grid_calculation_internal.hpp"
#include "grid_css_math_sum_internal.hpp"
#include "grid_css_steps_internal.hpp"
#include "grid_css_serialize_internal.hpp"

#include <utility>

namespace cgpui {

std::string GridCalculation::css() const {
  if (!data_) return {};
  if (grid_detail::Formula::pure_percentage(*this)) return grid_css::number(resolve(100)) + "%";
  using grid_detail::MathOp;
  std::vector<grid_css::MathSum> stack;
  for (const auto term : grid_detail::Formula::terms(*this)) {
    if (term.op == MathOp::length) {
      auto& value = stack.emplace_back();
      if (term.percentage) value.terms["%"] = term.percent;
      if (term.pixels || term.explicit_pixels || !term.percentage) value.terms["px"] = term.pixels;
    } else if (term.op == MathOp::scalar) {
      stack.emplace_back().terms[""] = term.pixels;
    } else if (term.op == MathOp::scale) {
      stack.back().scale(term.pixels);
    } else if (term.op == MathOp::step) {
      auto interval = std::move(stack.back());
      stack.pop_back();
      auto call = grid_css::step_text(term.step, stack.back().text(), interval.text());
      stack.back() = {};
      stack.back().functions.push_back({std::move(call), 1.F});
    } else if (term.op == MathOp::product || term.op == MathOp::quotient) {
      auto rhs = std::move(stack.back());
      stack.pop_back();
      stack.back().product(std::move(rhs), term.op == MathOp::quotient);
    } else if (term.op == MathOp::sum || term.op == MathOp::difference) {
      auto rhs = std::move(stack.back());
      stack.pop_back();
      stack.back().add(rhs, term.op == MathOp::sum ? 1 : -1);
    } else {
      std::string text = term.op == MathOp::absolute ? "abs(" :
                         term.op == MathOp::sign ? "sign(" :
                         term.op == MathOp::hypotenuse ? "hypot(" :
                         term.op == MathOp::minimum ? "min(" :
                         term.op == MathOp::maximum ? "max(" : "clamp(";
      const auto begin = stack.size() - term.arity;
      for (auto i = begin; i < stack.size(); ++i) {
        if (i != begin) text += ", ";
        text += stack[i].text();
      }
      stack.resize(begin);
      stack.emplace_back().functions.push_back({text + ")", 1.F});
    }
  }
  return stack.back().css();
}

} // namespace cgpui
