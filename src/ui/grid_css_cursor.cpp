#include "grid_css_internal.hpp"
#include "grid_css_integer_internal.hpp"

#include <algorithm>
#include <charconv>
#include <limits>
#include <utility>

namespace cgpui::grid_css {

bool equal(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
    return (x >= 'A' && x <= 'Z' ? x + 32 : x) == y;
  });
}

bool custom_ident(const Token& token) {
  if (token.kind != Kind::ident) return false;
  for (const char* excluded : {"initial", "inherit", "unset", "revert", "revert-layer",
                               "default", "span", "auto"}) {
    if (equal(token.text, excluded)) return false;
  }
  return true;
}

Cursor::Cursor(std::span<const Token> tokens, std::size_t end, GridCssContext ctx)
    : context(ctx), tokens_(tokens), end_(end) {}

bool Cursor::empty() const { return tokens_.empty(); }
std::span<const Token> Cursor::remaining() const { return tokens_; }
bool Cursor::at(Kind k) const { return !empty() && peek().kind == k; }

bool Cursor::is(std::string_view keyword) const {
  return at(Kind::ident) && equal(peek().text, keyword);
}

bool Cursor::has_strings() const {
  return std::ranges::any_of(tokens_, [](const Token& t) { return t.kind == Kind::string; });
}

const Token& Cursor::peek() const {
  if (empty()) fail("unexpected end of value");
  return tokens_.front();
}

const Token& Cursor::next() {
  const auto& token = peek();
  tokens_ = tokens_.subspan(1);
  return token;
}

bool Cursor::take(std::string_view keyword) {
  if (!is(keyword)) return false;
  next();
  return true;
}

bool Cursor::accept(char symbol) {
  if (!at(Kind::symbol) || peek().text.front() != symbol) return false;
  next();
  return true;
}

void Cursor::expect(char symbol) {
  if (!accept(symbol)) fail("expected '" + std::string(1, symbol) + "'");
}

void Cursor::finish() const {
  if (!empty()) fail("unexpected token");
}

void Cursor::fail(std::string message) const {
  throw Failure{empty() ? end_ : tokens_.front().offset, std::move(message)};
}

namespace {
// CSS Values §5: distinguish an implementation limit from a restriction
// in the grammar. Parse the original digits, not a float near INT_MAX.
int read_integer(Cursor& in, bool clamp) {
  if (in.at(Kind::function)) return math_integer(in);
  if (!in.at(Kind::number) || !in.peek().integer) in.fail("expected integer");
  const auto& value = in.peek().text;
  int result = 0;
  const auto* end = value.data() + value.size();
  const auto parsed = std::from_chars(value.data() + (value.front() == '+'), end, result);
  if (clamp && parsed.ec == std::errc::result_out_of_range) {
    result = value.front() == '-' ? std::numeric_limits<int>::min() : std::numeric_limits<int>::max();
  } else if (parsed.ec != std::errc{} || parsed.ptr != end) in.fail("integer outside supported range");
  in.next();
  return result;
}
} // namespace

int Cursor::integer() { return read_integer(*this, false); }
int clamped_integer(Cursor& in) { return read_integer(in, true); }

std::string Cursor::name() {
  if (!custom_ident(peek())) fail("expected grid identifier");
  return next().text;
}

} // namespace cgpui::grid_css
