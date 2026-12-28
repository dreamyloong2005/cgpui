#include "../../src/markdown/line_window_internal.hpp"
#include "cgpui/markdown/editor.hpp"
#include "cgpui/ui/text_model.hpp"

#include <algorithm>
#include <iostream>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using cgpui::markdown::Editor;
namespace md = cgpui::markdown::detail;
constexpr std::string_view prefix = "L\r\n", suffix = "\r\nR\n";

// One forward walk over the *whole* physical line. Don't compute previous
// stops by walking backward from scratch for each random position.
std::vector<std::size_t> reference(const std::string& line) {
  cgpui::TextModel model(line);
  model.set_selection(0, 0);
  std::vector<std::size_t> stops{0};
  while (model.move_cursor_next()) {
    const auto rest = std::string_view(line).substr(model.cursor());
    if (rest.starts_with("🏻") || rest.starts_with("🏼") || rest.starts_with("🏽") ||
        rest.starts_with("🏾") || rest.starts_with("🏿")) continue;
    stops.push_back(model.cursor());
  }
  return stops;
}

bool check_line(Editor& editor, const std::string& line) {
  const auto& doc = editor.document();
  CHECK(doc.line_count() == 4 && doc.line(1) == line);
  CHECK(doc.source().starts_with(prefix) && doc.source().ends_with(suffix));
  const auto stops = reference(line);
  const auto base = prefix.size(), end = base + line.size();
  CHECK(stops.back() == line.size() && doc.line_start(1) == base && doc.line_start(2) == end + 2);
  CHECK(!editor.select(base - 1, base) && !editor.select(end, end + 1));
  CHECK(editor.select(base - 2, base - 2) && editor.move(1) && editor.head() == base);
  CHECK(editor.select(end + 2, end + 2) && editor.move(-1) && editor.head() == end);

  md::LineCheckpoints checkpoints;
  auto& spans = checkpoints.for_line(editor.revision(), base);
  const auto check = [&](std::size_t index) {
    const auto local = stops[index], pos = base + local;
    const auto previous = index ? base + stops[index - 1] : base - 2;
    const auto next = index + 1 < stops.size() ? base + stops[index + 1] : end + 2;
    CHECK(editor.select(pos, pos));
    CHECK(editor.move(1, true) && editor.anchor() == pos && editor.head() == next);
    if (next > pos + 1) {
      CHECK(!editor.select(pos + 1, pos));
      // The midpoint of an RI pair is valid UTF-8, but not a caret stop.
      CHECK(!editor.select(next, pos + (next - pos) / 2));
      CHECK(editor.anchor() == pos && editor.head() == next);
    }
    CHECK(editor.move(-1, true) && editor.head() == pos);
    CHECK(editor.move(-1) && editor.anchor() == previous && editor.head() == previous);
    CHECK(editor.move(1) && editor.head() == pos);
    const auto window = md::line_window(line, local);
    const auto cached = md::line_window(line, local, &spans);
    CHECK(window.begin == cached.begin && window.end == cached.end);
    CHECK(window.begin <= local && local <= window.end && window.end - window.begin <= md::line_budget);
    CHECK(std::ranges::binary_search(stops, window.begin) && std::ranges::binary_search(stops, window.end));
    return true;
  };
  // Check both ends, both sides of oversized clusters and local-index
  // seams, then jump between distant windows in a reproducible order.
  for (std::size_t i = 0; i < stops.size(); ++i)
    if (!i || i + 1 == stops.size() || stops[i] - stops[i - 1] != 8 || stops[i + 1] - stops[i] != 8)
      CHECK(check(i));
  for (std::size_t byte = md::line_budget; byte < line.size(); byte += md::line_budget) {
    const auto found = std::ranges::lower_bound(stops, byte);
    const auto index = static_cast<std::size_t>(found - stops.begin());
    CHECK(check(index) && check(index - 1));
  }
  std::mt19937 random(0x43555253);
  for (int n = 0; n < 48; ++n) CHECK(check(random() % stops.size()));
  CHECK(!spans.empty() && spans.size() <= line.size() / md::line_budget);
  std::size_t grid = 1;
  for (const auto span : spans) {
    const auto it = std::ranges::lower_bound(stops, span.begin);
    CHECK(it != stops.end() && *it == span.begin && it + 1 != stops.end() && it[1] == span.end);
    CHECK(span.begin < grid * md::line_budget && span.end >= grid * md::line_budget);
    grid = span.end / md::line_budget + 1;
  }
  CHECK(grid > line.size() / md::line_budget);
  CHECK(checkpoints.for_line(editor.revision(), base + 1).empty());
  (void)md::line_window(line, *std::ranges::lower_bound(stops, md::line_budget), &spans);
  CHECK(!spans.empty() && checkpoints.for_line(editor.revision() + 1, base + 1).empty());
  return true;
}

bool indicator_steps() {
  // A third consecutive RI proves the first pair ends there. Otherwise
  // an extension or joiner may still belong to the pair.
  const auto check = [](std::string_view first, std::string_view rest) {
    const auto text = "L" + std::string(first) + std::string(rest);
    const auto end = 1 + first.size();
    CHECK(md::next_cursor(text, 1) == end);
    Editor editor;
    CHECK(editor.reset(text) && editor.move(1) && editor.head() == 1);
    CHECK(editor.move(1) && editor.head() == end && editor.move(-1) && editor.head() == 1);
    CHECK(editor.move(1, true) && editor.anchor() == 1 && editor.head() == end);
    for (auto i = end - 1; i > 1; --i) CHECK(!editor.select(1, i));
    CHECK(editor.anchor() == 1 && editor.head() == end && editor.move(1));
    CHECK(editor.backspace() && editor.head() == 1 && editor.document().source() == "L" + std::string(rest));
    CHECK(editor.undo() && editor.anchor() == end && editor.head() == end && editor.document().source() == text);
    return true;
  };
  CHECK(check("🇦🇿", "🇦") && check("🇿🇦", ""));
  CHECK(check("🇦\u0301🇿", "🇦") && check("🇦🇿\U000E0100", "🇦"));
  CHECK(check("🇦🇿🏿", "🇦") && check("🇦🇿\u200d💻", "🇦"));
  CHECK(check("🇦\u200d🇧🇿", "🇦"));
  CHECK(check("\U0001F1E5", "🇦🇿") && check("🇦", "\U0001F1E5🇿"));
  CHECK(check("\U0001F200", "🇿🇦") && check("🇿", "\U0001F200🇦"));
  return true;
}

bool sparse_jump() {
  // Local restart is safe in the CJK prefix. A distant cluster to its
  // right must be reusable even if no earlier window has been indexed.
  std::string line;
  for (int i = 0; i < 16'384; ++i) line += "海";
  const auto start = line.size();
  line += "e";
  for (int i = 0; i < 262'144; ++i) line += "\u0301";
  const auto end = line.size();
  line += "z";
  md::Crossings spans;
  std::vector<std::size_t> offsets;
  for (auto pos : {start, start / 4, start, end}) {
    md::index_near(line, 0, pos, offsets, &spans);
    CHECK(std::ranges::binary_search(offsets, pos));
    CHECK(std::ranges::count(spans, start, &md::LineWindow::begin) == 1);
    CHECK(spans.back().end == end && std::ranges::is_sorted(spans, {}, &md::LineWindow::begin));
    const auto result = md::line_window(line, pos, &spans);
    CHECK(result.begin <= pos && pos <= result.end && result.end - result.begin <= md::line_budget);
  }
  return true;
}

bool run() {
  std::string line = "👋";
  for (int i = 0; i < 16'001; ++i) line += "🇦";
  // A ZWJ captures the first indicator. Pairing cannot be reconstructed
  // from a local count of consecutive indicators alone.
  line += "x\u200d🇽";
  for (int i = 0; i < 8'003; ++i) line += "🇧";
  const auto accent = line.size();
  line += "e";
  for (int i = 0; i < 6'000; ++i) line += "\u0301";
  const auto after = line.size();
  line += "海👩🏽\u200d💻☃️👋🏻👋🏼👋🏾👋🏿";
  for (int i = 0; i < 1'200; ++i) line += "\u200d💻";
  const auto base = prefix.size();
  const auto source = std::string(prefix) + line + std::string(suffix);
  Editor editor;
  CHECK(editor.reset(source) && check_line(editor, line));

  // Same-length replacement reverses the RI pairing throughout the run.
  // The new caret snaps past the first pair; undo restores the reverse selection.
  auto changed = line;
  changed.replace(0, 4, "🇵");
  const auto distant = base + 4 + 8 * 7'000;
  CHECK(editor.select(distant, distant));
  CHECK(editor.select(base + 4, base) && editor.replace("🇵"));
  CHECK(editor.head() == base + 8 && editor.anchor() == editor.head());
  CHECK(!editor.select(distant, distant) && check_line(editor, changed));
  CHECK(editor.undo() && editor.anchor() == base + 4 && editor.head() == base);
  CHECK(editor.select(distant, distant) && check_line(editor, line));
  CHECK(editor.redo() && editor.head() == base + 8 && !editor.select(distant, distant));
  CHECK(check_line(editor, changed) && editor.undo() && editor.document().source() == source);

  CHECK(editor.select(base + after, base + after) && editor.backspace());
  CHECK(editor.head() == base + accent && editor.document().line(1) == std::string(line).erase(accent, after - accent));
  CHECK(editor.undo() && editor.head() == base + after && editor.document().source() == source);
  CHECK(editor.move(-1) && editor.head() == base + accent && editor.erase_forward());
  CHECK(editor.undo() && editor.head() == base + accent && editor.document().source() == source);
  return true;
}
} // namespace

int main() { return indicator_steps() && sparse_jump() && run() ? 0 : 1; }
