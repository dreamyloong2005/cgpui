#pragma once

#include "cgpui/markdown/editor.hpp"
#include "model_cost.hpp"

namespace markdown_cost {

struct Stop {
  std::size_t caret, previous;
};

// Every timer starts before the distant selection. In particular, never
// verify the predecessor by moving before measuring a cold backspace.
inline bool actions(std::string_view label, std::string_view line, Stop far) {
  Samples left{}, roundtrip{}, erase{};
  const auto width = far.caret - far.previous;
  for (std::size_t i = 0; i < warmup + rounds; ++i) {
    cgpui::markdown::Editor editor;
    const auto at = [&](std::size_t pos) { return editor.head() == pos && editor.anchor() == pos; };
    if (!editor.reset(line)) return false;
    const auto start = Clock::now();
    if (!editor.select(far.caret, far.caret) || !editor.move(-1)) return false;
    const auto moved = Clock::now();
    if (!at(far.previous) || !editor.move(1)) return false;
    const auto returned = Clock::now();
    if (!at(far.caret) || editor.can_undo() || editor.document().source() != line) return false;

    // Use a fresh editor, not just a revision change with retained capacity.
    cgpui::markdown::Editor deletion;
    if (!deletion.reset(line)) return false;
    const auto begin = Clock::now();
    if (!deletion.select(far.caret, far.caret) || !deletion.backspace()) return false;
    const auto deleted = Clock::now();
    const auto result = deletion.document().source();
    if (deletion.head() != far.previous || deletion.anchor() != far.previous ||
        deletion.history_bytes() != width || result.size() != line.size() - width ||
        !result.starts_with(line.substr(0, far.previous)) || !result.ends_with(line.substr(far.caret)) ||
        !deletion.undo() || deletion.head() != far.caret || deletion.anchor() != far.caret ||
        deletion.can_undo() || !deletion.can_redo() || deletion.document().source() != line) return false;
    if (i >= warmup) {
      using namespace std::chrono;
      left[i - warmup] = duration_cast<nanoseconds>(moved - start).count();
      roundtrip[i - warmup] = duration_cast<nanoseconds>(returned - start).count();
      erase[i - warmup] = duration_cast<nanoseconds>(deleted - begin).count();
    }
  }
  std::cout << "cursor.cost scope=editor fixture=" << label << " bytes=" << line.size()
            << " far=" << far.caret << " near=0 warmup=" << warmup << " rounds=" << rounds;
  report("select_left", left);
  report("select_roundtrip", roundtrip);
  report("select_backspace", erase);
  std::cout << " source=verified\n";
  return true;
}

} // namespace markdown_cost
