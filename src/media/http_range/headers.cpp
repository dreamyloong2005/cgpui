#include "http_internal.hpp"

#include <algorithm>
#include <charconv>

namespace cgpui::media::http_range {
namespace {

bool same(std::string_view name, std::string_view lower) {
  return std::ranges::equal(name, lower, [](char a, char b) {
    return (a >= 'A' && a <= 'Z' ? a + ('a' - 'A') : a) == b;
  });
}

bool number(std::string_view text, std::uint64_t& value) {
  if (text.empty() || (text.size() > 1 && text.front() == '0')) return false;
  const auto end = text.data() + text.size();
  const auto parsed = std::from_chars(text.data(), end, value);
  return parsed.ec == std::errc{} && parsed.ptr == end;
}

bool range(std::string_view value, RangeReply& reply) {
  if (!value.starts_with("bytes ")) return false;
  value.remove_prefix(6);
  const auto dash = value.find('-'), slash = value.find('/');
  return dash < slash && slash != value.npos && number(value.substr(0, dash), reply.first) &&
         number(value.substr(dash + 1, slash - dash - 1), reply.last) &&
         number(value.substr(slash + 1), reply.total) && reply.first <= reply.last && reply.last < reply.total &&
         reply.last - reply.first == reply.written - 1;
}

bool visible(std::string_view text) {
  return std::ranges::all_of(text, [](char c) { return c >= ' ' && c <= '~'; });
}

} // namespace

std::string request_headers(std::uint64_t first, std::size_t count, std::string_view etag) {
  return "Range: bytes=" + std::to_string(first) + "-" + std::to_string(first + count - 1) +
         "\r\nIf-Match: " + std::string(etag) + "\r\nAccept-Encoding: identity\r\n";
}

Result<RangeReply> parse(std::string_view headers, std::size_t written, Content content) {
  constexpr auto bad = std::unexpected(Error::corrupt);
  if (!written || written > 65536 || headers.size() > max_headers || !headers.ends_with("\r\n\r\n") ||
      !headers.starts_with("HTTP/1.1 206 ")) return bad;
  const auto status = headers.find("\r\n");
  if (!visible(headers.substr(0, status))) return bad;
  headers.remove_prefix(status + 2);
  bool length = false, extent = false, encoding = false, type = false;
  RangeReply reply{.status = 206, .written = written, .etag = {}, .identity_encoding = true};
  while (headers != "\r\n") {
    const auto end = headers.find("\r\n");
    if (!end || end == headers.npos) return bad;
    const auto line = headers.substr(0, end);
    headers.remove_prefix(end + 2);
    const auto colon = line.find(':');
    if (!colon || colon == line.npos || !visible(line)) return bad;
    const auto name = line.substr(0, colon);
    if (!std::ranges::all_of(name, [](char c) {
          return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
        })) return bad;
    auto value = line.substr(colon + 1);
    while (value.starts_with(' ')) value.remove_prefix(1);
    while (value.ends_with(' ')) value.remove_suffix(1);
    if (same(name, "content-length")) {
      std::uint64_t count;
      if (length || !number(value, count) || count != written) return bad;
      length = true;
    } else if (same(name, "content-range")) {
      if (extent || !range(value, reply)) return bad;
      extent = true;
    } else if (same(name, "etag")) {
      if (!reply.etag.empty() || value.size() < 3 || value.size() > 128 ||
          !value.starts_with('"') || !value.ends_with('"')) return bad;
      reply.etag = value;
    } else if (same(name, "content-encoding")) {
      if (encoding || !same(value, "identity")) return bad;
      encoding = true;
    } else if (same(name, "content-type")) {
      const bool wave = same(value, "audio/wav") || same(value, "audio/x-wav") || same(value, "audio/wave");
      const bool avi = same(value, "video/x-msvideo") || same(value, "video/vnd.avi") || same(value, "video/avi");
      if (type || !((content == Content::wave && wave) || (content == Content::avi && avi))) return bad;
      type = true;
    } else if (same(name, "transfer-encoding") || same(name, "trailer") || same(name, "location")) return bad;
  }
  if (!length || !extent || !type || reply.etag.empty()) return bad;
  return reply;
}

} // namespace cgpui::media::http_range
