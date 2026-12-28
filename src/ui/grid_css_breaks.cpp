#include "grid_css_internal.hpp"
#include "grid_css_integer_internal.hpp"
#include "grid_css_serialize_internal.hpp"

namespace cgpui::grid_css {
namespace {

using B = GridBreak;
struct Keyword { const char* text; B value; bool inside; };
constexpr Keyword keywords[] = {
  {"auto", B::automatic, true}, {"avoid", B::avoid, true},
  {"avoid-page", B::avoid_page, true}, {"avoid-column", B::avoid_column, true},
  {"avoid-region", B::avoid_region, true}, {"always", B::force},
  {"page", B::page}, {"column", B::column}, {"region", B::region},
  {"left", B::left}, {"right", B::right}, {"recto", B::recto}, {"verso", B::verso},
  {"all", B::all}
};

} // namespace

GridBreak fragmentation(Cursor& in, bool inside) {
  for (const auto& word : keywords)
    if ((!inside || word.inside) && in.take(word.text)) return word.value;
  in.fail("expected fragmentation keyword");
}

std::optional<int> line_limit(Cursor& in) {
  const bool calculated = in.at(Kind::function);
  const int count = clamped_integer(in);
  if (!in.wide.empty() && !equal(in.wide, "initial")) return {};
  if (count > 0) return count;
  if (calculated) return 1; // CSS Values §10: clamp only calculated values.
  in.fail("expected a positive line count");
}

std::string break_text(const GridBreaks& breaks) {
  std::string result;
  const auto add = [&](const char* property, B value, bool inside = false) {
    if (value == B::automatic) return;
    for (const auto& word : keywords) {
      if (value != word.value || (inside && !word.inside)) continue;
      result += property;
      result += word.text;
      result += ';';
      break;
    }
  };
  add(" break-before: ", breaks.before);
  add(" break-after: ", breaks.after);
  add(" break-inside: ", breaks.avoid_inside ? B::avoid : breaks.inside, true);
  if (breaks.widows) result += " widows: " + std::to_string(*breaks.widows) + ";";
  if (breaks.orphans) result += " orphans: " + std::to_string(*breaks.orphans) + ";";
  return result;
}

} // namespace cgpui::grid_css
