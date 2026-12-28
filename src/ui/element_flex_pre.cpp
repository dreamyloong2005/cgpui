#include "element_flex_pre_internal.hpp"

#include "cgpui/ui/paint.hpp"
#include "ui_paint_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

Size preformatted_text(const LabelElement& label, DpiScale scale, PaintList* paint) {
  const auto text = label.text();
  const auto measure = [&](std::string_view run) {
    return measure_text(run, label.font(), label.font_size(), scale);
  };
  const auto width = [&](std::string_view run) {
    return wrap_text_measurement(measure(run), 0).logical_size.width;
  };
  const auto height = measure(text).line_metrics.line_height;
  const bool tabs = text.find('\t') != text.npos;
  const float step = tabs ? width(" ")*8 : 0;
  const float half_ch = tabs ? width("0")*.5f : 0;
  const auto box = paint ? label.text_bounds().value() : Rect{};
  const auto& style = label.effective_style();
  const auto color = style.foreground_color.value_or(Color{.r=.82f, .g=.86f, .b=.92f, .a=1});
  if (paint) paint->push_metadata(paint_metadata_for_style(style));
  Size size{};
  float x = 0;
  for (std::size_t i = 0; i < text.size();) {
    auto end = text.find_first_of("\t\r\n", i);
    if (end == text.npos) end = text.size();
    if (end > i) {
      const auto run = text.substr(i, end-i);
      const auto w = width(run);
      if (paint) {
        const bool single = !i && end == text.size();
        const Size bounds = single ? Size{std::max(w, box.size.width), box.size.height} : Size{w, height};
        const Point origin{box.origin.x+x, box.origin.y+size.height};
        paint->fill_text({origin, bounds}, color, run, label.font(), label.font_size());
      }
      x += w;
    }
    i = end;
    if (i < text.size() && text[i] == '\t') {
      if (step > 0) {
        const float stop = (std::floor(x/step)+1)*step;
        x = stop-x < half_ch ? stop+step : stop;
      }
      ++i;
      if (i < text.size()) continue;
    }
    size.width = std::max(size.width, x);
    size.height += height;
    x = 0;
    // A preserved CRLF is one forced break, even across text nodes.
    // A terminal break ends this line; it doesn't create another one.
    if (i < text.size()) {
      const char br = text[i++];
      if (br == '\r' && i < text.size() && text[i] == '\n') ++i;
    }
  }
  if (paint) paint->pop_metadata();
  return size;
}

} // namespace cgpui::flex_detail
