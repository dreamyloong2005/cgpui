#include "grid_css_steps_internal.hpp"
#include "grid_css_internal.hpp"

namespace cgpui::grid_css {
using grid_detail::Step;

Step step_function(Cursor& in, std::string_view name) {
  if (equal(name, "mod")) return Step::mod;
  if (equal(name, "rem")) return Step::rem;
  if (!equal(name, "round")) return Step::none;
  auto op = Step::nearest;
  if (in.take("up")) op = Step::up;
  else if (in.take("down")) op = Step::down;
  else if (in.take("to-zero")) op = Step::to_zero;
  else if (!in.take("nearest")) return op;
  in.expect(',');
  return op;
}

std::string step_text(Step op, std::string a, std::string b) {
  if (op == Step::mod || op == Step::rem)
    return (op == Step::mod ? "mod(" : "rem(") + a + ", " + b + ")";
  std::string text = "round(";
  if (op == Step::up) text += "up, ";
  if (op == Step::down) text += "down, ";
  if (op == Step::to_zero) text += "to-zero, ";
  text += a;
  if (b != "1") text += ", " + b;
  return text + ")";
}

} // namespace cgpui::grid_css
