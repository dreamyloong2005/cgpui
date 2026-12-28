#include "../../src/markdown/line_window_internal.hpp"
#include "cgpui/markdown/editor.hpp"
#include "cgpui/ui/text_model.hpp"

#include <algorithm>
#include <iostream>
#include <random>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  namespace md = markdown::detail;
  // Independent byte stops across local restarts, pending joiners, RI
  // pairings and physical line breaks. Probe a cold editor at every byte.
  const std::string_view units[]{"汉", "字", "a", "👩🏽‍💻", "海\u0301", "𠀀", "🇦🇧", "🇨", "界", "\r\n",
                                 "☃️", "中", "a\u200d文", "海", "👋🏻", "\n", "語", "\r", "e", "𠀁"};
  std::string mixed;
  std::vector<std::size_t> stops{0};
  for (auto cluster : units) {
    mixed += cluster;
    stops.push_back(mixed.size());
  }
  for (std::size_t pos = 0; pos <= mixed.size(); ++pos) {
    markdown::Editor cold;
    CHECK(cold.reset(mixed));
    const auto here = std::ranges::lower_bound(stops, pos);
    CHECK(cold.select(pos, pos) == (*here == pos));
    if (*here != pos) {
      CHECK(cold.head() == 0 && cold.anchor() == 0);
      continue;
    }
    if (pos) CHECK(cold.move(-1) && cold.head() == here[-1] && cold.move(1) && cold.head() == pos);
    if (pos < mixed.size()) CHECK(cold.move(1, true) && cold.head() == here[1] && cold.anchor() == pos);
  }
  // Long clusters can force the two neighbours of a caret to compete.
  // Every fitting cluster must still be visible from at least one end.
  std::string marks = "e";
  for (int i = 0; i < 1919; ++i) marks += "\u0301";
  const std::string clusters[] = {marks, "海", "a", marks + "\u0301", marks.substr(0, 2001)};
  for (const auto& a : clusters) for (const auto& b : clusters) for (const auto& c : clusters) {
    const auto line = a + b + c;
    const std::size_t stops[]{0, a.size(), a.size() + b.size(), line.size()};
    std::size_t previous_end = 0;
    md::Crossings spans;
    for (auto pos : stops) {
      const auto range = md::line_window(line, pos);
      CHECK(range.begin <= pos && pos <= range.end && range.end - range.begin <= md::line_budget);
      CHECK(std::ranges::binary_search(stops, range.begin) && std::ranges::binary_search(stops, range.end));
      if (pos == a.size() + b.size() && b.size() <= md::line_budget)
        CHECK(previous_end >= pos || range.begin <= a.size());
      // When a direction junction has two visual sides, the upstream
      // caret must see the preceding cluster if it fits by itself.
      const auto prior = md::line_window(line, pos, &spans, true);
      CHECK(prior.begin <= pos && pos <= prior.end && prior.end - prior.begin <= md::line_budget);
      CHECK(std::ranges::binary_search(stops, prior.begin) && std::ranges::binary_search(stops, prior.end));
      if (pos) {
        const auto before = std::ranges::lower_bound(stops, pos)[-1];
        if (pos - before <= md::line_budget) CHECK(prior.begin <= before);
      }
      previous_end = range.end;
    }
  }
  std::string text;
  std::mt19937 random(0xC544);
  constexpr std::string_view atoms[] = {"b", "👩🏽‍💻", "🇧", "☃️", "🇨", "a", "👋", "e\u0301",
                                       "中", "🏿", "\u200d", "\u0300", "ش", "\ufe0f", "🇦"};
  for (int i = 0; i < 8000; ++i) {
    text += atoms[random() % std::size(atoms)];
    if (i == 3000) for (int j = 0; j < 4000; ++j) text += "🇦";
  }

  // Reference: whole-line TextModel walk plus the editor's skin tones.
  TextModel ref{text};
  ref.set_selection(0, 0);
  std::vector<std::size_t> full{0};
  while (ref.move_cursor_next()) {
    const auto rest = std::string_view(text).substr(ref.cursor());
    if (!rest.starts_with("🏿") && !rest.starts_with("🏽")) full.push_back(ref.cursor());
  }
  markdown::Editor e;
  CHECK(e.reset(text));
  std::vector<std::size_t> offsets, cached;
  md::Crossings spans;
  for (auto pos : full) {
    if (pos) CHECK(e.move(1) && e.head() == pos);
    if (random() % 33) continue;
    const auto slice = md::line_window(text, pos);
    CHECK(slice.begin <= pos && slice.end >= pos && slice.end - slice.begin <= md::line_budget);
    CHECK(std::ranges::binary_search(full, slice.begin) && std::ranges::binary_search(full, slice.end));
    md::index_near(text, 17, pos, offsets);
    CHECK(offsets.size() <= 2 * md::line_budget + 2 && std::ranges::binary_search(offsets, pos + 17));
    auto expected = std::ranges::lower_bound(full, offsets.front() - 17);
    for (auto offset : offsets) CHECK(expected != full.end() && *expected++ + 17 == offset);
  }
  for (auto it = full.rbegin(); it != full.rend(); ++it) {
    if (it != full.rbegin()) CHECK(e.move(-1));
    CHECK(e.head() == *it);
  }
  for (int i = 0; i < 100; ++i) {
    const auto byte = random() % text.size();
    md::index_near(text, 17, byte, offsets);
    md::index_near(text, 17, byte, cached, &spans);
    CHECK(cached == offsets && spans.size() <= text.size() / md::line_budget);
  }
  CHECK(!e.move(-1) && !e.can_undo());
  return 0;
}
