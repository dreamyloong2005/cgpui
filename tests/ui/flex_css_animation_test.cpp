#include "cgpui/ui/flex_css_animation.hpp"

#include <iostream>
#include <stdexcept>

namespace {

using namespace cgpui;
void probe(FlexCssKeyframes animation, double progress, std::string_view expected) {
  auto result = interpolate_flex_css(animation, progress);
  if (!result || *result != expected)
    throw std::runtime_error(std::string(animation.property) + " expected [" + std::string(expected) +
        "] got [" + (result ? *result : result.error().message) + "]");
}

} // namespace

int main() try {
  probe({"flex-grow", "initial", "2"}, -.5, "0");
  probe({"flex-shrink", "", "2", "1.5"}, .6, "1.8");
  probe({"flex-basis", "10px", "2px", "100px", true, true}, 1.5, "98px");
  probe({"flex-basis", "100px", "20%", "10%", true, true}, .5, "calc(20% + 50px)");
  probe({"flex-basis", "100px", "auto", "100px", true, true}, .5, "auto");
  probe({.property = "flex-basis", .from = "inherit", .to = "2%", .parent = "flex-basis:3%"}, .6, "2.4%");
  probe({"flex-basis", "content", "content"}, .5, "content");
  probe({"order", "-1", "0"}, .5, "0");
  probe({"flex-wrap", "initial", "wrap"}, .49, "nowrap");
  probe({"flex-wrap", "initial", "wrap"}, .5, "wrap");
  probe({"flex", "1 0 10px", "3 2 50px"}, .5, "2 1 30px");
  probe({"flex", "none", "4 2 20px"}, .25, "1 0.5 auto");
  probe({"flex", "none", "4 2 20px"}, .5, "2 1 20px");
  probe({"flex", "1 1 10px", "3 1 50px", "2 1 5px", true, true}, .5, "4 2 35px");
  probe({"flex", "", "4 2 80px", "2 0 40px", true}, .5, "3 1 60px");
  probe({.property = "-webkit-flex", .from = "inherit", .to = "3 1 40px",
         .parent = "flex:1 1 20%"}, .5, "2 1 calc(10% + 20px)");
  probe({"flex-flow", "column", "wrap"}, .49, "column");
  probe({"flex-flow", "column", "wrap"}, .5, "wrap");
  probe({"gap", "10px", "20px 40px"}, .5, "15px 25px");
  probe({"gap", "10px 20px", "30px 20px"}, .5, "20px");
  probe({"place-content", "center", "space-around end"}, .5, "space-around end");
  if (interpolate_flex_css({"flex", "1 -2 auto", "3"}, .5) ||
      interpolate_flex_css({"gap", "1px;column-gap:50px", "2px"}, .5)) return 1;
  if (interpolate_flex_css({"flex-grow", "invalid", "3"}, .5)) return 1;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
