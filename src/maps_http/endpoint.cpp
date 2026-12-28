#include "http_internal.hpp"

#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace cgpui::maps::http {
namespace {

bool letter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool label_char(char c) {
  return letter(c) || (c >= '0' && c <= '9') || c == '-';
}

bool hostname(std::string_view name) {
  if (name.empty() || name.size() > 253 || !name.contains('.')) return false;
  for (;;) {
    const auto dot = name.find('.');
    const auto label = name.substr(0, dot);
    if (label.empty() || label.size() > 63 || label.front() == '-' || label.back() == '-' ||
        !std::ranges::all_of(label, label_char)) return false;
    if (dot == name.npos) return std::ranges::all_of(label, letter);
    name.remove_prefix(dot + 1);
  }
}

bool simple_path(std::string_view path) {
  if (path.empty() || !path.ends_with('/')) return false;
  path.remove_prefix(1);
  while (!path.empty()) {
    const auto end = path.find('/');
    const auto segment = path.substr(0, end);
    if (segment.empty() || segment == "." || segment == ".." ||
        !std::ranges::all_of(segment, [](char c) { return label_char(c) || c == '_' || c == '.'; }))
      return false;
    path.remove_prefix(end + 1);
  }
  return true;
}

} // namespace

Endpoint parse_endpoint(std::string_view base) {
  constexpr std::string_view tls = "https://", local = "http://127.0.0.1:";
  const bool secure = base.starts_with(tls);
  if (base.size() > 2048 || (!secure && !base.starts_with(local)))
    throw std::invalid_argument("Unsupported XYZ endpoint");
  base.remove_prefix(secure ? tls.size() : local.size());
  const auto slash = base.find('/');
  if (slash == base.npos || !simple_path(base.substr(slash)))
    throw std::invalid_argument("Invalid XYZ path");
  const auto authority = base.substr(0, slash);
  unsigned port = 443;
  if (secure) {
    if (!hostname(authority)) throw std::invalid_argument("Expected HTTPS DNS name");
  } else {
    const auto end = authority.data() + authority.size();
    const auto parsed = std::from_chars(authority.data(), end, port);
    if (parsed.ec != std::errc{} || parsed.ptr != end || authority.front() == '0' || port < 1024 || port > 65535)
      throw std::invalid_argument("Expected unprivileged fixture port");
  }
  return {secure ? std::string(authority) : "127.0.0.1", std::string(base.substr(slash)), port, secure};
}

} // namespace cgpui::maps::http
