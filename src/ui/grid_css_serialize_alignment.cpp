#include "grid_css_serialize_internal.hpp"

namespace cgpui::grid_css {
namespace {

// Only positions (including self-alignment's normal) accept an overflow
// prefix. A typed edit to stretch, a baseline or safe supersedes the flag.
template <class A>
std::string common(A value, bool unsafe) {
  switch (value) {
    case A::stretch: return "stretch";
    case A::baseline: return "baseline";
    case A::last_baseline: return "last baseline";
    case A::start: return unsafe ? "unsafe start" : "start";
    case A::end: return unsafe ? "unsafe end" : "end";
    case A::flow_start: return unsafe ? "unsafe flow-start" : "flow-start";
    case A::flow_end: return unsafe ? "unsafe flow-end" : "flow-end";
    case A::center: return unsafe ? "unsafe center" : "center";
    case A::left: return unsafe ? "unsafe left" : "left";
    case A::right: return unsafe ? "unsafe right" : "right";
    case A::safe_flow_start: return "safe flow-start";
    case A::safe_flow_end: return "safe flow-end";
    case A::safe_center: return "safe center";
    case A::safe_start: return "safe start";
    case A::safe_end: return "safe end";
    case A::safe_left: return "safe left";
    case A::safe_right: return "safe right";
    default: return "normal";
  }
}

} // namespace

std::string alignment_text(GridAlign value, bool unsafe, bool self) {
  using A = GridAlign;
  switch (value) {
    case A::automatic: return "auto";
    case A::normal: return self && unsafe ? "unsafe normal" : "normal";
    case A::safe_normal: return self ? "safe normal" : "normal";
    case A::self_start: return unsafe ? "unsafe self-start" : "self-start";
    case A::self_end: return unsafe ? "unsafe self-end" : "self-end";
    case A::safe_self_start: return "safe self-start";
    case A::safe_self_end: return "safe self-end";
    default: return common(value, unsafe);
  }
}

std::string alignment_text(GridDistribution value, bool unsafe) {
  using D = GridDistribution;
  switch (value) {
    case D::space_between: return "space-between";
    case D::space_around: return "space-around";
    case D::space_evenly: return "space-evenly";
    default: return common(value, unsafe);
  }
}

} // namespace cgpui::grid_css
