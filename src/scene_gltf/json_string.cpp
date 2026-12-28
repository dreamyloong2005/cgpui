#include "json_string_internal.hpp"
#include "json_internal.hpp"

#include <charconv>

namespace cgpui::scene3d::gltf {
namespace {

unsigned char next(std::string_view& input) {
  if (input.empty()) invalid("truncated JSON string");
  const auto byte = static_cast<unsigned char>(input.front());
  input.remove_prefix(1);
  return byte;
}

bool surrogate(std::uint32_t code) { return code >= 0xd800 && code <= 0xdfff; }

std::uint32_t hex_unit(std::string_view& input) {
  if (input.size() < 4) invalid("truncated JSON Unicode escape");
  std::uint32_t code = 0;
  const char* end = input.data() + 4;
  auto result = std::from_chars(input.data(), end, code, 16);
  if (result.ec != std::errc{} || result.ptr != end) invalid("invalid JSON Unicode escape");
  input.remove_prefix(4);
  return code;
}

void unicode_escape(std::string_view& input, std::string& out) {
  auto code = hex_unit(input);
  if (surrogate(code)) {
    if (code > 0xdbff || !input.starts_with("\\u")) invalid("unpaired JSON surrogate");
    input.remove_prefix(2);
    const auto low = hex_unit(input);
    if (low < 0xdc00 || low > 0xdfff) invalid("invalid JSON surrogate pair");
    code = 0x10000 + ((code - 0xd800) << 10) + low - 0xdc00;
  }
  if (code < 0x80) {
    out.push_back(static_cast<char>(code));
    return;
  }
  const unsigned count = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
  const unsigned prefix = count == 1 ? 0xc0 : count == 2 ? 0xe0 : 0xf0;
  out.push_back(static_cast<char>(prefix | (code >> (count * 6))));
  for (unsigned i = count; i > 0; --i)
    out.push_back(static_cast<char>(0x80 | ((code >> ((i - 1) * 6)) & 0x3f)));
}

void escape(std::string_view& input, std::string& out) {
  const auto byte = next(input);
  switch (byte) {
    case '"':
    case '/':
    case '\\': out.push_back(static_cast<char>(byte)); break;
    case 'b': out.push_back('\b'); break;
    case 'f': out.push_back('\f'); break;
    case 'n': out.push_back('\n'); break;
    case 'r': out.push_back('\r'); break;
    case 't': out.push_back('\t'); break;
    case 'u': unicode_escape(input, out); break;
    default: invalid("invalid JSON string escape");
  }
}

void utf8(std::string_view& input, std::string& out) {
  const auto start = input.data();
  const auto first = next(input);
  if (first < 0xc2 || first > 0xf4) invalid("invalid UTF-8 leading byte");
  const unsigned count = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
  std::uint32_t code = first & (0x3f >> count);
  for (unsigned i = 0; i < count; ++i) {
    const auto byte = next(input);
    if ((byte & 0xc0) != 0x80) invalid("invalid UTF-8 continuation byte");
    code = (code << 6) | (byte & 0x3f);
  }
  if ((count == 2 && code < 0x800) || (count == 3 && code < 0x10000) ||
      surrogate(code) || code > 0x10ffff)
    invalid("invalid UTF-8 scalar in JSON");
  out.append(start, count + 1);
}

} // namespace

std::string read_json_string(std::string_view& input, const std::stop_token& stop) {
  if (next(input) != '"') invalid("expected a quoted JSON string");
  std::string out;
  std::size_t units = 0;
  while (!input.empty()) {
    // UTF-8 and escapes consume variable byte counts; count scalars.
    if (++units % 1024 == 0) check_cancelled(stop);
    if (static_cast<unsigned char>(input.front()) >= 0x80) {
      utf8(input, out);
      continue;
    }
    const auto byte = next(input);
    if (byte < 0x20) invalid("unescaped control character in JSON string");
    if (byte == '"') return out;
    if (byte == '\\') escape(input, out);
    else out.push_back(static_cast<char>(byte));
  }
  invalid("unterminated JSON string");
}

} // namespace cgpui::scene3d::gltf
