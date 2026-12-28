#include "grid_css_baseline_internal.hpp"
#include "grid_css_legacy_internal.hpp"

#include <type_traits>

namespace cgpui::grid_css {
namespace {

template <class A>
A position(Cursor& in, bool horizontal, bool self, bool& unsafe) {
  const bool safe = in.take("safe");
  unsafe = !safe && in.take("unsafe");
  if (in.take("center")) return safe ? A::safe_center : A::center;
  if (horizontal && in.take("left")) return safe ? A::safe_left : A::left;
  if (horizontal && in.take("right")) return safe ? A::safe_right : A::right;
  if (in.take("flex-start") || in.take("flow-start")) return safe ? A::safe_flow_start : A::flow_start;
  if (in.take("flex-end") || in.take("flow-end")) return safe ? A::safe_flow_end : A::flow_end;
  if (in.take("start")) return safe ? A::safe_start : A::start;
  if (in.take("end")) return safe ? A::safe_end : A::end;
  if constexpr (std::is_same_v<A, GridAlign>) {
    if (self && in.take("normal")) return safe ? A::safe_normal : A::normal;
    if (in.take("self-start")) return safe ? A::safe_self_start : A::self_start;
    if (in.take("self-end")) return safe ? A::safe_self_end : A::self_end;
  }
  in.fail("expected a grid alignment position");
}

template <class A>
A component(Cursor& in, bool horizontal, bool self, bool& unsafe) {
  // A non-positional value also resets any earlier overflow preference.
  unsafe = false;
  if constexpr (std::is_same_v<A, GridAlign>) {
    if (self && in.take("auto")) return A::automatic;
    if (!self && in.take("normal")) return A::normal;
  } else {
    if (in.take("normal")) return A::normal;
    if (in.take("space-between")) return A::space_between;
    if (in.take("space-around")) return A::space_around;
    if (in.take("space-evenly")) return A::space_evenly;
  }
  if (in.take("stretch")) return A::stretch;
  if (!horizontal || std::is_same_v<A, GridAlign>) {
    const auto baseline = baseline_position(in);
    if (baseline == GridContentBaseline::first) return A::baseline;
    if (baseline == GridContentBaseline::last) return A::last_baseline;
  }
  return position<A>(in, horizontal, self, unsafe);
}

template <class A>
struct Axis { A& value; bool& unsafe; };

template <class A>
void property(std::string_view name, Cursor& in, std::string_view suffix,
              Axis<A> align, Axis<A> justify, GridTemplate* items = nullptr) {
  if (!name.ends_with(suffix)) in.fail("unknown grid property");
  name.remove_suffix(suffix.size());
  const bool self = suffix == "-self";
  if (name == "align" || name == "place") align.value = component<A>(in, false, self, align.unsafe);
  else if (name != "justify") in.fail("unknown grid alignment property");
  if (name == "align") return;
  if (items && legacy_justify(in, *items)) return;
  if (name == "justify" || !in.empty()) {
    justify.value = component<A>(in, true, self, justify.unsafe);
    return;
  }
  justify.value = align.value;
  justify.unsafe = align.unsafe;
  if constexpr (std::is_same_v<A, GridDistribution>) {
    if (align.value == A::baseline || align.value == A::last_baseline) justify.value = A::start;
  }
}

} // namespace

void alignment(std::string_view name, Cursor& in, GridPlacement& p) {
  property<GridAlign>(name, in, "-self", {p.align_self, p.unsafe_align_self},
                      {p.justify_self, p.unsafe_justify_self});
}

void alignment(std::string_view name, Cursor& in, GridTemplate& g) {
  property<GridAlign>(name, in, "-items", {g.align_items, g.unsafe_align_items},
                      {g.justify_items, g.unsafe_justify_items}, &g);
}

void distribution(std::string_view name, Cursor& in, GridTemplate& g) {
  property<GridDistribution>(name, in, "-content", {g.align_content, g.unsafe_align_content},
                             {g.justify_content, g.unsafe_justify_content});
}

} // namespace cgpui::grid_css
