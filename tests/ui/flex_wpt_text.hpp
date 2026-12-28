#pragma once
#include "grid_wpt_ahem.hpp"
#include "flex_wpt_inline_shift.hpp"
#include "flex_wpt_long_text.hpp"
#include "flex_wpt_blank_lines.hpp"
#include "flex_wpt_first_letter.hpp"
#include "flex_wpt_text_columns.hpp"

namespace flex_wpt {

// Keep the preferred CSS width separate from the longest word.
inline void preserve_run_width(cgpui::Style& style, cgpui::GridItemLimits& limits) {
  if (style.preferred_size.width <= 0) return;
  limits.width = cgpui::GridItemLimit{style.preferred_size.width};
  style.preferred_size.width = 0;
}

inline bool atom_field(std::string_view key) {
  return key.starts_with("font_") || key.starts_with("lines_") || key == "column_count" ||
         key == "inline_atom_em" || key == "atom_lines" || key == "atom_padding" || key == "atom_border" ||
         key == "legend_em" || key == "legend_inline_padding" || key == "fieldset_lines" ||
         key == "leading_lines" || key == "trailing_lines" || key == "line_clamp";
}

// Reuse the Grid native label shaper and test font. Only typographic
// advances and break opportunities are supplied, never final box sizes.
inline bool text_field(grid_wpt::Box& text, std::string_view key, float value) {
  if (!key.starts_with("text_") && !key.starts_with("word_") && key != "line_height" &&
      key != "space_width" && key != "min_content" && key != "max_content" &&
      key != "vertical" && key != "vertical_rl" && key != "sideways" &&
      key != "monospace" && key != "courier" && key != "sans_serif" &&
      key != "break_all" && key != "glyph_r" && key != "glyph_g" && key != "glyph_b" &&
      key != "italic" && key != "label_bold" && !atom_field(key) && !(key == "clip_word" && value == 1))
    return false;
  text.values[std::string(key)] = value;
  return true;
}

inline grid_wpt::Box measured_text(grid_wpt::Box run) {
  if (run.values.contains("inline_atom_em")) {
    if (run.get("column_count") || run.get("fieldset_lines")) return grid_wpt::atomic_metrics(run);
    const auto em = run.get("inline_atom_em");
    const auto lines = std::min(run.get("atom_lines"), run.get("line_clamp", 128));
    if (!(em > 0 && lines >= 1 && lines <= 128 && lines == std::floor(lines)))
      throw std::runtime_error("invalid atomic inline metrics");
    const float edge = run.get("atom_border") + run.get("atom_padding");
    const float first = edge + (run.get("vertical") ? em / 2 : em);
    return grid_wpt::baseline_box(run, em + 2 * edge, em * lines + 2 * edge, first, first + (lines - 1) * em);
  }
  if (run.values.contains("text_em")) {
    measure_label(run);
    if (run.values.contains("text_shift")) return shifted_inline(run);
    if (run.values.contains("text_blank_lines")) return blank_lines(std::move(run));
    if (run.get("text_nbsp")) run.values["word_0"] = run.values["min_content"] = run.get("space_width");
    std::vector<float> words;
    for (int i = 0; run.values.contains("word_" + std::to_string(i)); ++i) {
      if (run.get("text_break_" + std::to_string(i))) words.push_back(-2);
      words.push_back(run.get("word_" + std::to_string(i)));
    }
    if (std::ranges::find(words, -2) != words.end()) {
      float longest = 0, used = 0;
      for (std::size_t i = 0; i < words.size(); ++i) {
        run.values["word_" + std::to_string(i)] = words[i];
        if (words[i] == -2) used = 0;
        else used += (used ? run.get("space_width") : 0) + words[i];
        longest = std::max(longest, used);
      }
      run.values["max_content"] = longest;
    } else if (words.size() > 1) fit_words(run);
  }
  if (!run.values.contains("word_0") || !run.values.contains("line_height") ||
      !run.values.contains("max_content") || !run.values.contains("min_content"))
    throw std::runtime_error("incomplete text input");
  apply_first_letter(run);
  if (run.values.contains("text_column_count")) return balanced_label(run);
  return run;
}

} // namespace flex_wpt
