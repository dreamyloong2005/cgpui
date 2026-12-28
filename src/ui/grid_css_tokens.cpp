#include "grid_css_internal.hpp"
#include "grid_css_escapes_internal.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <utility>

namespace cgpui::grid_css {
namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }

bool letter(char c) {
  return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         static_cast<unsigned char>(c) >= 128;
}

class Lexer {
 public:
  explicit Lexer(std::string_view text) : text_(text) {}

  std::vector<Token> run(std::size_t* last_end) {
    std::vector<Token> out;
    std::string closers;
    bool spaced = false, math = false;
    while (pos_ < text_.size()) {
      const auto start = pos_;
      const char c = ch();
      if (css_space(c)) {
        ++pos_;
        spaced = true;
        continue;
      } else if (c == '/' && ch(1) == '*') {
        const auto end = text_.find("*/", pos_ + 2);
        if (end == text_.npos) break; // CSS Syntax §4.3.2: discard through EOF.
        pos_ = end + 2;
        continue;
      }
      if (math && !spaced) throw Failure{start, "expected space after binary operator"};
      math = false;
      if (c == '"' || c == '\'') {
        ++pos_;
        auto value = name(c);
        if (ch() == c) ++pos_; // CSS Syntax §4.3.5: EOF also returns a string-token.
        out.push_back({Kind::string, start, std::move(value)});
      } else if (number_at(c == '+' || c == '-' ? 1 : 0)) {
        out.push_back(number());
      } else if (identifier()) {
        auto value = name();
        const bool function = ch() == '(';
        if (function) {
          ++pos_;
          closers += ')';
        }
        out.push_back({function ? Kind::function : Kind::ident, start, std::move(value)});
      } else {
        // Exclude signed numbers and hyphenated names, consumed above.
        math = c == '+' || c == '-';
        if (math && !spaced) throw Failure{start, "expected space before binary operator"};
        if (c == '(') closers += ')';
        else if (c == '[') closers += ']';
        else if (c == '{') closers += '}';
        else if (!closers.empty() && c == closers.back()) closers.pop_back();
        out.push_back({Kind::symbol, start, std::string(1, c)});
        ++pos_;
      }
      spaced = false;
      if (last_end) *last_end = pos_;
    }
    // CSS Syntax §§5.5.9–10: EOF terminates each open component value.
    // Keep explicit mismatches in the stream for grammar validation.
    for (auto i = closers.rbegin(); i != closers.rend(); ++i)
      out.push_back({Kind::symbol, text_.size(), std::string(1, *i)});
    return out;
  }

 private:
  char ch(std::size_t d = 0) const {
    return pos_ + d < text_.size() ? text_[pos_ + d] : '\0';
  }

  bool identifier() const {
    const auto start = [&](std::size_t i) {
      return letter(ch(i)) || ch(i) == '\\' || (!ch(i) && pos_ + i < text_.size());
    };
    return start(0) || (ch() == '-' && (start(1) || ch(1) == '-'));
  }

  bool number_at(int d) const {
    return digit(ch(d)) || (ch(d) == '.' && digit(ch(d + 1)));
  }

  std::string name(char quote = 0) {
    std::string s;
    while (pos_ < text_.size() && (!quote || ch() != quote)) {
      // CSS Syntax §3.3 replaces NUL before tokenization. Decode it here
      // instead of growing the source, so byte offsets stay accurate.
      if (!ch()) {
        s += "\uFFFD";
        ++pos_;
      } else if (ch() == '\\') {
        consume_escape(text_, pos_, s, quote != 0);
      } else {
        if (!quote && !letter(ch()) && !digit(ch()) && ch() != '-') break;
        if (ch() == '\r' || ch() == '\n' || ch() == '\f')
          throw Failure{pos_, "newline in string"};
        s.push_back(text_[pos_++]);
      }
    }
    return s;
  }

  Token number() {
    const auto start = pos_;
    bool integer = true;
    if (ch() == '+' || ch() == '-') ++pos_;
    while (digit(ch())) ++pos_;
    if (ch() == '.' && digit(ch(1))) {
      integer = false;
      ++pos_;
      while (digit(ch())) ++pos_;
    }
    if ((ch() == 'e' || ch() == 'E') &&
        (digit(ch(1)) || ((ch(1) == '+' || ch(1) == '-') && digit(ch(2))))) {
      integer = false;
      ++pos_;
      if (ch() == '+' || ch() == '-') ++pos_;
      while (digit(ch())) ++pos_;
    }
    const auto numeric = text_.substr(start, pos_ - start);
    float value = 0;
    const auto* end = numeric.data() + numeric.size();
    const auto* first = numeric.data() + (numeric.front() == '+');
    const auto result = std::from_chars(first, end, value);
    // Preserve integer spellings. A unitless <number> inside calc() can
    // also exceed the float range; distinguish overflow from underflow.
    if (result.ec == std::errc::result_out_of_range && ch() != '%' && !identifier()) {
      constexpr double limit = std::numeric_limits<float>::max();
      double wide = numeric.front() == '-' ? -limit : limit;
      if (!integer && std::from_chars(first, end, wide).ec != std::errc{})
        throw Failure{start, "number outside supported range"};
      value = static_cast<float>(std::clamp(wide, -limit, limit));
    } else if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value))
      throw Failure{start, "number outside supported range"};
    if (ch() == '%') {
      ++pos_;
      return {Kind::percent, start, {}, value};
    }
    if (identifier()) return {Kind::dimension, start, name(), value};
    return {Kind::number, start, std::string(numeric), value, integer};
  }

  std::string_view text_;
  std::size_t pos_ = 0;
};
} // namespace

std::vector<Token> tokenize(std::string_view source, std::size_t* last_end) {
  return Lexer(source).run(last_end);
}

} // namespace cgpui::grid_css
