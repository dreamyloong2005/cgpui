#include "cgpui/ui/observation/timing.hpp"

int main() {
  constexpr cgpui::UiTimings times;
  static_assert(times.build_ns == 0 && times.layout_ns == 0 &&
                times.paint_ns == 0 && times.submit_ns == 0);
  return 0;
}
