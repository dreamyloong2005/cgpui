#include "grid_css_escapes_internal.hpp"
#include "grid_css_internal.hpp"

namespace cgpui::grid_css {
namespace {
int hex(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

void utf8(std::string& s, unsigned code) {
  if (!code || code > 0x10ffff || (code >= 0xd800 && code < 0xe000)) code = 0xfffd;
  if (code < 128) {
    s.push_back(static_cast<char>(code));
    return;
  }
  const int extra = code < 2048 ? 1 : code < 65536 ? 2 : 3;
  s.push_back(static_cast<char>((0xff << (7 - extra)) | (code >> (6 * extra))));
  for (int n = extra - 1; n >= 0; --n)
    s.push_back(static_cast<char>(0x80 | ((code >> (6 * n)) & 63)));
}
} // namespace

void consume_escape(std::string_view source, std::size_t& pos, std::string& out, bool quoted) {
  // CSS Syntax §§4.3.5, 4.3.7: a final backslash is ignored in a
  // string, but contributes a replacement character in an identifier.
  if (++pos == source.size()) {
    if (!quoted) out += "\uFFFD";
    return;
  }
  const char c = source[pos];
  if (c == '\r' || c == '\n' || c == '\f') {
    if (!quoted) throw Failure{pos, "newline in identifier"};
  } else if (hex(c) >= 0) {
    unsigned code = 0;
    for (int n = 0; n < 6 && pos < source.size(); ++n, ++pos) {
      const int digit = hex(source[pos]);
      if (digit < 0) break;
      code = code * 16 + digit;
    }
    utf8(out, code);
    if (pos == source.size() || !css_space(source[pos])) return;
  } else {
    if (!c) out += "\uFFFD";
    else out.push_back(c);
    ++pos;
    return;
  }
  // Preprocessing treats CRLF as one character, not two.
  if (source[pos] == '\r' && pos + 1 < source.size() && source[pos + 1] == '\n') ++pos;
  ++pos;
}

} // namespace cgpui::grid_css
