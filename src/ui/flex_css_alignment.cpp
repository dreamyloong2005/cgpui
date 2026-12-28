#include "flex_css_internal.hpp"

namespace cgpui::flex_css {
namespace {

using A = FlexAlign;
constexpr std::pair<std::string_view, A> words[] = {
    {"auto", A::automatic}, {"normal", A::normal}, {"stretch", A::stretch},
    {"flow-start", A::flex_start}, {"flow-end", A::flex_end}, {"start", A::start},
    {"end", A::end}, {"self-start", A::self_start}, {"self-end", A::self_end},
    {"center", A::center}, {"left", A::left}, {"right", A::right},
    {"baseline", A::baseline}, {"last baseline", A::last_baseline},
    {"space-between", A::space_between}, {"space-around", A::space_around},
    {"space-evenly", A::space_evenly}};

std::string align(Cursor& in, Field f) {
  const bool content = f == align_content || f == justify_content;
  const bool horizontal = f == justify_content || f == justify_self;
  if (in.take("normal")) return "normal";
  if (in.take("stretch")) return "stretch";
  if ((f == align_self || f == justify_self) && in.take("auto")) return "auto";
  if (content) {
    for (auto value : {"space-around", "space-evenly", "space-between"})
      if (in.take(value)) return value;
  }
  if (f != justify_content) {
    if (in.take("baseline")) return "baseline";
    if (in.is("first") || in.is("last")) {
      const bool last = in.take("last");
      if (!last) in.next();
      if (!in.take("baseline")) in.fail("expected baseline");
      return last ? "last baseline" : "baseline";
    }
  }
  std::string prefix;
  if (in.take("safe")) prefix = "safe ";
  else if (in.take("unsafe")) prefix = "unsafe ";
  if (in.take("flex-start")) return prefix + "flow-start";
  if (in.take("flex-end")) return prefix + "flow-end";
  for (auto value : {"center", "start", "end", "flow-start", "flow-end"})
    if (in.take(value)) return prefix + value;
  if (!content && (in.is("self-start") || in.is("self-end")))
    return prefix + lower(in.next().text);
  if (horizontal && (in.is("left") || in.is("right"))) return prefix + lower(in.next().text);
  in.fail("invalid alignment");
}

} // namespace

FlexAlign read_alignment(std::string_view value, bool& safe) {
  safe = value.starts_with("safe ");
  if (safe || value.starts_with("unsafe ")) value.remove_prefix(safe ? 5 : 7);
  for (const auto& [word, kind] : words) if (value == word) return kind;
  throw Failure{0, "invalid alignment keyword"};
}

void alignment(std::string_view name, Cursor& in, Block& out) {
  const auto f = expand(name).front();
  auto value = align(in, f);
  out.set(f, in, value);
  if (name != "place-content") return;
  if (!in.empty()) value = align(in, justify_content);
  else if (value.ends_with("baseline")) value = "start";
  out.set(justify_content, in, value);
}

} // namespace cgpui::flex_css
