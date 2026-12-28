#pragma once

#include "grid_wpt_glyphs.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <istream>
#include <ostream>
#include <string>

namespace flex_wpt::panel_detail {

// Upright fullwidth digits, one glyph per em. The adapter chooses the native
// CJK face and exports unplaced alphabet samples, never reference positions.
struct FigureDigits {
  static constexpr float em = 16.f;
  cgpui::FontDescriptor font{.family =
#if defined(_WIN32)
    "MS Gothic"
#elif defined(__APPLE__)
    "Hiragino Sans"
#else
    "Noto Sans CJK JP"
#endif
  };

  static std::string digit(char d) {
    if (d < '0' || d > '9') throw std::runtime_error("invalid fullwidth digit");
    return std::string("\xef\xbc") + static_cast<char>(0x90 + d - '0');
  }

  cgpui::Size size = cgpui::measure_text(digit('1'), font, em).logical_size;
  float pitch = std::ceil(size.height);

  void glyph(cgpui::PaintList& list, char d, cgpui::Point p, cgpui::Color ink) const {
    const auto text = digit(d);
    const auto measured = cgpui::measure_text(text, font, em).logical_size;
    if (measured.width != size.width || measured.height != size.height ||
        size.width != em || !(pitch > 0 && pitch <= 24))
      throw std::runtime_error("unsupported fullwidth font");
    list.fill_text({p, size}, ink, text, font, em);
  }

  void draw(cgpui::PaintList& list, const cgpui::Element& item, std::istream& in) const {
    const auto box = item.layout_bounds().value();
    int rgb;
    if (!(in >> rgb) || rgb < 0 || rgb > 0xffffff ||
        item.grid_placement().writing_mode != cgpui::GridWritingMode::vertical_rl)
      throw std::runtime_error("invalid fullwidth label");
    const auto ink = cgpui::rgb(rgb >> 16, (rgb >> 8) & 255, rgb & 255);
    for (int col = 0; col < 2; ++col) {
      std::string run;
      if (!(in >> run) || run.size() != 3 || em * run.size() > box.size.height)
        throw std::runtime_error("invalid unbroken vertical run");
      const auto x = box.origin.x + box.size.width - col*pitch - std::ceil((pitch+size.width)/2);
      auto y = box.origin.y + std::floor((em-size.height)/2);
      for (char d : run) {
        glyph(list, d, {x, y}, ink);
        y += em;
      }
    }
  }

  void stream(std::ostream& out, const std::vector<cgpui::Element*>& nodes, std::istream& in) const {
    using namespace cgpui;
    PaintList labels, probes;
    for (std::size_t i = 1; i < nodes.size(); ++i) draw(labels, *nodes[i], in);
    for (char d = '0'; d <= '9'; ++d) glyph(probes, d, {}, rgb(0, 0, 0));
    out << " | " << size.width << ' ' << size.height;
    GlyphCache cache;
    for (const auto* list : {&labels, &probes}) {
      out << ' ' << list->commands().size();
      for (const auto& cmd : list->commands()) {
        if (cmd.kind != PaintCommandKind::text || cmd.clip_rect || cmd.metadata != PaintMetadata{})
          throw std::runtime_error("unexpected figure label command");
        out << ' ';
        grid_wpt::paint_glyphs(out, cmd.text, cache);
      }
    }
  }
};

} // namespace flex_wpt::panel_detail
