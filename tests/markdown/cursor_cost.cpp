// Model only. --edits times jumps after modifying a line; --transactions
// includes the edit and index maintenance through the same distant jump.
#include "cgpui/markdown/editor.hpp"
#include "cursor_action_cost.hpp"
#include "model_cost.hpp"

#include <string>

namespace {
using namespace markdown_cost;
using cgpui::markdown::Editor;

enum class Mode { navigation, edits, transactions, actions };

bool run(std::string_view label, const std::string& line, Stop near, Stop far, Mode mode) {
  if (mode == Mode::actions) return actions(label, line, far);
  Samples first{}, second{}, insert{}, undo{};
  for (std::size_t i = 0; i < warmup + rounds; ++i) {
    Editor editor;
    if (!editor.reset(line)) return false;
    const auto landed = [&](Stop s) {
      return editor.head() == s.caret && editor.anchor() == s.caret && editor.move(-1) &&
             editor.head() == s.previous && editor.move(1) && editor.head() == s.caret;
    };
    const auto jump = [&](Stop s, Samples* samples) {
      const auto start = Clock::now();
      const bool selected = editor.select(s.caret, s.caret);
      const auto finish = Clock::now();
      if (samples && i >= warmup)
        (*samples)[i - warmup] = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count();
      return selected && landed(s);
    };
    const auto change = [&](bool inverse, Stop stop, Samples& action, Samples& total) {
      const auto start = Clock::now();
      const bool changed = inverse ? editor.undo() : editor.replace("x");
      const auto committed = Clock::now();
      const auto head = editor.head(), anchor = editor.anchor();
      const bool selected = editor.select(stop.caret, stop.caret);
      const auto finish = Clock::now();
      if (!changed || head != (inverse ? 0u : 1u) || anchor != head) return false;
      if (i >= warmup) {
        action[i - warmup] = std::chrono::duration_cast<std::chrono::nanoseconds>(committed - start).count();
        total[i - warmup] = std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start).count();
      }
      return selected && landed(stop);
    };
    if (mode == Mode::navigation) {
      if (!jump(far, &first) || !jump(near, nullptr) || !jump(far, &second)) return false;
    } else {
      const Stop shifted{far.caret + 1, far.previous + 1};
      if (!jump(far, nullptr) || !editor.select(0, 0)) return false;
      if (mode == Mode::edits) {
        if (!editor.replace("x") || editor.head() != 1) return false;
      } else if (!change(false, shifted, insert, first)) return false;
      if (editor.history_bytes() != 1 || !editor.can_undo() || editor.can_redo() ||
          !editor.document().source().starts_with('x') || editor.document().source().substr(1) != line) return false;
      if (mode == Mode::edits) {
        if (!jump(shifted, &first) || !editor.undo() || editor.head() || editor.anchor() ||
            !editor.can_redo() || !jump(far, &second)) return false;
      } else if (!change(true, far, undo, second) || !editor.can_redo()) return false;
    }
    if (editor.can_undo() || editor.document().source() != line) return false;
  }
  std::cout << "cursor.cost scope=editor fixture=" << label << " bytes=" << line.size()
            << " far=" << far.caret << " near=" << (mode == Mode::navigation ? near.caret : 0)
            << " warmup=" << warmup << " rounds=" << rounds;
  if (mode == Mode::transactions) {
    report("insert", insert);
    report("insert_jump", first);
    report("undo", undo);
    report("undo_jump", second);
  } else {
    report(mode == Mode::edits ? "after_insert" : "cold", first);
    report(mode == Mode::edits ? "after_undo" : "revisit", second);
  }
  std::cout << " source=verified\n";
  return true;
}

std::string repeat(std::string_view atom, std::size_t count) {
  std::string result;
  result.reserve(atom.size() * count);
  for (std::size_t i = 0; i < count; ++i) result += atom;
  return result;
}

bool uniform(std::string_view label, std::string_view cluster, Mode mode) {
  const auto count = (1u << 20) / cluster.size();
  const auto near = count / 8 * cluster.size(), far = 7 * near;
  return run(label, repeat(cluster, count), {near, near - cluster.size()}, {far, far - cluster.size()}, mode);
}

bool oversized(std::string_view label, std::string_view extension, Mode mode) {
  const auto cluster = "e" + repeat(extension, (1u << 19) / extension.size());
  const auto start = cluster.size() + 8192;
  const auto line = cluster + std::string(8192, 'x') + cluster + 'z';
  return run(label, line, {cluster.size(), 0}, {start + cluster.size(), start}, mode);
}

bool sparse(Mode mode) {
  const auto prefix = repeat("海", 16'384);
  const auto at = prefix.size(), near = at / 4;
  return run("sparse", prefix + "e" + repeat("\u0301", 262'144) + "z",
             {near, near - 3}, {at, at - 3}, mode);
}
} // namespace

int main(int argc, char** argv) {
  auto mode = Mode::navigation;
  if (argc == 2 && std::string_view(argv[1]) == "--edits") mode = Mode::edits;
  else if (argc == 2 && std::string_view(argv[1]) == "--transactions") mode = Mode::transactions;
  else if (argc == 2 && std::string_view(argv[1]) == "--actions") mode = Mode::actions;
  else if (argc != 1) return 2;
  return uniform("cjk", "海", mode) && uniform("indicators", "🇦🇧", mode) &&
         oversized("marks", "\u0301", mode) && oversized("joiners", "\u200d💻", mode) && sparse(mode) ? 0 : 1;
}
