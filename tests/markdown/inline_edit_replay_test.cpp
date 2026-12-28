#include "cgpui/markdown/editor.hpp"
#include "cgpui/markdown/inline.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <utility>

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

// Expand the public projection to one entry per displayed byte. A selection
// is identified by both visible offsets, not by finding its (possibly
// repeated) text in the result. Destination boundaries survive run splits.
struct Page {
  std::string text;
  std::vector<unsigned> styles;
  std::vector<std::pair<std::size_t, Text>> destinations;
  std::size_t first{}, last{};
};

Page read(Text source, std::size_t left, std::size_t right) {
  Page page;
  std::size_t url = 0;
  for (const auto& span : parse_inline(source)) {
    if (span.url_begin && span.url_begin != url)
      page.destinations.emplace_back(page.text.size(), source.substr(span.url_begin, span.url_end - span.url_begin));
    url = span.url_begin;
    const unsigned style = span.bold + 2U * span.italic + 4U * span.strike +
                           8U * span.code + 16U * span.image + 32U * span.link;
    page.text.append(source.substr(span.begin, span.end - span.begin));
    page.styles.insert(page.styles.end(), span.end - span.begin, style);
    for (auto at = span.begin; at < span.end; ++at) {
      page.first += at < left;
      page.last += at < right;
    }
  }
  return page;
}

bool changed_only_target(const Page& before, const Page& after, Text marker) {
  const auto left = before.first, right = before.last;
  if (before.text != after.text || before.destinations != after.destinations ||
      left == right || left != after.first || right != after.last) return false;
  const unsigned mask = marker == "~~" ? 4 : marker == "*" || marker == "_" ? 2 : 1;
  const bool remove = std::all_of(before.styles.begin() + left, before.styles.begin() + right,
                                  [mask](unsigned style) { return (style & mask) != 0; });
  auto start = left, stop = right;
  while (start && Text(" \t").contains(before.text[start - 1])) --start;
  while (stop < before.text.size() && Text(" \t").contains(before.text[stop])) ++stop;
  for (std::size_t i = 0; i < before.text.size(); ++i) {
    const auto delta = before.styles[i] ^ after.styles[i];
    if ((delta & ~mask) || (delta && (i < start || i >= stop))) return false;
    if (left <= i && i < right && bool(after.styles[i] & mask) == remove) return false;
  }
  return true;
}

bool replay(Text frame, Text body, Text marker, bool reverse, std::size_t& accepted) {
  const auto left = frame.find('@'), right = left + body.size();
  std::string initial(frame);
  initial.replace(left, 1, body);
  const auto a = reverse ? right : left, b = reverse ? left : right;
  Editor e;
  const auto& doc = e.document();
  // A failed operation must leave a real pre-existing redo branch intact.
  if (!e.reset(initial) || !e.select(a, b) || !e.replace("temporary") || !e.undo()) return false;
  const auto revision = e.revision(), bytes = e.history_bytes();
  const auto original = [&] {
    return doc.source() == initial && e.anchor() == a && e.head() == b && !e.can_undo() && e.can_redo();
  };
  if (!original()) return false;
  const bool required = body == "海" && (frame == "@" ||
      (marker == "*" && (frame == "**a @**" || frame == "***@* b**" || frame == "**@**")));
  if (!e.toggle_marker(marker)) {
    auto branch = initial;
    branch.replace(left, body.size(), "temporary");
    return !required && original() && e.revision() == revision && e.history_bytes() == bytes &&
           e.redo() && doc.source() == branch;
  }
  ++accepted;
  const auto c = e.anchor(), d = e.head();
  const std::string edited(doc.source());
  if (edited == initial || !e.history_bytes() || e.can_redo() || e.revision() != revision + 1 ||
      c == d || (c > d) != reverse || !e.select(c, d)) return false;
  if (!changed_only_target(read(initial, left, right), read(edited, std::min(c, d), std::max(c, d)), marker))
    return false;
  return e.undo() && original() && e.redo() && !e.can_redo() && e.revision() == revision + 3 &&
         doc.source() == edited && e.anchor() == c && e.head() == d;
}
} // namespace

int main() {
  constexpr Text frames[]{
      "@", "a @ z", "a@z", "海@海", "**@**", "*@*", "***@***", "~~@~~", "_@_", "__@__", "___@___",
      "**a @**", "**@ z**", "*a @*", "*@ z*", "**a @ z**", "**a@z**", "~~a\t@ z~~",
      "***@* b**", "***@** b*", "*a **@***", "**a *@***", "**a** @ **b**", "*a*@*b*",
      "~~**@**~~", "_~~@~~_", "[**@**](x(y))", "![a @ b](x.png)", "[x](@)", "[x](u)@[x](u)",
      "`@`", "``a @ b``", R"(\*@\*)", "prefix ***@*", "a **@*** z", "a_@_b"};
  constexpr Text bodies[]{
      "海", "a", "a b", " a", "a ", "a\tb", "e\u0301", "👩🏾‍💻", "🇨🇳", "אבג", "海海", "a **海**",
      "*x*", "**x**", "***x***", "~~z~~", "_a_", "__a__", "**a *b***", "***a** b*", "a *b* c",
      R"(\*a\*)", R"(a\\b)", "[a](x)", "![x](a(b))", "[*a*](u)", "`*x*`", "x*", "**a", "___x"};
  std::size_t total = 0, accepted = 0;
  for (auto frame : frames)
    for (auto body : bodies)
      for (Text marker : {"**", "*", "_", "__", "~~"})
        for (bool reverse : {false, true}) {
          ++total;
          if (!replay(frame, body, marker, reverse, accepted)) {
            std::cerr << "case=" << total << " frame=[" << frame << "] body=[" << body
                      << "] marker=" << marker << " reverse=" << reverse << '\n';
            return 1;
          }
        }
  std::cout << "inline edits=" << total << " accepted=" << accepted << " refused=" << total - accepted << '\n';
  return total >= 10'000 && accepted && accepted < total ? 0 : 2;
}
