#include "http_internal.hpp"

#include <algorithm>
#include <charconv>

namespace cgpui::media::http_range {
namespace {

bool letter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool label_char(char c) {
  return letter(c) || (c >= '0' && c <= '9') || c == '-';
}

bool domain(std::string_view name) {
  if (name.size() > 253 || !name.contains('.')) return false;
  for (;;) {
    const auto dot = name.find('.');
    const auto label = name.substr(0, dot);
    if (label.empty() || label.size() > 63 || label.front() == '-' || label.back() == '-' ||
        !std::ranges::all_of(label, label_char)) return false;
    if (dot == name.npos) return std::ranges::all_of(label, letter);
    name.remove_prefix(dot + 1);
  }
}

bool resource(std::string_view path) {
  if (path.empty() || !path.starts_with('/')) return false;
  do {
    path.remove_prefix(1);
    const auto slash = path.find('/');
    const auto part = path.substr(0, slash);
    if (part.empty() || part == "." || part == ".." ||
        !std::ranges::all_of(part, [](char c) { return label_char(c) || c == '_' || c == '.'; })) return false;
    if (slash == path.npos) return true;
    path.remove_prefix(slash);
  } while (!path.empty());
  return false;
}

} // namespace

Result<Endpoint> endpoint(std::string_view url, HttpRangeAccess access, Content content) {
  constexpr std::string_view https = "https://", fixture = "http://127.0.0.1:";
  if (content != Content::wave && content != Content::avi) return std::unexpected(Error::unsupported);
  const bool tls = access == HttpRangeAccess::https;
  if (!tls && access != HttpRangeAccess::loopback_test) return std::unexpected(Error::unavailable);
  const auto prefix = tls ? https : fixture;
  if (url.size() > 2048 || !url.starts_with(prefix)) return std::unexpected(Error::unsupported);
  url.remove_prefix(prefix.size());
  const auto slash = url.find('/');
  if (slash == url.npos || !resource(url.substr(slash))) return std::unexpected(Error::unsupported);
  const auto authority = url.substr(0, slash);
  unsigned port = 443;
  if (tls) {
    if (!domain(authority)) return std::unexpected(Error::unsupported);
  } else {
    const auto end = authority.data() + authority.size();
    const auto parsed = std::from_chars(authority.data(), end, port);
    if (parsed.ec != std::errc{} || parsed.ptr != end || authority.front() == '0' || port < 1024 || port > 65535)
      return std::unexpected(Error::unsupported);
  }
  return Endpoint{tls ? std::string(authority) : "127.0.0.1", std::string(url.substr(slash)), port, tls, content};
}

} // namespace cgpui::media::http_range
