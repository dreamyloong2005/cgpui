#include "inline_delimiters_internal.hpp"

namespace cgpui::markdown::detail {
namespace {
using Positions = std::vector<std::size_t>;
using View = std::string_view;
constexpr auto none = View::npos;

bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
bool word(char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
} // namespace

bool inline_escape(View s, std::size_t i) {
  if (s[i] != '\\' || i + 1 == s.size()) return false;
  const auto c = s[i + 1];
  return c >= '!' && c <= '~' && !word(c);
}

std::size_t inline_run(View s, std::size_t i) {
  auto end = i + 1;
  while (end < s.size() && s[end] == s[i]) ++end;
  return end - i;
}

namespace {
// Index matching runs and destinations once, so even repeated failed
// openers never search the remainder of the paragraph.
void atoms(View s, Positions& mate) {
  Positions next;
  for (auto end = s.size(); end;) {
    auto i = end - 1;
    if (s[i] == '`') {
      while (i && s[i - 1] == '`') --i;
      const auto n = end - i;
      if (next.size() <= n) next.resize(n + 1, none);
      mate[i] = next[n];
      if (n > 1) mate[i + 1] = next[n - 1]; // first tick may be escaped
      next[n] = i;
    }
    end = i;
  }
  Positions parens;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (inline_escape(s, i)) ++i;
    else if (space(s[i])) parens.clear();
    else if (s[i] == '(') parens.push_back(i);
    else if (s[i] == ')' && !parens.empty()) {
      mate[parens.back()] = i;
      parens.pop_back();
    }
  }
  auto label = none;
  for (std::size_t i = 0; i < s.size();) {
    if (inline_escape(s, i)) { i += 2; continue; }
    if (s[i] == '`') {
      i = (mate[i] == none ? i : mate[i]) + inline_run(s, i);
      continue;
    }
    if (s[i] == '[') label = i;
    if (s[i] == ']' && label != none) {
      if (i > label + 1 && i + 1 < s.size() && s[i + 1] == '(' &&
          mate[i + 1] != none && mate[i + 1] > i + 2) {
        mate[label] = i;
        i = mate[i + 1];
      }
      label = none;
    }
    ++i;
  }
}

struct Opener {
  std::size_t start, width, tentative = none;
};

void pair_bytes(Positions& mate, std::size_t start, std::size_t close, std::size_t width) {
  for (std::size_t j = 0; j < width; ++j) {
    mate[start + j] = close + width - 1 - j;
    mate[close + width - 1 - j] = start + j;
  }
}

void finish(Positions& mate, const Opener& open, std::size_t close) {
  pair_bytes(mate, open.start, close, open.width);
  if (open.tentative != none) pair_bytes(mate, open.start + open.width, open.tentative, 3 - open.width);
}

bool match(View s, Positions& mate, std::vector<Opener>& stack,
           std::size_t base, std::size_t i, std::size_t n) {
  if (stack.size() == base || s[stack.back().start] != s[i] || space(s[i - 1])) return false;
  auto& top = stack.back();
  if (top.width == n) {
    finish(mate, top, i);
  } else if (top.width == 3) {
    // ***a** b* or ***a* b**. Keep the first close speculative until
    // the remaining one or two bytes close too. No rollback scan.
    top.width -= n;
    top.tentative = i;
    return true;
  } else if (n == 3) {
    // **a *b*** or *a **b***. Never borrow a delimiter outside this label.
    if (stack.size() > base + 1 && s[stack[stack.size() - 2].start] == s[i] &&
        stack[stack.size() - 2].width + top.width == 3) {
      finish(mate, top, i);
      finish(mate, stack[stack.size() - 2], i + top.width);
      stack.pop_back();
    } else if (top.tentative != none) pair_bytes(mate, top.start, i, 3); // ***a** z***
    else return false;
  } else return false;
  stack.pop_back();
  return true;
}

void emphasis(View s, Positions& mate) {
  std::vector<Opener> stack;
  std::size_t label_end = none, base = 0;
  for (std::size_t i = 0; i < s.size();) {
    const char c = s[i];
    if (i == label_end) {
      i = mate[i + 1] + 1;
      stack.resize(base);
      base = 0;
    } else if (inline_escape(s, i)) i += 2;
    else if (c == '`') i = (mate[i] == none ? i : mate[i]) + inline_run(s, i);
    else if (c == '[' && mate[i] != none) {
      label_end = mate[i++];
      base = stack.size(); // label delimiters cannot close surrounding emphasis
    } else if (c == '*' || c == '_' || c == '~') {
      const auto n = inline_run(s, i);
      const auto end = i + n;
      const bool internal = c == '_' && i && end < s.size() && word(s[i - 1]) && word(s[end]);
      if (!internal && (c == '~' ? n == 2 : n <= 3)) {
        if (!match(s, mate, stack, base, i, n) && end < s.size() && !space(s[end]))
          stack.push_back({i, n});
      }
      i = end;
    } else ++i;
  }
}
} // namespace

Positions inline_mates(View s) {
  Positions mate(s.size(), none);
  atoms(s, mate);
  emphasis(s, mate);
  return mate;
}

std::size_t inline_width(View s, const Positions& mate, std::size_t i) {
  if (i >= s.size() || s.size() != mate.size() || mate[i] == none) return 0;
  std::size_t width = 1;
  while (width < 3 && width <= mate[i] && i + width < s.size() &&
         s[i + width] == s[i] && mate[i + width] == mate[i] - width) ++width;
  return width;
}
} // namespace cgpui::markdown::detail
