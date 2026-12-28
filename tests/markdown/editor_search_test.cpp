#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  cgpui::markdown::Editor e;
  const auto& d = e.document();
  const auto at = [&](std::size_t a, std::size_t b) { return e.anchor() == a && e.head() == b; };
  CHECK(!e.find_previous("x") && !e.replace_match("", "x") && !e.replace_all("", "x"));
  CHECK(!e.find_previous("") && !e.can_undo() && d.source().empty());

  // Literal punctuation and case, reversed selections, both wrap points.
  CHECK(e.reset("a.b A.B a.b a.b"));
  CHECK(e.find_previous("a.b") && at(12, 15));
  CHECK(e.find_previous("a.b") && at(8, 11));
  CHECK(e.select(11, 8) && e.find_previous("a.b") && at(0, 3));
  CHECK(e.find("a.b") && at(8, 11) && e.select(11, 8));
  CHECK(e.find("a.b") && at(12, 15) && e.find("a.b") && at(0, 3));
  CHECK(e.select(5, 5) && e.find_previous("A.B") && at(4, 7));
  CHECK(e.select(5, 5) && e.find("A.B") && at(4, 7));
  CHECK(!e.find_previous("a.*") && at(4, 7) && !e.can_undo());

  // Both replacement inputs can alias the string being edited. Rejection
  // must preserve a backwards selection and the pending redo transaction.
  CHECK(e.reset("潮 x x 后") && e.select(5, 4));
  CHECK(e.replace_match(d.source().substr(4, 1), d.source().substr(0, 3)));
  CHECK(d.source() == "潮 潮 x 后" && at(7, 7) && e.history_bytes() == 4);
  CHECK(e.undo() && at(5, 4) && d.source() == "潮 x x 后");
  CHECK(!e.replace_match("X", "y") && !e.replace_match("x ", "y"));
  CHECK(!e.replace_match("x", "\xed\xa0\x80") && !e.replace_all("x", "\xc0\x80"));
  CHECK(!e.replace_all("x", "x") && !e.replace_all("z", "x") && !e.find_previous("z"));
  CHECK(at(5, 4) && d.source() == "潮 x x 后" && !e.can_undo() && e.can_redo());
  CHECK(e.redo() && e.undo() && e.replace_all(d.source().substr(4, 1), d.source().substr(0, 3)) == 2);
  CHECK(d.source() == "潮 潮 潮 后" && at(11, 11) && !e.can_redo());
  CHECK(e.undo() && !e.can_undo() && at(5, 4) && e.redo() && at(11, 11));
  CHECK(e.find_previous("潮") && e.replace_match("潮", "") && d.source() == "潮 潮  后");
  CHECK(at(8, 8) && e.undo() && at(8, 11));

  const std::string mixed = "e\u0301 👩🏾‍💻 🇨🇳 潮\r\n尾";
  CHECK(e.reset(mixed) && e.select(3, 0));
  for (const auto* partial : {"", "e", "\u0301", "👩", "🏾", "💻", "🇨", "\r", "\n",
                              "\xe6", "\xbd\xae", "\xff"}) {
    CHECK(!e.find(partial) && !e.find_previous(partial));
    CHECK(!e.replace_all(partial, "x") && at(3, 0) && d.source() == mixed);
  }
  CHECK(e.find_previous("👩🏾‍💻") && e.replace_match("👩🏾‍💻", "海") && e.undo());
  CHECK(e.find("潮\r\n尾") && e.replace_all("潮\r\n尾", "a\nb") == 1);
  CHECK(d.source().ends_with("a\nb") && d.line_count() == 2 && e.undo() && d.source() == mixed);
  CHECK(e.replace_all("\r\n", "\n") == 1 && d.source().ends_with("潮\n尾") && e.undo());

  // An invalid grapheme boundary must not hide a valid overlapping start.
  CHECK(e.reset("x\u200daaa") && e.find("aa") && at(5, 7));
  CHECK(e.replace_all("aa", "b") == 1 && d.source() == "x\u200dab");
  CHECK(e.reset("aaa\u0301") && e.find_previous("aa") && at(0, 2));
  CHECK(e.replace_all("aa", "b") == 1 && d.source() == "ba\u0301");
  CHECK(e.reset("\rx\n") && e.replace_all("x", "") == 1 && d.source() == "\r\n");
  CHECK(at(2, 2) && e.undo() && d.source() == "\rx\n" && e.redo() && at(2, 2));
  CHECK(e.reset("👩🏾x💻") && e.replace_all("x", "\u200d") == 1 && d.source() == "👩🏾‍💻");
  CHECK(at(15, 15) && e.undo() && d.source() == "👩🏾x💻");

  // Do not rescan the replacement or consume overlapping matches.
  CHECK(e.reset("aaaaa") && e.select(3, 1) && e.replace_all("aa", "aaa") == 2);
  CHECK(at(6, 6) && d.source() == "aaaaaaa" && e.history_bytes() == 2);
  CHECK(e.undo() && at(3, 1) && e.replace_all("a", "") == 5);
  CHECK(d.source().empty() && at(0, 0) && e.undo() && d.source() == "aaaaa");

  // The limit includes gaps. The replacements alone would fit exactly.
  const std::string many(4095, 'x');
  CHECK(e.reset(many + " x") && e.select(1, 0) && e.replace("y") && e.undo());
  CHECK(!e.replace_all("x", std::string(4096, 'z')));
  CHECK(d.source() == many + " x" && at(1, 0) && !e.can_undo() && e.redo());

  // Dense matches on one Unicode line should share its grapheme index.
  std::string line, expected;
  for (int i = 0; i < 20'000; ++i) {
    line += "e\u0301e界";
    expected += "e\u0301海界";
  }
  CHECK(e.reset(line) && e.replace_all("e", "海") == 20'000 && d.source() == expected);
  CHECK(at(expected.size() - 3, expected.size() - 3) && e.undo() && d.source() == line);

  // A bounded local edit retains the untouched suffix IDs. A document-wide
  // edit spans all blocks but still takes exactly one undo and one redo.
  std::string large, changed;
  for (int i = 0; i < 10'000; ++i) {
    const auto suffix = std::to_string(i) + "\r\n";
    large += "# 潮 " + suffix;
    changed += "# Ocean " + suffix;
  }
  CHECK(e.reset(large) && d.blocks().size() == 10'000);
  const auto last = d.blocks().back().id;
  CHECK(e.replace_all("5000", "五千") == 1 && e.history_bytes() == 10);
  CHECK(d.blocks().back().id == last && d.parsed_blocks() <= 2 && e.undo());
  CHECK(e.find_previous("潮") && e.anchor() == large.rfind("潮"));
  CHECK(e.replace_all("潮", "Ocean") == 10'000 && d.source() == changed && d.blocks().size() == 10'000);
  const auto caret = changed.rfind("Ocean") + 5;
  CHECK(at(caret, caret) && e.undo() && !e.can_undo() && d.source() == large);
  CHECK(at(large.rfind("潮"), large.rfind("潮") + 3) && e.redo() && at(caret, caret));
  CHECK(d.source() == changed && !e.can_redo());
  return 0;
}
