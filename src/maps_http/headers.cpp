#include "http_internal.hpp"

#include <algorithm>
#include <charconv>
#include <optional>

namespace cgpui::maps::http {
namespace {

using Text = std::string_view;

Text trim(Text text) {
  const auto begin = text.find_first_not_of(" \t");
  if (begin == text.npos) return {};
  return text.substr(begin, text.find_last_not_of(" \t") - begin + 1);
}

bool number(Text text, std::optional<unsigned>& out) {
  if (out || text.empty()) return false;
  unsigned parsed{};
  const auto end = text.data() + text.size();
  const auto result = std::from_chars(text.data(), end, parsed);
  if (result.ec != std::errc{} || result.ptr != end) return false;
  out = parsed;
  return true;
}

bool directives(Text value, std::optional<unsigned>& lifetime) {
  for (;;) {
    const auto comma = value.find(',');
    const auto token = trim(value.substr(0, comma));
    if (token.starts_with("max-age=")) {
      if (!number(token.substr(8), lifetime)) return false;
    } else if (token != "public" && token != "immutable") {
      return false; // No private, no-store, no-cache or ambiguous directives.
    }
    if (comma == value.npos) return true;
    value.remove_prefix(comma + 1);
  }
}

bool field_char(char c) {
  return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
}

} // namespace

// Deliberately a small static PNG service contract, not a general HTTP
// cache. Transport checks status; parse the final raw block once on both OSes.
bool cacheable(Text raw, std::size_t bytes, unsigned seconds) {
  if (!bytes || bytes > detail::max_tile_bytes || raw.size() > max_headers ||
      !raw.ends_with("\r\n\r\n")) return false;
  std::string text(raw);
  for (auto& c : text) {
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  }
  Text rest = text;
  bool status = false, png = false, encoding = false;
  std::optional<unsigned> length, age, lifetime;
  while (rest != "\r\n") {
    const auto end = rest.find("\r\n");
    if (!end || end == rest.npos) return false;
    const auto line = rest.substr(0, end);
    rest.remove_prefix(end + 2);
    if (std::ranges::any_of(line, [](unsigned char c) { return c != '\t' && (c < 32 || c > 126); }))
      return false;
    if (!status) {
      if (!line.starts_with("http/")) return false;
      status = true;
      continue;
    }
    const auto colon = line.find(':');
    const auto name = line.substr(0, colon);
    if (!colon || colon == line.npos || !std::ranges::all_of(name, field_char)) return false;
    const auto value = trim(line.substr(colon + 1));
    if (name == "content-type") {
      if (png || value != "image/png") return false;
      png = true;
    } else if (name == "content-encoding") {
      if (encoding || value != "identity") return false;
      encoding = true;
    } else if (name == "content-length") {
      if (!number(value, length)) return false;
    } else if (name == "cache-control") {
      if (!directives(value, lifetime)) return false;
    } else if (name == "age") {
      if (!number(value, age)) return false;
    } else if (name == "transfer-encoding" || name == "content-range" || name == "set-cookie" ||
               name == "vary" || name == "pragma") return false;
  }
  return png && length == bytes && lifetime && *lifetime >= seconds && age.value_or(0) <= *lifetime - seconds;
}

} // namespace cgpui::maps::http
