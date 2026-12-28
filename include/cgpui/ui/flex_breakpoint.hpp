#pragma once

namespace cgpui {

// Logical block coordinates; the next fragment resumes after the discarded gutter.
enum class FlexBreak { automatic, avoid, force };
struct FlexBreakpoint {
  float offset = 0;
  float gutter = 0;
  FlexBreak rule = FlexBreak::automatic;
};

} // namespace cgpui
