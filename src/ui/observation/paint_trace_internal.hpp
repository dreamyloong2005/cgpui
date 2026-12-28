#pragma once

#include "cgpui/ui/observation/frame.hpp"

namespace cgpui {
class PaintList;
namespace detail {
struct PaintTrace {
  static void enable(PaintList&, std::size_t limit);
  static void finish(PaintList&, FrameSample&);
};
} // namespace detail
} // namespace cgpui
