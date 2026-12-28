#include "cgpui/ui/text_model.hpp"

#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

// The delete and commit callbacks can be separate even in one IME batch.
// Unlike a completed Backspace, the intermediate cursor is a byte splice.
bool replace(std::string left, std::string right, bool absorbs_mark) {
  const auto joined = left + right;
  const auto old = left + "X" + right;
  const auto replacement = left + "Y" + right;
  const auto at = left.size();
  for (bool preedit : {true, false}) {
    for (bool backward : {true, false}) {
      const auto start = at + (backward ? 1 : 0);
      TextModel m(old);
      m.set_selection(start, start);
      if (preedit) m.set_composition_text("draft");
      CHECK(m.delete_surrounding_text(backward ? 1 : 0, backward ? 0 : 1));
      CHECK(m.text() == joined && m.cursor() == at && m.has_composition() == preedit);
      m.set_composition_text("Y");
      m.commit_composition();
      CHECK(!m.has_composition() && m.text() == replacement);
      CHECK(m.cursor() == (absorbs_mark ? replacement.size() : at + 1));
      CHECK(m.undo());
      if (!preedit) CHECK(m.text() == joined && m.cursor() == at && m.undo());
      CHECK(m.text() == old && m.cursor() == start && !m.can_undo());
      CHECK(m.redo());
      if (!preedit) CHECK(m.redo());
      CHECK(m.text() == replacement && !m.can_redo());
    }
  }
  TextModel cancel(old);
  cancel.set_selection(at + 1, at + 1);
  cancel.set_composition_text("draft");
  CHECK(cancel.delete_surrounding_text(1, 0));
  cancel.cancel_composition();
  CHECK(cancel.text() == joined && cancel.cursor() == joined.size() && !cancel.has_composition());
  CHECK(cancel.undo() && cancel.text() == old && cancel.redo() && cancel.cursor() == joined.size());
  CHECK(cancel.backspace() && cancel.text().empty());
  return true;
}
} // namespace

int main() {
  return replace("\r", "\n", false) && replace("🇦", "🇧", false) &&
         replace("\u0712", "\u0730", true) && replace("\U0001e92a", "\U0001e944", true) ? 0 : 1;
}
