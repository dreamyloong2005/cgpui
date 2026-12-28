#include "progress_edits.hpp"

#include <charconv>

namespace inspector {
namespace {
std::string hex(cgpui::devtools::LiveRgb rgb) {
  constexpr auto digits = "0123456789ABCDEF";
  std::string out = "#";
  for (auto channel : {rgb.red, rgb.green, rgb.blue}) {
    out += digits[channel >> 4];
    out += digits[channel & 15];
  }
  return out;
}

std::string number(float value) {
  char text[48];
  const auto result = std::to_chars(text, text + sizeof text, value);
  return {text, result.ptr};
}
} // namespace

std::optional<cgpui::Color> ProgressEdits::swatch(std::size_t row) const {
  if (row >= current_.colors.size()) return {};
  return current_.colors[row].color();
}

std::string ProgressEdits::value(std::size_t row) const {
  if (row < 3) return hex(current_.colors[row]);
  if (row == 3) return number(current_.gap);
  if (row == 4 && slider_) return number(current_.width);
  if (row == 5) return current_.visible ? "true" : "false";
  return {};
}

// Fixed keys and typed scalar values only. Never echo a filename, diagnostic,
// user-entered progress value, or unrelated field of the source document.
std::string ProgressEdits::diff() const {
  std::string out = R"({"schema":1,"scene":"progress")";
  if (changed(0) || changed(1)) {
    out += R"(,"parameters":{)";
    if (changed(0)) out += "\"fill\":\"" + value(0) + '"';
    if (changed(0) && changed(1)) out += ',';
    if (changed(1)) out += "\"track\":\"" + value(1) + '"';
    out += '}';
  }
  if (changed(2) || changed(3)) {
    out += R"(,"theme":{)";
    if (changed(2)) out += "\"colors\":{\"demo.surface\":\"" + value(2) + "\"}";
    if (changed(2) && changed(3)) out += ',';
    if (changed(3)) out += R"("spacing":{"demo.gap":)" + value(3) + '}';
    out += '}';
  }
  if (changed(4) || changed(5)) {
    out += R"(,"layout":{)";
    if (changed(4)) out += R"("demo/slider":{"width":)" + value(4) + '}';
    if (changed(4) && changed(5)) out += ',';
    if (changed(5)) out += R"("demo/hint":{"visible":)" + value(5) + '}';
    out += '}';
  }
  return out + '}';
}
} // namespace inspector
