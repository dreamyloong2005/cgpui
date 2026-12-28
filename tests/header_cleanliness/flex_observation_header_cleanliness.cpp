#include "cgpui/ui/observation/flex.hpp"

int main() {
  cgpui::FlexSample sample;
  auto& line = sample.lines.emplace_back();
  auto& item = line.items.emplace_back();
  return sample.main_reversed || line.spacing != 0 || item.auto_before;
}
