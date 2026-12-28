#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

struct Edge { Text prefix, word, suffix; };
struct Sample { std::string bytes; std::size_t left, right; };

bool same(const Document& actual, Text source) {
  Document full;
  if (actual.source() != source || !full.reset(source) || actual.line_count() != full.line_count() ||
      actual.blocks().size() != full.blocks().size()) return false;
  for (std::size_t row = 0; row < full.line_count(); ++row)
    if (actual.line_start(row) != full.line_start(row) || actual.line(row) != full.line(row)) return false;
  for (std::size_t i = 0; i < full.blocks().size(); ++i) {
    auto block = full.blocks()[i];
    block.id = actual.blocks()[i].id;
    if (!block.id || actual.blocks()[i] != block) return false;
  }
  return true;
}

// Build the source and endpoints from known words. No parser or formatting
// command is used to decide which marker, punctuation or blank to keep.
Sample sample(Edge first, Edge last, Text a, Text b, Text c, Text br, bool outer) {
  std::string source = "# before\r\n";
  const auto start = source.size();
  source.append(first.prefix).append(a);
  const auto left = outer && !first.prefix.empty() ? start : source.size();
  source.append(first.word).append(a).append(first.suffix).append(br);
  source.append(" \t\r\n> 009) [ ] \t").append(b).append("港 e\u0301").append(b).append("  \r");
  source.append(last.prefix).append(c).append(last.word);
  const auto end = source.size();
  source.append(c).append(last.suffix).append(br);
  const auto right = outer ? source.size() : end;
  source += "# after";
  return {std::move(source), left, right};
}

bool replay(const Sample& before, const Sample& after, Text marker, bool reverse) {
  Editor e;
  const auto& d = e.document();
  if (!e.reset(before.bytes) || !e.select(reverse ? before.right : before.left,
                                         reverse ? before.left : before.right)) return false;
  const auto tail = d.blocks().back().id;
  const auto revision = e.revision();
  const auto matches = [&](const Sample& sample) {
    return same(d, sample.bytes) && d.blocks().back().id == tail &&
           e.anchor() == (reverse ? sample.right : sample.left) && e.head() == (reverse ? sample.left : sample.right);
  };
  if (!e.toggle_marker(marker) || !matches(after)) {
    std::cerr << "marker=" << marker << " reverse=" << reverse << " [" << before.bytes << "]\n"
              << "expected [" << after.bytes << "] " << after.left << ':' << after.right
              << " actual [" << d.source() << "] " << e.anchor() << ':' << e.head() << '\n';
    return false;
  }
  const auto bytes = e.history_bytes();
  return bytes && e.revision() == revision + 1 && !e.can_redo() &&
         e.undo() && !e.can_undo() && matches(before) && e.history_bytes() == bytes &&
         e.redo() && !e.can_redo() && matches(after) && e.revision() == revision + 3;
}

bool reject(Text blocked, Text br, Text marker, bool reverse) {
  std::string source = "first";
  source.append(br).append(blocked).append(br).append("last");
  Editor e;
  const auto size = source.size();
  if (!e.reset(source) || !e.select(reverse ? size : 0, reverse ? 0 : size) ||
      !e.replace("draft") || !e.undo()) return false;
  const auto revision = e.revision();
  const auto bytes = e.history_bytes();
  return !e.toggle_marker(marker) && same(e.document(), source) && e.revision() == revision &&
         e.anchor() == (reverse ? size : 0) && e.head() == (reverse ? 0 : size) &&
         e.history_bytes() == bytes && !e.can_undo() && e.redo() && same(e.document(), "draft");
}
} // namespace

int main() {
  constexpr Edge edges[]{
      {"", "plain", ""}, {" \t", "👩🏽‍💻", "\t "}, {"  ######\t", "C#", " ###  "},
      {"> > ", "אבג", "\t"}, {"  - [x] ", "海湾", "  "}, {"2) ", "[港](u(x))", ""}};
  std::size_t accepted = 0, refused = 0;
  for (bool reverse : {false, true}) {
    for (Text marker : {"*", "**", "~~", "_", "__"}) {
      // A previously styled row may use the other spelling. In a mixed
      // range that row must not be rewritten or double wrapped.
      const Text alternate = marker == "*" ? "_" : marker == "_" ? "*" :
                             marker == "**" ? "__" : marker == "__" ? "**" : "~~";
      for (Text br : {"\n", "\r", "\r\n"}) {
        for (const auto& first : edges)
          for (const auto& last : edges)
            for (bool outer : {false, true})
              for (unsigned mask = 0; mask < 8; ++mask) {
                const Text a = mask & 1 ? alternate : "", b = mask & 2 ? marker : "", c = mask & 4 ? alternate : "";
                const auto changed = [&](Text old) { return mask == 7 ? Text{} : old.empty() ? marker : old; };
                const auto before = sample(first, last, a, b, c, br, outer);
                const auto after = sample(first, last, changed(a), changed(b), changed(c), br, outer);
                if (!replay(before, after, marker, reverse)) return 1;
                ++accepted;
              }
        for (Text blocked : {"```cpp\nraw\n```", "~~~\rraw\r~~~", "```open", "a|b\r\n---|---\r\nx|y"}) {
          if (!reject(blocked, br, marker, reverse)) {
            std::cerr << "expected rejection: " << blocked << " marker=" << marker << '\n';
            return 2;
          }
          ++refused;
        }
      }
      // Actual subranges on both edge lines, not just full row bodies.
      const Edge first{"# keep ", "海", " ##"}, last{"> ", "אב", " keep"};
      const auto before = sample(first, last, "", "", "", "\n", false);
      const auto after = sample(first, last, marker, marker, marker, "\n", false);
      if (!replay(before, after, marker, reverse) || !replay(after, before, marker, reverse)) return 3;
      accepted += 2;
    }
  }
  std::cout << "inline lines=" << accepted + refused << " accepted=" << accepted << " refused=" << refused << '\n';
  return 0;
}
