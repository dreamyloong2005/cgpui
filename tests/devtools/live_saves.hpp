#pragma once

namespace live_test {
// The four functional phases exercise H1 and H3 together. The timed loop
// still alternates only the original H1 payloads for comparable measurements.
inline constexpr auto narrow = R"({"schema":1,"scene":"progress","parameters":{"fill":"#ff0000","track":"#FFFFFF"},
  "layout":{"demo/slider":{"width":128,"action":"fine-adjust"},"demo/hint":{"visible":false}},
  "theme":{"spacing":{"demo.gap":20},"colors":{"demo.surface":"#00ff00"}}})";
inline constexpr auto broken = R"({"schema":1,"scene":"progress","theme":{"spacing":{"demo.gap":8}},
  "parameters":{"fill":"not-a-color"}})";
inline constexpr auto fixed = R"({"schema":1,"scene":"progress","parameters":{"fill":"#00FF00"},
  "theme":{"spacing":{"demo.gap":12},"colors":{"demo.surface":"#0000FF"}}})";
inline constexpr auto edited = R"({"schema":1,"scene":"progress","parameters":{"fill":"#ff0000","track":"#FFFFFF"},
  "theme":{"spacing":{"demo.gap":20},"colors":{"demo.surface":"#00ff00"}}})";
} // namespace live_test
