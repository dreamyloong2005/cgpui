#include "../../examples/inspector/preview_restore.hpp"

#include <initializer_list>
#include <string>

namespace {
std::string amount(int value, bool normalized) {
  if (!normalized) return std::to_string(value);
  if (value == 100) return "1.00";
  return (value < 10 ? "0.0" : "0.") + std::to_string(value);
}
} // namespace

int main() {
  using inspector::parse_preview_seed;
  using namespace std::string_view_literals;
  for (const bool normalized : {false, true}) {
    for (int value = 0; value <= 100; ++value) {
      for (const bool a : {false, true}) {
        for (const bool b : {false, true}) {
          const auto text = (normalized ? "v2 " : "v1 ") + amount(value, normalized) +
              (a ? " demo/slider " : " - ") + amount(100 - value, normalized) + (b ? " demo/slider" : " -");
          const auto seed = parse_preview_seed(text);
          if (!seed || seed->schema != (normalized ? 2 : 1) ||
              seed->a.percent != value || seed->b.percent != 100 - value ||
              seed->a.slider != a || seed->b.slider != b) return 1;
        }
      }
    }
  }
  for (const auto* text : {"", "v1", "v1 0 -", "v1 0 - 0", "v1 0 - 0 ", "v1 0 - 0 - extra",
                           "v0 0 - 0 -", "v3 0 - 0 -", "v01 0 - 0 -", "V1 0 - 0 -",
                           " v1 0 - 0 -", "v1 0 - 0 - ", "v1 0  - 0 -", "v1 0 -  0 -",
                           "v1 0\t- 0 -", "v1 0 - 0 -\r", "v1 0 - 0 -\nCG1 1 1 0 0 windows",
                           "v1 0 demo/value 0 -", "v1 0 - 0 demo/slider/", "v2 0.00 - 0.00 42",
                           "v1 0 1 0 -", "v1 0 - 0 Demo/slider", "v1 0 - 0 demo/slider\n"}) {
    if (parse_preview_seed(text)) return 2;
  }
  for (const std::string value : {"00", "01", "000", "001", "101", "1000", "-1", "+1",
                                  "-0", "1e1", "0.75", "0x1", "９", "4294967296"}) {
    if (parse_preview_seed("v1 " + value + " - 0 -") ||
        parse_preview_seed("v1 0 - " + value + " -")) return 3;
  }
  for (const std::string value : {"75", "0", "1", ".75", "0.7", "0.750", "1.01", "2.00",
                                  "1.0", "0,75", "-0.00", "0.-1", "0.1e", "0.９", "NaN", "inf"}) {
    if (parse_preview_seed("v2 " + value + " - 0.00 -") ||
        parse_preview_seed("v2 0.00 - " + value + " -")) return 4;
  }
  if (parse_preview_seed("v1 0 - 0 -\0"sv) || parse_preview_seed("v2 0.\0000 - 0.00 -"sv) ||
      parse_preview_seed(std::string(1000, '0'))) return 5;
  if (!inspector::parse_preview_start("CG1 1 10000 0 0 windows restore v2 0.75 demo/slider 0.25 -") ||
      inspector::parse_preview_start("CG1 1 10000 0 0 windows") ||
      inspector::parse_preview_start("CG1 2 10000 0 0 windows restore v1 75 - 25 -") ||
      inspector::parse_preview_start("CG1 1 10000 0 0 windows restore v1 75 - 25 - extra")) return 6;
  return 0;
}
